// Broken game files, saves and packets must end in an exception with a message, never in a crash, a read out of bounds,
// a giant allocation or a hang. The cases find most with the sanitizers (docs/building.md).
#include <cmath>
#include <cstdint>
#include <fstream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "assets/animation.h"
#include "assets/exe_minimap.h"
#include "assets/exe_strings.h"
#include "assets/image.h"
#include "assets/rez_archive.h"
#include "assets/smacker.h"
#include "assets/world.h"
#include "audio/dls.h"
#include "audio/midi.h"
#include "audio/wave.h"
#include "audio/xmi.h"
#include "check.h"
#include "core/file.h"
#include "core/game_options.h"
#include "core/inflate.h"
#include "damage.h"
#include "flow/level_play.h"
#include "flow/movie_play.h"
#include "flow/save_game.h"
#include "frontend/font.h"
#include "frontend/pcx.h"
#include "gfx/surface.h"
#include "made_up_files.h"
#include "made_up_level.h"
#include "net/lobby_protocol.h"
#include "net/match.h"
#include "net/memory_link.h"
#include "net/protocol.h"

using namespace gruntz;
using namespace gruntz::test;

namespace {

constexpr int kSmallFileRounds = 400;
constexpr size_t kWholeFile = SIZE_MAX;

std::string temp_file(const char* name) {
    const char* temp = std::getenv("TEMP");
    return path_join(temp ? temp : ".", name);
}

void read_level(const FileBytes& b) {
    const WwdLevel level = WwdLevel::decode(view_of(b));
    level.main_plane();
    for (const WwdPlane& p : level.planes)
        for (const WwdObject& o : p.objects) level.resolve_image_set(o.image_set);
}

void read_sound(const FileBytes& b) {
    SoundClip::from_wave(WaveSound::decode(view_of(b)));
}

void read_music(const FileBytes& b) {
    const FileBytes smf = xmi_to_smf(view_of(b));
    MidiSequencer sequencer;
    const MidiSequencer::Sink ignore = [](uint32_t) {};
    sequencer.start(std::make_shared<MidiSong>(MidiSong::parse(view_of(smf))), kRepeat, ignore);
    for (int i = 0; i < 20; ++i) sequencer.advance(0.5, ignore);
}

void read_sound_bank(const FileBytes& b) {
    Synth synth(DlsBank::parse(view_of(b)), 44100);
    for (uint32_t key = 0; key < 128; key += 4) synth.send(0x90u | key << 8 | 100u << 16);
    std::vector<float> out(size_t(2) * 4096);
    synth.render(out.data(), out.size() / 2);
}

void read_film(const FileBytes& b) {
    for (const size_t at : find_smacker_movies(view_of(b))) {
        SmackerVideo film(view_of(b).from(at));
        for (int i = 0; i < 12 && film.next_frame(); ++i) {
        }
        int rate = 0, channels = 0;
        film.decode_audio(rate, channels);
    }
}

void read_archive(const FileBytes& b) {
    const std::string path = temp_file("broken.rez");
    write_file(path, b);
    const RezArchive archive(path);
    for (const RezEntry& e : archive.entries()) archive.data(e);
    archive.list("AREA1");
}

void read_exe(const FileBytes& b) {
    for (uint32_t id = 0; id < 64; ++id) exe_string(b, id * 37);
    uint16_t version[4];
    exe_file_version(b, version);
    exe_minimap_colors(b, 1);
}

struct Sample {
    const char* name;
    FileBytes good;
    std::function<void(const FileBytes&)> read;
};

std::vector<Sample> made_up_samples() {
    const auto pid = [](const FileBytes& b) { PidImage::decode(view_of(b)); };
    const auto pcx = [](const FileBytes& b) { PcxImage::decode(view_of(b)); };
    return {
        {"level", made_up_level(), read_level},
        {"image", made_up_pid(PidImage::kEmbeddedPalette), pid},
        {"image with gaps", made_up_pid(PidImage::kRle), pid},
        {"menu picture with palette", made_up_pcx(1), pcx},
        {"menu picture in colour", made_up_pcx(3), pcx},
        {"font", made_up_font(), [](const FileBytes& b) { BitmapFont::decode(view_of(b)); }},
        {"animation", made_up_animation(), [](const FileBytes& b) { Animation::decode(view_of(b)); }},
        {"sound of 8 bit", made_up_wave(8, 1), read_sound},
        {"sound of 16 bit", made_up_wave(16, 2), read_sound},
        {"music", made_up_music({}), read_music},
        {"sound bank", made_up_sound_bank({}), read_sound_bank},
        {"film", made_up_film(4, kSmkSoundPresent), read_film},
        {"film with packed sound", made_up_film(4, kSmkSoundPresent | kSmkSoundPacked), read_film},
        {"archive", made_up_archive(), read_archive},
    };
}

}  // namespace

GRUNTZ_TEST(broken_made_up_files) {
    for (const Sample& s : made_up_samples()) {
        bool good = true;
        try {
            s.read(s.good);
        } catch (const std::exception& e) {
            good = false;
            check(false, std::string(s.name) + ": the undamaged file fails: " + e.what());
        }
        if (good) read_damaged(s.name, s.good, {damage_rounds(kSmallFileRounds), kWholeFile}, s.read);
    }
}

GRUNTZ_TEST(broken_files_of_noise) {
    Dice dice(0x2468ace1u);
    for (const Sample& s : made_up_samples())
        for (const size_t size : {0u, 1u, 4u, 16u, 104u, 2000u}) {
            FileBytes noise(size);
            for (uint8_t& b : noise) b = uint8_t(dice.below(256));
            for (const FileBytes& bytes : {FileBytes(size, 0), FileBytes(size, 0xff), noise})
                expect_answer(std::string(s.name) + " from " + std::to_string(size) + " bytes", [&] { s.read(bytes); });
        }
    check(true, "zeros, ones and noise read");
}

GRUNTZ_TEST(broken_level_counts) {
    const auto with = [](size_t at, uint32_t value) {
        return FileBuilder().add(made_up_level()).set_u32(at, value).done();
    };
    expect_refused("a level with 4 billion objects", [&] { read_level(with(kWwdObjectCount, 0xffffffffu)); });
    expect_refused("a level with tiles of no width", [&] { read_level(with(kWwdTileWidth, 0)); });
    expect_refused("a level with tile number 2 billion", [&] { read_level(with(kWwdTiles, 0x7fffffffu)); });
    const FileBytes wide = FileBuilder().add(with(kWwdTilesX, 4096)).set_u32(kWwdTilesY, 4096).done();
    expect_refused("a level with more tiles than its file holds", [&] { read_level(wide); });
}

GRUNTZ_TEST(broken_packed_sizes) {
    // Final block with the fixed codes and nothing but its end mark.
    const FileBytes empty = {0x78, 0x9c, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01};
    check(zlib_decompress(view_of(empty)).empty(), "an empty block unpacks to nothing");
    expect_refused("a packed block that claims 4 GB", [&] { zlib_decompress(view_of(empty), 0xfffffff0u); });
    // A stored block of 4 bytes where 2 are announced.
    const FileBytes longer = {0x78, 0x9c, 0x01, 0x04, 0x00, 0xfb, 0xff, 1, 2, 3, 4, 0x00, 0x18, 0x00, 0x0b};
    check(zlib_decompress(view_of(longer), 4).size() == 4, "a stored block unpacks");
    expect_refused("a packed block longer than announced", [&] { zlib_decompress(view_of(longer), 2); });
}

GRUNTZ_TEST(broken_menu_picture_line_length) {
    FileBytes picture = made_up_pcx(3);
    picture[8] = picture[10] = 0xff;  // 4096 x 4096
    picture[9] = picture[11] = 0x0f;
    picture[0x42] = picture[0x43] = 0xff;  // 65535 bytes per line
    expect_refused("a picture with more lines than its file holds", [&] { PcxImage::decode(view_of(picture)); });
}

GRUNTZ_TEST(broken_archive_folders) {
    const uint32_t start = uint32_t(RezBuilder::kStart);
    const FileBytes itself = RezBuilder::folder_entry(start, 18, "A");
    expect_refused("a folder that contains itself", [&] { read_archive(RezBuilder::archive({}, itself)); });
    // 15 folders, each with eight entries that lead to the next: 8 to the power of 15 folders without a limit.
    constexpr uint32_t kEntry = 18, kEntries = 8, kFolders = 15;
    FileBuilder folders;
    for (uint32_t folder = 0; folder < kFolders; ++folder)
        for (uint32_t i = 0; i < kEntries; ++i) {
            const bool last = folder + 1 == kFolders;
            folders.add(RezBuilder::folder_entry(start + (folder + 1) * kEntries * kEntry, last ? 0 : kEntries * kEntry,
                                                 std::string(1, char('A' + i))));
        }
    const FileBytes root = RezBuilder::folder_entry(start, kEntries * kEntry, "R");
    expect_refused("folders that share their contents",
                   [&] { read_archive(RezBuilder::archive(folders.done(), root)); });
}

GRUNTZ_TEST(broken_sound_without_samples) {
    FileBytes empty = made_up_wave(16, 1);
    empty.resize(empty.size() - 64);
    empty = FileBuilder().add(empty).set_u32(empty.size() - 4, 0).done();
    check(SoundClip::from_wave(WaveSound::decode(view_of(empty)))->frames() == 0, "a sound without samples is empty");
}

GRUNTZ_TEST(broken_music_loops) {
    // Loop start (controller 116, 0 = endless) and its end (117) at the same time: nothing between them takes time.
    read_music(made_up_music({0xb0, 116, 0, 0xb0, 117, 127}));
    check(true, "an endless loop without length ends");
    // Tempo of 1 microsecond per quarter: the whole piece is far shorter than one step.
    const FileBytes track = {0, 0xff, 0x51, 3, 0, 0, 1, 1, 0xc0, 5, 0, 0xff, 0x2f, 0};
    const FileBytes smf =
        FileBuilder().text("MThd").be32(6).be16(0).be16(1).be16(0x7fff).text("MTrk").be32(14).add(track).done();
    MidiSequencer sequencer;
    const MidiSequencer::Sink ignore = [](uint32_t) {};
    sequencer.start(std::make_shared<MidiSong>(MidiSong::parse(view_of(smf))), kRepeat, ignore);
    sequencer.advance(1.0, ignore);
    check(!sequencer.active(), "a piece without length does not repeat");
}

GRUNTZ_TEST(broken_sound_bank_sizes) {
    MadeUpWave outside;
    outside.loop_start = 0xfffffff0u;
    outside.loop_length = 0x20;
    read_sound_bank(made_up_sound_bank(outside));
    check(true, "a loop behind the end of the wave is not played");
    MadeUpWave fast;
    fast.rate = 0xffffffffu;
    fast.loop_length = 1;
    read_sound_bank(made_up_sound_bank(fast));
    check(true, "a sample rate of 4 GHz does not hang");

    const FileBytes tiny = FileBuilder().text("RIFF").u32(2).text("DLS ").u32(0).done();
    expect_refused("a bank shorter than its kind", [&] { DlsBank::parse(view_of(tiny)); });
    const FileBytes pool = FileBuilder().text("wvpl").text("LIST").u32(2).fill(8, 0).done();
    const FileBytes cues = riff_chunk("ptbl", FileBuilder().u32(8).u32(1).u32(0).done());
    const FileBytes body = FileBuilder().text("DLS ").add(cues).add(riff_chunk("LIST", pool)).done();
    expect_refused("a wave shorter than its kind", [&] { DlsBank::parse(view_of(riff_chunk("RIFF", body))); });
}

GRUNTZ_TEST(broken_film_sizes) {
    const FileBytes good = made_up_film(4, kSmkSoundPresent);
    const auto with = [&](size_t at, uint32_t value) { return FileBuilder().add(good).set_u32(at, value).done(); };

    const SmackerVideo slow(view_of(with(kSmkRate, 0x80000000u)));
    check(slow.frame_ms() > 0, "the smallest frame rate counts as a number");

    // The last frame has no bytes and starts at the end of the file.
    FileBytes ends = with(kSmkFrameSizes + 12, 0);
    ends.resize(ends.size() - 28);
    const FileBytes exact(ends);
    SmackerVideo film(view_of(exact));
    while (film.next_frame()) {
    }
    int rate = 0, channels = 0;
    check(film.decode_audio(rate, channels).size() == 3 * 8, "a frame without bytes has no sound and no picture");

    const size_t first_sound = good.size() - size_t(4) * 28 + 8;
    expect_refused("a sound block longer than its frame", [&] { read_film(with(first_sound, 0x7fffffffu)); });
    const FileBytes packed = FileBuilder()
                                 .add(made_up_film(4, kSmkSoundPresent | kSmkSoundPacked))
                                 .set_u32(first_sound + 4, 0xfffffff0u)
                                 .done();
    expect_refused("a sound block that claims 4 GB", [&] { read_film(packed); });

    // Frame sizes that add up to 4 GB: with 32 bit the next film was looked for at the start of this one, forever.
    FileBuilder endless;
    endless.add(good);
    for (size_t i = 0; i < 4; ++i) endless.set_u32(kSmkFrameSizes + 4 * i, 0x40000000u);
    check(find_smacker_movies(view_of(endless.done())).size() == 1, "a film longer than the file is found once");
}

GRUNTZ_TEST(broken_film_ends_early) {
    FileBytes film = made_up_film(4, 0);
    film[film.size() - 28] = 0xff;  // the palette of the last frame is longer than the frame
    const std::string path = temp_file("broken.fec");
    write_file(path, film);
    MoviePlay movie(path, 0, nullptr);
    check(movie.update(200), "the film plays up to the broken frame");
    check(!movie.update(150), "the broken frame ends the film, not the game");
}

GRUNTZ_TEST(broken_saves_and_options) {
    const std::string text =
        "re-gruntz save 1\nlevel AREA1/WORLDZ/LEVEL1.WWD\ntime 5000\ncamera 10 20\neasy 1\n"
        "battle 1 1 1 0 -1 1 2 1 5 5 5 5\n"
        "100 S 1 0 0 0 0\n200 M 320 320 0 0 0\n";
    const std::string save_path = temp_file("broken-save.txt");
    read_damaged("save", FileBytes(text.begin(), text.end()), {damage_rounds(200), kWholeFile},
                 [&](const FileBytes& b) {
                     write_file(save_path, b);
                     SaveGame s;
                     read_save_game(save_path, s);
                 });
    const std::string options = "sound_volume = 5\nscroll_speed = 3\nbattle_opponent1 = 2\nmenu_key = 10\n";
    const std::string options_path = temp_file("broken-options.ini");
    read_damaged("options", FileBytes(options.begin(), options.end()), {damage_rounds(200), kWholeFile},
                 [&](const FileBytes& b) {
                     write_file(options_path, b);
                     GameOptions o;
                     read_game_options(options_path, o);
                     check(o.menu_key >= 1 && o.menu_key <= 12 && o.scroll_speed() > 0, "options stay in range");
                 });
}

GRUNTZ_TEST(broken_save_times) {
    const std::string path = temp_file("broken-save-time.txt");
    SaveGame s;
    s.level_path = "AREA1/WORLDZ/LEVEL1.WWD";
    s.time_ms = 3 * 60 * 60 * 1000;
    SaveGame back;
    check(write_save_game(path, s) && read_save_game(path, back), "a save after three hours loads");
    s.time_ms = 0xfffffff0u;
    check(write_save_game(path, s) && !read_save_game(path, back), "a save after 49 days is refused");
}

GRUNTZ_TEST(broken_save_battle_setup) {
    const std::string path = temp_file("broken-save-battle.txt");
    const std::string head = "re-gruntz save 1\nlevel GAME/BATTLEZ/TRAINING.WWD\ntime 1000\n";
    const auto reads = [&](const std::string& line) {
        const std::string text = head + line + "\n";
        write_file(path, FileBytes(text.begin(), text.end()));
        SaveGame s;
        return read_save_game(path, s);
    };
    check(reads("battle 1 1 1 0 -1 1 2 1 5 5 5 5"), "a whole battle line loads");
    for (const char* const line : {"battle", "battle 1 1 1 0 -1 1 2 1 5 5 5", "battle 2 1 1 0 -1 1 2 1 5 5 5 5",
                                   "battle 1 1 1 0 -1 3 2 1 5 5 5 5", "battle 1 1 1 0 -1 1 2 1 5 5 5 99999999999",
                                   "battle 1 1 1 0 -1 1 2 1 0 5 5 5", "battle x"})
        check(!reads(line), std::string("refused: ") + line);
}

GRUNTZ_TEST(broken_packets) {
    net::Message turn;
    turn.type = net::MessageType::Turn;
    turn.commands.resize(3);
    net::Message lobby;
    lobby.type = net::MessageType::Start;
    lobby.lobby.map = "GAME/MULTI/TRAINING.WWD";
    lobby.lobby.max_gruntz = 8;
    net::Message chat;
    chat.type = net::MessageType::Chat;
    chat.text = "hello";
    for (const net::Message& m : {turn, lobby, chat})
        read_damaged("packet", net::encode(m), {damage_rounds(2000), kWholeFile}, [](const FileBytes& b) {
            net::Message out;
            net::decode(b, out);
        });
    net::ListingMsg listing;
    listing.entries.resize(3);
    read_damaged("list of games", net::encode_listing(7, listing), {damage_rounds(2000), kWholeFile},
                 [](const FileBytes& b) {
                     net::ByteReader reader(b.data(), b.size());
                     net::LobbyHeader header;
                     net::ListingMsg out;
                     if (net::read_lobby_header(reader, &header)) net::decode_listing(reader, &out);
                 });
}

GRUNTZ_TEST(broken_chat_packet) {
    auto acceptor = std::make_unique<net::MemoryAcceptor>();
    net::MemoryAcceptor* door = acceptor.get();
    net::MatchHost host(std::move(acceptor), "Ann");
    net::Message chat;
    chat.type = net::MessageType::Chat;
    chat.text = "hello";
    std::vector<net::Bytes> hostile(4, net::encode(chat));
    hostile[0][2] = 255;          // longer than the packet
    hostile[1].back() = '\n';     // control character
    hostile[2][1] = net::kSeats;  // no such seat
    hostile[3].push_back('x');    // something behind it
    for (const net::Bytes& packet : hostile) {
        const std::unique_ptr<net::Link> eve = door->connect();
        net::Message hello;
        hello.type = net::MessageType::Hello;
        eve->send(net::encode(hello));
        eve->send(net::encode(chat));
        host.poll(10);
        check(eve->open() && host.take_chat().size() == 1, "a good chat line is taken");
        eve->send(packet);
        host.poll(10);
        net::Bytes in;
        while (eve->receive(in)) {
        }
        check(!eve->open() && host.take_chat().empty(), "a hostile chat packet drops the connection");
    }
    check(host.phase() == net::Phase::Lobby, "the host goes on");
}

GRUNTZ_TEST_DATA(broken_archive) {
    // The patch archive is small enough to damage as a whole; its folders are at the end.
    const FileBytes good = read_file(path_join(game_dir, "GRUNTZ.ZZZ"));
    read_damaged("GRUNTZ.ZZZ", good, {damage_rounds(20), 256}, read_archive);
    const FileBytes flipped(good.rbegin(), good.rend());
    read_damaged("GRUNTZ.ZZZ, folders", flipped, {damage_rounds(60), 4096},
                 [](const FileBytes& b) { read_archive(FileBytes(b.rbegin(), b.rend())); });
}

GRUNTZ_TEST_DATA(broken_archive_files) {
    const GameData data(game_dir);
    const auto load = [&](const RezEntry& e) {
        const ByteView v = data.data(e);
        return FileBytes(v.begin(), v.end());
    };
    // Every 200th file of the archive, each with the reader for its extension.
    size_t read = 0;
    for (size_t i = 0; i < data.rez().entries().size(); i += 200) {
        const RezEntry& e = data.rez().entries()[i];
        const std::string ext = e.name.size() > 4 ? e.name.substr(e.name.size() - 4) : "";
        std::function<void(const FileBytes&)> reader;
        if (ext == ".PID") reader = [](const FileBytes& b) { PidImage::decode(view_of(b)); };
        if (ext == ".PCX") reader = [](const FileBytes& b) { PcxImage::decode(view_of(b)); };
        if (ext == ".ANI") reader = [](const FileBytes& b) { Animation::decode(view_of(b)); };
        if (ext == ".WAV") reader = read_sound;
        if (!reader) continue;
        ++read;
        read_damaged(e.path, load(e), {damage_rounds(5), 64}, reader);
    }
    check(read > 50, "files of the archive damaged: " + std::to_string(read));
    for (const RezEntry& e : data.rez().entries())
        if (e.name.size() > 4 && e.name.compare(e.name.size() - 4, 4, ".XMI") == 0)
            read_damaged(e.path, load(e), {damage_rounds(5), 512}, read_music);
    read_damaged("LEVEL1.WWD, packed", load(*data.find("AREA1/WORLDZ/LEVEL1.WWD")), {damage_rounds(20), 1524},
                 read_level);
    read_damaged("SMALL.FNT", read_file(path_join(game_dir, "SMALL.FNT")), {damage_rounds(20), 64},
                 [](const FileBytes& b) { BitmapFont::decode(view_of(b)); });
}

GRUNTZ_TEST_DATA(broken_exe) {
    const FileBytes exe = read_game_exe(game_dir);
    if (exe.empty()) return;
    read_damaged("Gruntz.exe", exe, {damage_rounds(10), 0x400}, read_exe);
}

// A level of the player's own (folder custom) goes the whole way: read, build, play and draw.
GRUNTZ_TEST_DATA(broken_levels_played) {
    const GameData data(game_dir);
    const WwdLevel level = WwdLevel::decode(data.load("AREA1/WORLDZ/LEVEL1.WWD"));
    const ByteView packed = data.load("AREA1/WORLDZ/LEVEL1.WWD");
    FileBytes good(packed.begin(), packed.begin() + WwdLevel::kHeaderSize);
    const uint32_t length = packed.read<uint32_t>(0x2e8);
    const FileBytes block = zlib_decompress(packed.from(WwdLevel::kHeaderSize), length);
    good = FileBuilder().add(good).add(block).set_u32(0x08, level.flags & ~uint32_t(WwdLevel::kCompressed)).done();
    const std::string path = temp_file("broken.wwd");
    const auto play = [&](const FileBytes& b) {
        write_file(path, b);
        LevelPlay played(data, path, 640, 480, nullptr);
        Surface target(640, 480);
        for (int i = 0; i < 20; ++i) played.update(100, LevelInput());
        played.draw(target);
    };
    // The objects are behind the tiles: damage them more often than chance would.
    const uint32_t objects = view_of(good).read<uint32_t>(WwdLevel::kHeaderSize + 140);
    read_damaged("level, headers", good, {damage_rounds(15), WwdLevel::kHeaderSize + 320}, play);
    read_damaged("level, objects", FileBytes(good.begin() + objects, good.end()), {damage_rounds(25), kWholeFile},
                 [&](const FileBytes& tail) {
                     FileBytes whole(good.begin(), good.begin() + objects);
                     whole.insert(whole.end(), tail.begin(), tail.end());
                     play(whole);
                 });
}

// Commands from a save or from the net with any values.
GRUNTZ_TEST_DATA(broken_commands) {
    const GameData data(game_dir);
    const WwdLevel level = WwdLevel::decode(data.load("AREA1/WORLDZ/LEVEL1.WWD"));
    Game game;
    game.load(data, level, 1);
    game.tick(3000);
    static constexpr char kKinds[] = "SRCMUTGDXZHWKQ?";
    static constexpr int32_t kValues[] = {0, 1, -1, 2, 11, 12, 320, 1000, INT32_MIN, INT32_MAX, 1 << 20};
    Dice dice(0x13579bdu);
    const auto value = [&] { return kValues[dice.below(std::size(kValues))]; };
    for (int i = 0; i < damage_rounds(3000); ++i) {
        GameCommand c;
        c.kind = GameCommand::Kind(kKinds[dice.below(sizeof(kKinds) - 1)]);
        c.a = value(), c.b = value(), c.c = value(), c.d = value();
        c.add = dice.below(2) != 0;
        c.team = uint8_t(dice.below(6));
        game.apply(c);
        if (i % 10 == 0) game.tick(50);
    }
    check(true, "commands with any values applied");
}

GRUNTZ_TEST_DATA(broken_films) {
    const std::string path = path_join(path_join(game_dir, "MOVIEZ"), "GRUNTZLO.FEC");
    if (!file_exists(path)) return;
    const MappedFile file(path);
    const std::vector<size_t> films = find_smacker_movies(file.view());
    if (films.empty()) return;
    const ByteView whole = file.view().from(films.front());
    const ByteView start = whole.sub(0, (std::min)(whole.size, size_t(400000)));
    read_damaged("GRUNTZLO.FEC", FileBytes(start.begin(), start.end()), {damage_rounds(20), 0x4000}, read_film);
}
