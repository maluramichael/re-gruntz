// Menüseiten Optionen und eigene Level (Karte 3264). Das Original hatte dafür Windows-Dialoge in der Exe; hier
// Menüseiten mit Schrift, Knöpfen und Tönen des Menüs (06.12.2026). Aufbau: docs/module-frontend.md.

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/rez_archive.h"
#include "check.h"
#include "core/file.h"
#include "core/game_options.h"
#include "flow/save_game.h"
#include "flow/session.h"
#include "made_up_level.h"
#include "os_compat.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

std::string num(long long v) {
    return std::to_string(v);
}

struct LevelSink : SoundSink {
    float got_sound = -1, got_music = -1;
    int levels_calls = 0;
    Handle play(const std::string&, float, float, bool) override { return 0; }
    void stop(Handle) override {}
    void set_volume(Handle, float) override {}
    void stop_all() override {}
    void music(const std::string&, const std::string&) override {}
    void set_levels(float s, float m) override {
        got_sound = s;
        got_music = m;
        ++levels_calls;
    }
};

// Knopf der aktuellen Seite anklicken (hinfahren, drücken, loslassen), wie ein Skript.
bool press(Session& s, const std::string& id) {
    ScriptStep step;
    step.kind = ScriptStep::Kind::Button;
    step.text = id;
    int x = 0, y = 0;
    if (!s.locate(step, x, y)) return false;
    SessionInput in;
    in.pointer.x = x;
    in.pointer.y = y;
    s.update(16, in);
    in.pointer.left = true;
    s.update(16, in);
    in.pointer.left = false;
    s.update(16, in);
    return true;
}

std::string temp_dir(const char* name) {
    const char* t = std::getenv("TEMP");
    const std::string dir = path_join(t ? t : ".", name);
    _mkdir(dir.c_str());
    return dir;
}

}  // namespace

// Menu | Options (sound, music, game settings): Hauptmenü OPTIONZ, je Zeile "<" und ">", Werte gehen sofort an den Ton
// und das Scrollen, gruntz.ini hält sie.
GRUNTZ_TEST_DATA(feature_menu_options) {
    // Datei: schreiben, lesen, Werte außerhalb des Bereichs geklemmt.
    const std::string ini = path_join(temp_dir("re-gruntz-test-options"), "gruntz.ini");
    GameOptions w;
    w.sound = 35;
    w.music = 70;
    w.scroll = 5;
    check(write_game_options(ini, w), "gruntz.ini schreibbar");
    GameOptions r;
    read_game_options(ini, r);
    check(r == w, "gelesen wie geschrieben");
    GameOptions c;
    c.sound = 199;
    c.music = -4;
    c.scroll = 0;
    c.clamp();
    check(c.sound == 100 && c.music == 0 && c.scroll == 1, "Werte geklemmt");
    std::remove(ini.c_str());

    const GameData data(game_dir);
    LevelSink sink;
    Session s(data, 640, 480, &sink);
    s.set_options_file(ini);  // fehlt: Vorgaben
    check(sink.got_sound == 1.0f && sink.got_music == 1.0f, "Vorgabe: volle Lautstärke an den Ton");
    s.jump_to("main");
    const SessionInput idle;
    s.update(16, idle);
    check(press(s, "OPTIONZ") && s.frontend().page() == Frontend::Page::Options, "Hauptmenü OPTIONZ öffnet die Seite");
    s.update(16, idle);
    check(press(s, "SOUND-") && press(s, "SOUND-"), "zweimal Geräusche leiser");
    check(s.frontend().options().sound == 80 && sink.got_sound > 0.79f && sink.got_sound < 0.81f,
          "Geräusche 80 % am Ton (" + num(s.frontend().options().sound) + ")");
    check(press(s, "MUSIC-") && sink.got_music > 0.89f && sink.got_music < 0.91f, "Musik 90 %");
    check(press(s, "SCROLL+") && press(s, "SCROLL+") && press(s, "SCROLL+") && s.frontend().options().scroll == 5,
          "Scrollen bis 5, nicht weiter");
    GameOptions saved;
    read_game_options(ini, saved);
    check(saved == s.frontend().options(), "gruntz.ini nach jeder Änderung geschrieben");
    check(press(s, "BACK") && s.frontend().page() == Frontend::Page::Main, "BACK zurück ins Hauptmenü");

    // Scrollgeschwindigkeit 5 = 700 Pixel je Sekunde im Level.
    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    for (int t = 0; t < 200; t += 20) s.update(20, idle);
    const int x0 = s.level()->cam_x();
    SessionInput right;
    right.scroll_right = true;
    for (int t = 0; t < 200; t += 20) s.update(20, right);
    const int moved = s.level()->cam_x() - x0;
    check(moved >= 130 && moved <= 150, "Level scrollt 140 Pixel in 200 ms (" + num(moved) + ")");
    std::remove(ini.c_str());
}

// Menu | Custom levels: Einzelspieler CUSTOMLEVELZ listet die Questz-Level aus <Spielordner>/Custom, startet eins von
// der Platte und führt danach zurück auf die Seite; Battlez-Karten fehlen, Freischalten bleibt unberührt.
GRUNTZ_TEST_DATA(feature_menu_custom_levels) {
    const GameData data(game_dir);
    const std::string dir = temp_dir("re-gruntz-test-custom");
    // Questz-Level: Level 1 als Datei; Battlez-Karte: dieselbe Datei mit dem Namen einer Battlez-Karte im Kopf.
    const ByteView l1 = data.load("AREA1/WORLDZ/LEVEL1.WWD");
    std::vector<uint8_t> bytes(l1.data, l1.data + l1.size);
    write_file(path_join(dir, "MyQuest.wwd"), bytes);
    const char battlez[] = "Gruntz - Battlez 1";
    std::vector<uint8_t> b = bytes;
    for (size_t i = 0; i < 64; ++i) b[0x10 + i] = i < sizeof(battlez) ? uint8_t(battlez[i]) : 0;
    write_file(path_join(dir, "MyBattle.wwd"), b);

    Session s(data, 640, 480, nullptr);
    s.frontend().set_unlocked(1);
    s.frontend().set_custom_dir(dir);
    s.jump_to("single");
    const SessionInput idle;
    s.update(16, idle);
    check(press(s, "CUSTOMLEVELZ") && s.frontend().page() == Frontend::Page::Custom,
          "Einzelspieler CUSTOMLEVELZ öffnet die Seite");
    const std::vector<std::string>& list = s.frontend().custom_levels();
    check(list.size() == 1 && list[0].find("MyQuest.wwd") != std::string::npos,
          "nur das Questz-Level gelistet (" + num(static_cast<long long>(list.size())) + ")");
    s.frontend().set_loading_auto_ms(0);
    check(press(s, "CUSTOM1"), "Eintrag angeklickt");
    for (int t = 0; t < 3000 && !s.level(); t += 20) s.update(20, idle);
    check(s.level() && s.level()->path().find("MyQuest.wwd") != std::string::npos, "Level von der Platte gestartet");
    check(s.level() && s.level()->area() == 1, "Gebiet aus dem Bildersatz (AREA1)");
    SessionInput esc;
    esc.escape = true;
    for (int t = 0; t < 200; t += 20) s.update(20, idle);
    s.update(20, esc);
    s.update(20, idle);
    check(press(s, "YES") && !s.level() && s.frontend().page() == Frontend::Page::Custom,
          "Esc, Yes: zurück zu den eigenen Leveln");
    check(!s.frontend().level_won(path_join(dir, "MyQuest.wwd")) && s.frontend().unlocked() == 1,
          "eigenes Level schaltet nichts frei");
    std::remove(path_join(dir, "MyQuest.wwd").c_str());
    std::remove(path_join(dir, "MyBattle.wwd").c_str());
}

// Menu | Custom levels: more than eight files are listed seven to a page, MORE LEVELZ turns the page and wraps around.
GRUNTZ_TEST_DATA(feature_menu_custom_levels_pages) {
    const GameData data(game_dir);
    const std::string dir = temp_dir("re-gruntz-test-custom-pages");
    std::vector<std::string> files;
    for (int i = 1; i <= 20; ++i) {
        files.push_back(path_join(dir, "Level" + std::string(i < 10 ? "0" : "") + num(i) + ".wwd"));
        write_file(files.back(), gruntz::test::made_up_level());
    }

    Session s(data, 640, 480, nullptr);
    s.frontend().set_custom_dir(dir);
    s.jump_to("single");
    const SessionInput idle;
    s.update(16, idle);
    check(press(s, "CUSTOMLEVELZ") && s.frontend().custom_levels().size() == 20, "20 levels listed");
    const auto has = [&s](const char* id) {
        int x = 0, y = 0;
        return s.frontend().button_center(id, x, y);
    };
    check(has("CUSTOM1") && has("CUSTOM7") && !has("CUSTOM8") && has("MORE"), "page one: seven levels and MORE");
    check(press(s, "MORE") && has("CUSTOM8") && has("CUSTOM14") && !has("CUSTOM7"), "page two");
    check(press(s, "MORE") && has("CUSTOM15") && has("CUSTOM20") && !has("CUSTOM14"), "page three");
    check(press(s, "MORE") && has("CUSTOM1"), "after the last page the first again");
    check(press(s, "MORE") && press(s, "MORE") && press(s, "BACK") && press(s, "CUSTOMLEVELZ") && has("CUSTOM1"),
          "a new visit starts with page one");
    s.frontend().set_loading_auto_ms(0);
    check(press(s, "MORE") && press(s, "MORE") && press(s, "CUSTOM20"), "last entry clicked");
    for (int t = 0; t < 3000 && !s.level(); t += 20) s.update(20, idle);
    check(s.level() && s.level()->path().find("Level20.wwd") != std::string::npos, "the last level starts");
    for (const std::string& f : files) std::remove(f.c_str());
}

namespace {
std::string pose_key(Session& s) {
    std::string k;
    for (const GruntPose& p : s.level()->game().poses())
        k += num(p.id) + ":" + num(p.x) + "," + num(p.y) + "," + num(int(p.action)) + "," + p.tool + ";";
    return k + "t=" + num(s.level()->game().time_ms()) + " coins=" + num(s.level()->game().coins());
}
}  // namespace

// Flow | Save and load game: Seitenleiste Save Game schreibt Level und Befehle, Load Game bzw. Einzelspieler LOADGAME
// spielt sie nach; danach stehen Grunts, Zeit und Münzen wie beim Speichern.
GRUNTZ_TEST_DATA(flow_save_load_game) {
    const std::string path = path_join(temp_dir("re-gruntz-test-save"), "savegame.txt");
    std::remove(path.c_str());
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.set_save_file(path);
    s.start_level("AREA1/WORLDZ/LEVEL1.WWD");
    const SessionInput idle;
    for (int t = 0; t < 7000; t += 20) s.update(20, idle);
    LevelPlay* lp = s.level();
    int gx = 0, gy = 0;
    check(lp->own_grunt_screen(1, gx, gy), "Grunt 1 sichtbar");
    lp->game().select_rect(0, 0, lp->view().width(), lp->view().height());
    lp->game().command_move(lp->cam_x() + gx + 96, lp->cam_y() + gy + 64);
    for (int t = 0; t < 3000; t += 20) s.update(20, idle);
    check(press(s, "TAB:GAMETAB") && press(s, "SAVE") && file_exists(path), "Save Game schreibt den Spielstand");
    // Zum Vergleich genau jetzt speichern (der Knopf speichert vor dem Schritt seines Bilds).
    check(s.save_game(), "speichern");
    const std::string saved = pose_key(s);
    SaveGame sg;
    const bool read_ok = read_save_game(path, sg);
    check(read_ok && sg.level_path == "AREA1/WORLDZ/LEVEL1.WWD" && sg.commands.size() >= 2,
          "Datei lesbar: Level und " + num(static_cast<long long>(sg.commands.size())) + " Befehle");

    lp->game().command_move(lp->cam_x() + gx - 64, lp->cam_y() + gy);
    for (int t = 0; t < 4000; t += 20) s.update(20, idle);
    check(pose_key(s) != saved, "danach weitergespielt, Zustand anders");
    // Load Game lädt im Bild des Klicks; danach läuft das Loslassen noch einen Schritt.
    ScriptStep st;
    st.kind = ScriptStep::Kind::Button;
    st.text = "LOAD";
    SessionInput at;
    check(s.locate(st, at.pointer.x, at.pointer.y), "Knopf Load Game gefunden");
    s.update(16, at);
    at.pointer.left = true;
    s.update(16, at);
    const std::string loaded = s.level() ? pose_key(s) : std::string();
    check(loaded == saved, "Load Game: derselbe Zustand wie beim Speichern (" + loaded + ")");
    at.pointer.left = false;
    s.update(16, at);

    SessionInput esc;
    esc.escape = true;
    for (int t = 0; t < 100; t += 20) s.update(20, idle);
    s.update(20, esc);
    s.update(20, idle);
    check(press(s, "YES") && !s.level(), "Level verlassen");
    s.jump_to("single");
    s.update(16, idle);
    const bool clicked = press(s, "LOADGAME");
    // press läuft nach dem Laden noch einen Schritt (Loslassen): Levelzeit höchstens 20 ms weiter.
    const uint32_t lt = s.level() ? s.level()->game().time_ms() : 0;
    check(clicked && s.level() && lt >= sg.time_ms && lt <= sg.time_ms + 20,
          "Einzelspieler LOADGAME lädt den Stand (Levelzeit " + num(lt) + ")");
    std::remove(path.c_str());
}
