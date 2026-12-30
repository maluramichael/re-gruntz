// Ton und Musik (engine/audio) gegen die echten Spieldaten, ohne Tongerät.
// Sollzahlen aus der Zählung am Archiv beim Bau des Moduls (30.11.2026 auf dem Entwicklungsrechner).
// Prüfdateien zum Anhören landen in .local/audio/ (neben .local/game, nie im Repo).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "assets/animation.h"
#include "assets/rez_archive.h"
#include "assets/world.h"
#include "audio/dls.h"
#include "audio/midi.h"
#include "audio/mixer_config.h"
#include "audio/music_player.h"
#include "audio/sound_table.h"
#include "audio/xmi.h"
#include "check.h"
#include "core/file.h"
#include "game/items.h"
#include "os_compat.h"
#include "re/mixer.h"
#include "re/wave.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

bool ends_with(const std::string& s, const char* suffix) {
    const std::string x(suffix);
    return s.size() >= x.size() && s.compare(s.size() - x.size(), x.size(), x) == 0;
}

std::string num(size_t v) {
    return std::to_string(v);
}

std::string out_dir(const std::string& game_dir) {
#ifdef _WIN32
    char full[MAX_PATH] = {};
    const std::string rel = path_join(game_dir, "..\\audio");
    const std::string dir = GetFullPathNameA(rel.c_str(), MAX_PATH, full, nullptr) ? std::string(full) : rel;
    CreateDirectoryA(dir.c_str(), nullptr);
#else
    const std::string dir = path_join(game_dir, "../audio");
    _mkdir(dir.c_str());
#endif
    return dir;
}

bool has_wav(const GameData& data, const std::string& path) {
    return data.find(path + ".WAV") != nullptr;
}

std::string format_key(const re::WaveInfo& w) {
    return "PCM " + std::to_string(w.format.bits) + " Bit " + (w.format.channels == 1 ? "mono " : "stereo ") +
           std::to_string(w.format.rate) + " Hz";
}

// Kurzer Ton aus Formel, damit Sollwerte ohne Rundungsfragen feststehen.
std::shared_ptr<const re::SoundClip> make_clip(uint32_t rate, uint16_t channels, size_t frames,
                                               int16_t (*f)(size_t, int)) {
    auto c = std::make_shared<re::SoundClip>();
    c->rate = rate;
    c->channels = channels;
    c->samples.resize(frames * channels);
    for (size_t i = 0; i < frames; ++i)
        for (int ch = 0; ch < channels; ++ch) c->samples[i * channels + ch] = f(i, ch);
    return c;
}

int16_t saw(size_t i, int) {
    return int16_t(int(i % 200) * 100 - 10000);
}
int16_t square(size_t i, int ch) {
    return int16_t(((i / 50) % 2 ? 3000 : -3000) + ch * 500);
}

std::vector<int16_t> render(re::Mixer& m, size_t frames) {
    std::vector<int16_t> out(frames * 2);
    m.render(out.data(), frames);
    return out;
}

// Renders in blocks of at most 256 frames until `out` holds `frames` frames of stereo.
void render_until(re::Mixer& m, std::vector<int16_t>& out, size_t frames) {
    while (out.size() < frames * 2) {
        const std::vector<int16_t> block = render(m, (std::min)(size_t(256), frames - out.size() / 2));
        out.insert(out.end(), block.begin(), block.end());
    }
}

// Kleine SMF von Hand für die Schleifenprüfung: 60 PPQN, Tempo 500.000, eine Note je Durchlauf.
std::vector<uint8_t> loop_smf(uint8_t repeat) {
    const uint8_t track[] = {0x00, 0xff, 0x51, 0x03,   0x07, 0xa1, 0x20,  // Tempo 500.000
                             0x00, 0xb0, 116,  repeat,                    // FOR
                             0x00, 0x90, 60,   100,                       // Note an
                             0x3c, 0x80, 60,   64,                        // nach 60 Takten (0,5 s) aus
                             0x00, 0xb0, 117,  127,                       // NEXT
                             0x00, 0xff, 0x2f, 0x00};
    std::vector<uint8_t> smf = {'M', 'T', 'h', 'd', 0,   0,   0,   6, 0, 0, 0,
                                1,   0,   60,  'M', 'T', 'r', 'k', 0, 0, 0, uint8_t(sizeof(track))};
    smf.insert(smf.end(), track, track + sizeof(track));
    return smf;
}

struct Counter {
    size_t on = 0, off = 0, cc7 = 0, last_cc7 = 0, total = 0;
    void operator()(uint32_t m) {
        ++total;
        const uint8_t kind = uint8_t(m) & 0xf0;
        if (kind == 0x90 && ((m >> 16) & 0x7f))
            ++on;
        else if (kind == 0x80 || kind == 0x90)
            ++off;
        else if (kind == 0xb0 && ((m >> 8) & 0x7f) == 7) {
            ++cc7;
            last_cc7 = (m >> 16) & 0x7f;
        }
    }
};

// Linux has no DLS bank of the system (the player there uses a SoundFont, test_music_linux.cpp).
#ifndef __linux__
// Synthesizer der Videoaufnahme mit der gm.dls des Systems: eine Note klingt, nach dem Loslassen endet sie.
GRUNTZ_TEST(audio_synth_gm) {
    const auto bank = DlsBank::system_gm();
    check(bank && bank->instruments.size() > 100 && bank->waves.size() > 100, "gm.dls gelesen");
    if (!bank) return;
    Synth synth(bank, 22050);
    std::vector<float> out(22050, 0.0f);
    synth.send(0x000000C0);  // Klavier
    synth.send(0x00643C90);  // Note 60, Anschlag 100
    synth.render(out.data(), out.size() / 2);
    float peak = 0;
    for (const float x : out) peak = (std::max)(peak, x < 0 ? -x : x);
    check(peak > 1000 && peak < 32767, "Note klingt (Spitze " + num(int(peak)) + ")");
    synth.send(0x00003C80);
    for (int i = 0; i < 20; ++i) synth.render(out.data(), out.size() / 2);
    check(synth.voice_count() == 0, "nach dem Loslassen ist sie aus");
}

// Levelmusik der Videoaufnahme: die XMI klingt über Sequenzer und Synthesizer (app/recorder.cpp).
GRUNTZ_TEST_DATA(audio_synth_level_music) {
    const GameData data(game_dir);
    const auto bank = DlsBank::system_gm();
    const auto song = load_song(data, "AREA1/MIDIZ/AMBIENT0");
    check(bank && song, "gm.dls und XMI geladen");
    if (!bank || !song) return;
    Synth synth(bank, 22050);
    MidiSequencer seq;
    const MidiSequencer::Sink out = [&](uint32_t m) { synth.send(m); };
    const bool loop = true;
    seq.start(song, loop, out);
    std::vector<float> slice(2 * 441);
    double sum = 0;
    float peak = 0;
    for (int i = 0; i < 3000; ++i) {  // 60 s in Scheiben von 20 ms
        std::fill(slice.begin(), slice.end(), 0.0f);
        seq.advance(0.02, out);
        synth.render(slice.data(), slice.size() / 2);
        for (const float x : slice) sum += double(x) * x, peak = (std::max)(peak, x < 0 ? -x : x);
    }
    const double rms = std::sqrt(sum / (3000.0 * double(slice.size())));
    std::printf("     Musik: RMS %.0f, Spitze %.0f\n", rms, peak);
    check(rms > 300, "Musik klingt");
}
#endif
}  // namespace

GRUNTZ_TEST_DATA(audio_wav_formats) {
    const GameData data(game_dir);
    struct Archive {
        const char* name;
        const RezArchive* rez;
        size_t expected;
    };
    std::map<std::string, size_t> formats;
    std::set<std::string> chunk_layouts;
    double total_seconds = 0, longest = 0;
    std::string longest_name;
    for (const Archive& a : {Archive{"GRUNTZ.REZ", &data.rez(), 523}, Archive{"GRUNTZ.VRZ", data.voices(), 1517}}) {
        size_t ok = 0, failed = 0, wavs = 0, frames_ok = 0;
        std::string first_error;
        std::map<std::string, size_t> here;
        for (const RezEntry& e : a.rez->entries()) {
            if (!ends_with(e.name, ".WAV")) continue;
            ++wavs;
            try {
                const re::WaveInfo w = re::WaveInfo::parse(a.rez->data(e));
                const auto clip = re::decode_wave(a.rez->data(e));
                if (clip->frames() == w.block_frames && w.block_frames > 0) ++frames_ok;
                ++here[format_key(w)];
                std::string layout;
                for (const std::string& c : w.chunks) layout += "[" + c + "]";
                chunk_layouts.insert(layout);
                total_seconds += w.seconds();
                if (w.seconds() > longest) {
                    longest = w.seconds();
                    longest_name = e.path;
                }
                ++ok;
            } catch (const std::exception& ex) {
                if (first_error.empty()) first_error = e.path + ": " + ex.what();
                ++failed;
            }
        }
        check(wavs == a.expected && ok == a.expected && failed == 0, std::string(a.name) + ": alle " + num(a.expected) +
                                                                         " WAV lesbar (" + num(ok) + " von " +
                                                                         num(wavs) + ") " + first_error);
        check(frames_ok == ok, std::string(a.name) + ": jede WAV wandelt in 16 Bit mit gleicher Länge");
        for (const auto& kv : here) {
            std::printf("     %s: %4zu x %s\n", a.name, kv.second, kv.first.c_str());
            formats[std::string(a.name) + " " + kv.first] = kv.second;
        }
    }
    std::string layouts;
    for (const std::string& l : chunk_layouts) layouts += " " + l;
    std::printf("     Blockfolgen:%s; zusammen %.0f s, längste %s (%.1f s)\n", layouts.c_str(), total_seconds,
                longest_name.c_str(), longest);
    // Formatzählung (belegt, siehe docs/module-audio.md).
    check(
        formats["GRUNTZ.REZ PCM 8 Bit mono 22050 Hz"] == 513 && formats["GRUNTZ.REZ PCM 16 Bit stereo 22050 Hz"] == 5 &&
            formats["GRUNTZ.REZ PCM 16 Bit mono 22050 Hz"] == 2 && formats["GRUNTZ.REZ PCM 8 Bit mono 11025 Hz"] == 2 &&
            formats["GRUNTZ.REZ PCM 8 Bit stereo 22050 Hz"] == 1,
        "REZ: 513 x 8 Bit mono 22050, 5 x 16 Bit stereo, 2 x 16 Bit mono, 2 x 8 Bit mono 11025, 1 x 8 Bit stereo");
    check(formats["GRUNTZ.VRZ PCM 8 Bit mono 22050 Hz"] == 1517, "VRZ: alle 1517 Stimmen 8 Bit mono 22050 Hz");
    check(formats.size() == 6, "genau 6 Formate, nur PCM, kein ADPCM (sonst wäre decode gescheitert)");

    // Kaputte Eingaben werden mit Meldung abgelehnt.
    const uint8_t junk[] = {'R', 'I', 'F', 'F', 4, 0, 0, 0, 'W', 'A', 'V', 'E'};
    bool threw = false;
    try {
        re::WaveInfo::parse(ByteView(junk, sizeof(junk)));
    } catch (const std::exception&) {
        threw = true;
    }
    check(threw, "WAV ohne fmt/data wird abgelehnt");
}

GRUNTZ_TEST_DATA(audio_xmi_to_smf) {
    const GameData data(game_dir);
    const std::string dir = out_dir(game_dir);
    size_t count = 0, valid = 0, balanced = 0, timing_ok = 0, plausible = 0, loops = 0, one_tempo = 0;
    std::string first_error;
    for (const RezEntry& e : data.rez().entries()) {
        if (!ends_with(e.name, ".XMI")) continue;
        ++count;
        try {
            XmiStats st;
            const std::vector<uint8_t> smf = xmi_to_smf(data.rez().data(e), 0, &st);
            const MidiSong song = MidiSong::parse(ByteView(smf.data(), smf.size()));
            size_t on = 0, off = 0;
            for (const MidiEvent& ev : song.events) {
                const uint8_t kind = uint8_t(ev.message) & 0xf0;
                if (kind == 0x90 && ((ev.message >> 16) & 0x7f))
                    ++on;
                else if (kind == 0x80 || kind == 0x90)
                    ++off;
            }
            const bool ok = song.format == 0 && song.tracks == 1 && song.end_marker && !song.events.empty() &&
                            song.division == kXmiSmfDivision && st.sequences == 1;
            if (ok) ++valid;
            if (on == off && on == st.notes) ++balanced;
            if (song.length_ticks == st.ticks && std::fabs(song.length_seconds - st.ticks / 120.0) < 1e-6) ++timing_ok;
            if (song.length_seconds > 1.0 && song.length_seconds < 300.0) ++plausible;
            if (st.xmi_tempo > 0 && song.tempo_changes == 1) ++one_tempo;
            loops += st.loop_starts + st.loop_ends;
            std::printf("     %-36s %3zu Ereignisse %4zu Noten %6.1f s  XMI-Tempo %6u%s%s\n", e.path.c_str(), st.events,
                        st.notes, song.length_seconds, st.xmi_tempo, st.has_timbres ? " TIMB" : "",
                        st.has_branches ? " RBRN" : "");
            if (e.path.find("AREA1/") == 0 || e.path.find("STATEZ/MENU") == 0) {
                std::string name = e.path;
                for (char& c : name)
                    if (c == '/') c = '_';
                write_file(path_join(dir, name.substr(0, name.size() - 4) + ".MID"), smf);
            }
        } catch (const std::exception& ex) {
            if (first_error.empty()) first_error = e.path + ": " + ex.what();
        }
    }
    check(count == 37, "37 XMI in GRUNTZ.REZ (gezählt " + num(count) + ")");
    check(valid == 37, "alle 37 zu gültigem SMF (Format 0, 1 Spur, 60 PPQN, Endmarke) gewandelt " + first_error);
    check(balanced == 37, "zu jeder Note On genau ein Note Off (" + num(balanced) + ")");
    check(timing_ok == 37, "Länge in Sekunden = XMI-Takte / 120 (" + num(timing_ok) + ")");
    check(plausible == 37, "alle Längen zwischen 1 und 300 s (" + num(plausible) + ")");
    check(one_tempo == 37, "jede XMI hat ein Tempo-Ereignis, das Ergebnis genau eins (500.000)");
    check(loops == 0, "keine FOR/NEXT-Controller 116/117 in den Gruntz-XMI (gezählt " + num(loops) + ")");

    // Zuordnung Intro/Thema: Intros kurz, Themen lang.
    bool intro_short = true, theme_long = true;
    for (int area = 1; area <= 8; ++area)
        for (int level = 0; level < 2; ++level) {
            const LevelMusic m = level_music(area, level);
            XmiStats a, b;
            xmi_to_smf(data.load(m.intro), 0, &a);
            xmi_to_smf(data.load(m.theme), 0, &b);
            intro_short = intro_short && a.ticks / 120.0 < 15.0;
            theme_long = theme_long && b.ticks / 120.0 > 120.0;
        }
    check(intro_short && theme_long, "Intros aller Gebiete unter 15 s, Themen über 2 min");

    const uint8_t junk[] = {'F', 'O', 'R', 'M', 0, 0, 0, 4, 'X', 'D', 'I', 'R'};
    bool threw = false;
    try {
        xmi_to_smf(ByteView(junk, sizeof(junk)));
    } catch (const std::exception&) {
        threw = true;
    }
    check(threw, "XMI ohne Stück wird abgelehnt");
}

// The rules of the mixer one by one, with made-up clips. The filter "audio_mixer_made_up" runs the scene too.
GRUNTZ_TEST(audio_mixer_made_up_rules) {
    // Zwei Töne einzeln und zusammen: die Mischung ist genau die Summe (gleiche Rate, kein Umrechnen).
    const auto a = make_clip(22050, 1, 1000, saw);
    const auto b = make_clip(22050, 2, 600, square);
    re::Mixer ma(mixer_config()), mb(mixer_config()), mab(mixer_config());
    ma.play(a, {0, 0.5f});
    mb.play(b, {0, 0.75f});
    const re::SoundHandle ha = mab.play(a, {0, 0.5f});
    const re::SoundHandle hb = mab.play(b, {0, 0.75f});
    check(ha != 0 && hb != 0 && ha != hb && mab.voice_count() == 2, "zwei Töne laufen gleichzeitig");
    const std::vector<int16_t> ra = render(ma, 1200), rb = render(mb, 1200), rab = render(mab, 1200);
    size_t diff = 0;
    for (size_t i = 0; i < rab.size(); ++i)
        if (std::abs(int(rab[i]) - (int(ra[i]) + int(rb[i]))) > 1) ++diff;
    check(diff == 0, "Mischung = Summe der Einzeltöne (" + num(diff) + " Abweichungen über 1)");
    check(ra[0] == int16_t(-5000) && ra[1] == ra[0] && ra[2 * 199] == int16_t((19900 - 10000) / 2),
          "mono auf beide Seiten, Lautstärke 0,5 halbiert");
    check(rb[0] == int16_t(-2250) && rb[1] == int16_t(-1875),
          "stereo bleibt getrennt (links -3000, rechts -2500, x0,75)");
    check(ra[2 * 1000] == 0 && ra[2 * 1199 + 1] == 0 && !mab.playing(ha) && !mab.playing(hb) && mab.voice_count() == 0,
          "Töne enden von selbst, danach Stille");

    // Balance: ganz links stumm rechts.
    re::Mixer mp(mixer_config());
    mp.play(a, {0, 1.0f, -1.0f});
    const std::vector<int16_t> rp = render(mp, 10);
    check(rp[0] == -10000 && rp[1] == 0, "Balance -1 nur links");

    // Schleife: 300 Zeitpunkte aus einem 200 langen Ton wiederholen den Anfang, stop() beendet.
    re::Mixer ml(mixer_config());
    const auto shortclip = make_clip(22050, 1, 200, saw);
    const re::SoundHandle hl = ml.play(shortclip, {0, 1.0f, 0.0f, true});
    const std::vector<int16_t> rl = render(ml, 450);
    check(rl[2 * 200] == rl[0] && rl[2 * 437] == rl[2 * 37] && ml.playing(hl), "Schleife beginnt nahtlos von vorn");
    ml.stop(hl);
    check(!ml.playing(hl) && render(ml, 4)[0] == 0, "stop() beendet die Schleife");

    // Umrechnen: 11025 Hz (zwei Dateien im Archiv) wird doppelt so lang.
    re::Mixer mr(mixer_config());
    const re::SoundHandle hr = mr.play(make_clip(11025, 1, 100, saw));
    render(mr, 199);
    const bool still = mr.playing(hr);
    render(mr, 2);
    check(still && !mr.playing(hr), "11025-Hz-Ton dauert bei 22050 Hz doppelt so viele Zeitpunkte");

    // Begrenzung und Höchstzahl.
    re::Mixer mc(mixer_config());
    for (int i = 0; i < 4; ++i) mc.play(make_clip(22050, 1, 10, [](size_t, int) { return int16_t(20000); }));
    const std::vector<int16_t> rc = render(mc, 10);
    check(rc[0] == 32767 && mc.clipped() == 20, "Übersteuerung wird auf 32767 begrenzt und gezählt");
    re::Mixer mm(mixer_config());
    re::SoundHandle first = 0;
    for (size_t i = 0; i < kMixerVoices + 3; ++i) {
        const re::SoundHandle h = mm.play(a);
        if (!first) first = h;
    }
    check(mm.voice_count() == kMixerVoices && !mm.playing(first), "über 32 Töne verdrängt der neue den ältesten");
}

// One scene through everything Mixer::render does, pinned as a whole. All volumes are powers of two or sums of
// them, so the float sums are exact and the checksum is the same for every compiler.
GRUNTZ_TEST(audio_mixer_made_up) {
    const auto mono = make_clip(22050, 1, 3000, saw);
    const auto stereo = make_clip(22050, 2, 1500, square);
    const auto half_rate = make_clip(11025, 1, 700, saw);
    const auto ring = make_clip(22050, 1, 170, saw);
    const auto burst = make_clip(22050, 2, 400, square);
    re::Mixer m(mixer_config());
    std::vector<int16_t> out;
    const bool loop = true;
    const bool once = false;

    m.play(ring, {0, 0.5f, 0.0f, loop});
    m.play(mono, {0, 0.5f, -1.0f, once});
    m.play(stereo, {0, 0.75f, 1.0f, once});
    m.play(half_rate, {0, 0.75f});
    const re::SoundHandle stopped = m.play(ring, {0, 0.75f, 0.0f, loop});
    check(m.voice_count() == 5, "five voices at the start");
    render_until(m, out, 300);
    m.stop(stopped);
    check(m.voice_count() == 4, "four voices after stop()");
    render_until(m, out, 600);
    m.set_master_volume(0.5f);
    render_until(m, out, 1200);
    for (size_t i = 0; i < kMixerVoices + 1; ++i) m.play(burst, {0, 0.75f});
    check(m.voice_count() == kMixerVoices, "33 more voices leave the maximum");
    render_until(m, out, 2000);

    // FNV-1a over the samples, low byte first.
    uint64_t sum = 14695981039346656037ull;
    for (const int16_t s : out)
        for (const int shift : {0, 8}) sum = (sum ^ uint8_t(uint16_t(s) >> shift)) * 1099511628211ull;
    check(sum == 9035209699789197653ull, "checksum of the scene: " + std::to_string(sum));
}

GRUNTZ_TEST_DATA(audio_mixer) {
    // Echte Töne: Stimme aus VRZ und Geräusch aus REZ zusammen, Ergebnis als WAV nach .local/audio/.
    const GameData data(game_dir);
    const auto voice = re::decode_wave(data.load("VOICES/ACKNOWLEDGE/SELECTGRUNT1A.WAV"));
    const auto flag = re::decode_wave(data.load("GAME/SOUNDZ/FLAGRISE.WAV"));
    const auto booty = re::decode_wave(data.load("STATEZ/BOOTY/SOUNDZ/LOOP.WAV"));
    const size_t frames = size_t(22050 * 3);
    re::Mixer m1(mixer_config()), m2(mixer_config()), m3(mixer_config()), mix(mixer_config());
    m1.play(voice, {0, 0.8f, -0.3f});
    m2.play(flag, {0, 0.6f, 0.4f});
    m3.play(booty, {0, 0.3f, 0.0f, true});
    mix.play(voice, {0, 0.8f, -0.3f});
    mix.play(flag, {0, 0.6f, 0.4f});
    mix.play(booty, {0, 0.3f, 0.0f, true});
    const std::vector<int16_t> r1 = render(m1, frames), r2 = render(m2, frames), r3 = render(m3, frames),
                               rm = render(mix, frames);
    size_t real_diff = 0, nonzero = 0;
    for (size_t i = 0; i < rm.size(); ++i) {
        const int sum = (std::max)(-32768, (std::min)(32767, int(r1[i]) + int(r2[i]) + int(r3[i])));
        if (std::abs(int(rm[i]) - sum) > 2) ++real_diff;
        if (rm[i] != 0) ++nonzero;
    }
    check(real_diff == 0 && nonzero > rm.size() / 2,
          "SELECTGRUNT1A + FLAGRISE + BOOTY-Schleife: Mischung = Summe (" + num(real_diff) + " Abweichungen)");
    const std::string wav = path_join(out_dir(game_dir), "mix_test.wav");
    write_file(wav, re::encode_wav(rm.data(), frames, 2, 22050));
    const std::vector<uint8_t> written = read_file(wav);
    const re::WaveInfo back = re::WaveInfo::parse(ByteView(written.data(), written.size()));
    check(back.format.channels == 2 && back.format.bits == 16 && back.frames == frames,
          "Mischung als WAV geschrieben und wieder gelesen: " + wav);
}

GRUNTZ_TEST_DATA(audio_sequencer) {
    const GameData data(game_dir);
    const LevelMusic music = level_music(1, 1);
    auto convert = [&](const std::string& p) {
        const std::vector<uint8_t> smf = xmi_to_smf(data.load(p));
        return std::make_shared<const MidiSong>(MidiSong::parse(ByteView(smf.data(), smf.size())));
    };
    const auto intro = convert(music.intro), theme = convert(music.theme);
    size_t intro_notes = 0, theme_notes = 0;
    for (const MidiEvent& e : intro->events) intro_notes += (e.message & 0xf0) == 0x90 && ((e.message >> 16) & 0x7f);
    for (const MidiEvent& e : theme->events) theme_notes += (e.message & 0xf0) == 0x90 && ((e.message >> 16) & 0x7f);

    // Intro allein, in Schritten von 5 ms wie der Faden im Spieler (der rückt alle 2 ms vor).
    {
        MidiSequencer only;
        Counter k;
        const MidiSequencer::Sink ks = [&k](uint32_t m) { k(m); };
        only.start(intro, false, ks);
        double t = 0;
        while (only.active() && t < 60) {
            only.advance(0.005, ks);
            t += 0.005;
        }
        check(std::fabs(t - intro->length_seconds) < 0.01 && k.on == intro_notes && k.off == intro_notes,
              "Intro " + music.intro + " spielt " + std::to_string(intro->length_seconds) + " s mit allen " +
                  num(intro_notes) + " Noten und endet");
    }

    // Intro einmal, dann Thema in Schleife.
    MidiSequencer seq;
    Counter c;
    const MidiSequencer::Sink sink = [&c](uint32_t m) { c(m); };
    seq.start(intro, false, sink);
    seq.queue(theme, true);
    double t = 0;
    while (seq.song() == intro.get() && t < 60) {
        seq.advance(0.005, sink);
        t += 0.005;
    }
    check(seq.song() == theme.get() && std::fabs(t - intro->length_seconds) < 0.01, "nach dem Intro folgt das Thema");
    const size_t before = c.on;
    const double theme_len = theme->length_seconds;
    for (int i = 0, steps = static_cast<int>((theme_len * 2 + 1) / 0.005); i <= steps; ++i) seq.advance(0.005, sink);
    check(seq.active() && seq.song() == theme.get() && seq.loops_done() == 2,
          "Thema läuft in Schleife (2 volle Durchläufe nach " + std::to_string(theme_len * 2 + 1) + " s)");
    check(c.on - before >= theme_notes * 2 && c.on - before <= theme_notes * 3,
          "jeder Durchlauf spielt alle " + num(theme_notes) + " Noten");

    // Lautstärke über Controller 7: Kanäle ohne eigenen Wert stehen auf 100 (GM), 0,5 ergibt 50.
    seq.set_volume(0.5f, sink);
    check(c.cc7 >= 16 && c.last_cc7 == 50, "Lautstärke 0,5 setzt Controller 7 neu (Kanal 16: " + num(c.last_cc7) + ")");
    // Stopp ohne hängende Noten.
    seq.stop(sink);
    check(!seq.active() && c.on == c.off,
          "Stopp schaltet alle gehaltenen Noten ab (" + num(c.on) + " an, " + num(c.off) + " aus)");

    // FOR/NEXT: Wiederholung 2 = zwei Durchläufe, 0 = endlos.
    for (uint8_t repeat : {uint8_t(2), uint8_t(0)}) {
        const std::vector<uint8_t> smf = loop_smf(repeat);
        auto song = std::make_shared<const MidiSong>(MidiSong::parse(ByteView(smf.data(), smf.size())));
        MidiSequencer s;
        Counter k;
        const MidiSequencer::Sink ks = [&k](uint32_t m) { k(m); };
        s.start(song, false, ks);
        for (int i = 0; i < 1000; ++i) s.advance(0.01, ks);  // 10 s
        if (repeat == 2)
            check(k.on == 2 && !s.active(), "FOR 2 / NEXT: zwei Durchläufe, dann Ende (" + num(k.on) + " Noten)");
        else
            check(k.on >= 19 && s.active(), "FOR 0 / NEXT: endlos (" + num(k.on) + " Noten in 10 s)");
    }
}

GRUNTZ_TEST_DATA(audio_sound_table) {
    const GameData data(game_dir);
    size_t voice_paths = 0, voice_missing = 0;
    std::string missing;
    for (int v = 0; v < int(Voice::Count); ++v) {
        const VoiceSet& s = voice_set(Voice(v));
        for (uint32_t i = 0; i < s.variants.size(); ++i) {
            ++voice_paths;
            const std::string p = voice_path(Voice(v), i);
            if (!has_wav(data, p)) {
                ++voice_missing;
                missing += " " + p;
            }
        }
    }
    check(voice_missing == 0, "alle " + num(voice_paths) + " Stimmen der Tabelle in GRUNTZ.VRZ" + missing);
    check(voice_path(Voice::SelectGrunt, 0) == "VOICES/ACKNOWLEDGE/SELECTGRUNT1J", "Auswahlstimme 0 = SELECTGRUNT1J");
    check(has_wav(data, pickup_voice_path("SHOVELZ", 0)) && has_wav(data, pickup_voice_path("SHOVELZ", 1)) &&
              has_wav(data, megaphone_voice_path("BRICKZ", 0)),
          "Aufheben- und Megafonstimmen (SHOVELZPICKUPA/B, BRICKZPHONEZA)");
    // Karte 3686: Zap Cola hat wie in der Exe nur Stimme und Aufheb-Animation, beide liegen im Archiv.
    for (const char* zap : {"HEALTH1", "HEALTH2", "HEALTH3"})
        check(has_wav(data, pickup_voice_path(pickup_voice_name(zap), 0)) &&
                  data.find(std::string("GRUNTZ/ANIZ/PICKUPS/") + zap + ".ANI"),
              std::string("Aufheben ") + zap + ": Stimme und Animation");
    bool triggers = true;
    for (int g = 0; g < 3; ++g) triggers = triggers && has_wav(data, area_trigger_voice_path(g, 0));
    check(triggers, "Gebietsauslöser CONFUSEDA, SCAREDA, TIMINGA");

    bool music_ok = true;
    for (int area = 1; area <= 8; ++area)
        for (int level = 1; level <= 2; ++level) {
            const LevelMusic m = level_music(area, level);
            music_ok = music_ok && data.find(m.intro) && data.find(m.theme);
        }
    const LevelMusic l3 = level_music_for_path("area2\\worldz\\level13.wwd");
    check(music_ok && l3.intro == "AREA2/MIDIZ/INTRO0.XMI" && l3.theme == "AREA2/MIDIZ/AMBIENT0.XMI",
          "Levelmusik aller Gebiete vorhanden, ungerade Level nehmen INTRO0/AMBIENT0 (Original)");
    // Training zählt als Level 37 bis 40: 1 und 3 die 0, 2 und 4 die 1.
    check(level_music_for_path("AREA1/WORLDZ/TRAINING1.WWD").theme == "AREA1/MIDIZ/AMBIENT0.XMI" &&
              level_music_for_path("AREA1/WORLDZ/TRAINING2.WWD").theme == "AREA1/MIDIZ/AMBIENT1.XMI" &&
              level_music_for_path("AREA1/WORLDZ/LEVEL2.WWD").intro == "AREA1/MIDIZ/INTRO1.XMI",
          "Levelmusik: Trainingslevel abwechselnd, Level 2 die 1");
    check(data.find(music::kMenuChord) && data.find(music::kCredits) && data.find(music::kCreditsLogo) &&
              data.find(music::kMonolith) && data.find(music::kCurse),
          "übrige Musik vorhanden");

    const char* const sounds[] = {
        sound::kFlagRise,        sound::kBrickBreak,   sound::kFinishLevel,     sound::kPowerup,
        sound::kTreasure,        sound::kWarpstoneFly, sound::kSwitchDown,      sound::kSwitchUp,
        sound::kSecretSwitch,    sound::kTimeBomb,     sound::kTeleporterOpen,  sound::kTeleportLoop,
        sound::kTeleporterClose, sound::kGooCooking,   sound::kCookingComplete, sound::kSelect,
        sound::kBadSelect,       sound::kBootyLoop,    sound::kMenuLoop,        sound::kMenuSelect,
        sound::kMenuActivate,    sound::kGruntPuddle,  sound::kExitDisappear};
    std::string missing_sounds;
    for (const char* s : sounds)
        if (!has_wav(data, s)) missing_sounds += std::string(" ") + s;
    for (int i = 1; i <= 4; ++i)
        if (!has_wav(data, sound::kImpactPrefix + std::to_string(i))) missing_sounds += " IMPACTMM" + std::to_string(i);
    for (const char* k : {"EXPLODE", "MELT", "FALL", "SQUASH", "BURN", "SHATTER", "HOLE", "SINK", "ELECTROCUTE"})
        for (uint32_t pick = 0; pick < 3; ++pick)
            if (!has_wav(data, death_sound_path(k, pick))) missing_sounds += " " + death_sound_path(k, pick);
    for (int area = 1; area <= 8; ++area) {
        const std::string h = static_hazard_sound_path(area);
        if (!h.empty() && !has_wav(data, h)) missing_sounds += " " + h;
        if (!has_wav(data, area_sound_path(area, "ROCKBREAK"))) missing_sounds += " ROCKBREAK" + std::to_string(area);
    }
    check(missing_sounds.empty(), "alle Geräusche der Tabelle in GRUNTZ.REZ" + missing_sounds);

    // Ambient-Objekte aller Level (Gebiet aus dem Bildverweis LEVEL_ des Levels).
    size_t ambient = 0, ambient_found = 0, loops = 0, silent = 0;
    std::string ambient_missing;
    for (const RezArchive* archive : {&data.rez(), data.patch()}) {
        for (const RezEntry& e : archive->entries()) {
            if (!ends_with(e.name, ".WWD")) continue;
            const WwdLevel w = WwdLevel::decode(archive->data(e));
            const std::string area_images = w.resolve_image_set("LEVEL_X");
            const int area = std::atoi(area_images.c_str() + 4);
            for (const WwdObject& o : w.main_plane().objects) {
                if (o.logic != "GlobalAmbientSound") continue;
                ++ambient;
                if (o.move_rect.right == 0) ++loops;
                const std::string p = ambient_sound_path(area, o.sound);
                // "AREA6LOOP" liegt nicht im Archiv, das Original bleibt still (Karte 3521).
                if (p.empty() && o.sound.find("AREA6LOOP") != std::string::npos) {
                    ++silent;
                    ++ambient_found;
                } else if (!p.empty() && has_wav(data, p))
                    ++ambient_found;
                else
                    ambient_missing += " " + e.path + ":" + o.sound;
            }
        }
    }
    check(silent > 0 && ambient_sound_path(6, "LEVEL_AMBIENT_AREA6LOOP").empty(), "AREA6LOOP bleibt stumm");
    check(ambient > 0 && ambient_found == ambient, "alle " + num(ambient) +
                                                       " GlobalAmbientSound-Objekte finden ihre WAV (" + num(loops) +
                                                       " als Schleife)" + ambient_missing);

    // Ereignisse in ANI-Bildern.
    size_t events = 0, names = 0, found = 0;
    std::map<std::string, size_t> unresolved;
    for (const RezEntry& e : data.rez().entries()) {
        if (!ends_with(e.name, ".ANI")) continue;
        const int area = e.path.compare(0, 4, "AREA") == 0 ? std::atoi(e.path.c_str() + 4) : 1;
        const Animation a = Animation::decode(data.rez().data(e));
        for (const AnimationFrame& f : a.frames) {
            if (f.event.empty()) continue;
            ++events;
            for (const std::string& p : animation_event_sounds(f.event, area)) {
                ++names;
                if (has_wav(data, p))
                    ++found;
                else
                    ++unresolved[p];
            }
        }
    }
    std::string list;
    for (const auto& kv : unresolved) list += " " + kv.first;
    std::printf("     ANI-Ereignisse %zu, Tonnamen %zu, gefunden %zu, fehlen:%s\n", events, names, found, list.c_str());
    check(events > 0 && names >= events && found == names,
          "alle Tonnamen aus ANI-Ereignissen finden ihre WAV (" + num(found) + " von " + num(names) + ")");
}
