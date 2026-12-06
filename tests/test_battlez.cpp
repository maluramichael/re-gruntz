// Battlez (Karte 3406): Menüseite mit den Schlachtfeldern aus GAME/BATTLEZ, Laden einer Karte.
#include <string>

#include "assets/rez_archive.h"
#include "check.h"
#include "flow/session.h"
#include "frontend/frontend.h"

using namespace gruntz;
using gruntz::test::check;

namespace {
bool press_button(Session& s, const std::string& id) {
    ScriptStep st;
    st.kind = ScriptStep::Kind::Button;
    st.text = id;
    SessionInput in;
    if (!s.locate(st, in.pointer.x, in.pointer.y)) return false;
    s.update(16, in);
    in.pointer.left = true;
    s.update(16, in);
    in.pointer.left = false;
    s.update(16, in);
    return true;
}
}  // namespace

// Menu | Battlez: Einzelspieler BATTLEZ öffnet die Liste der Karten (Übung zuerst, dann nach der Zahl im Kopf),
// ein Eintrag lädt die Karte aus dem Archiv, Esc führt zurück auf die Seite.
GRUNTZ_TEST_DATA(feature_menu_battlez) {
    const GameData data(game_dir);
    Session s(data, 640, 480, nullptr);
    s.jump_to("single");
    SessionInput idle;
    s.update(16, idle);
    check(press_button(s, "BATTLEZ") && s.frontend().page() == Frontend::Page::Battlez, "Einzelspieler BATTLEZ öffnet die Seite");
    const std::vector<std::string>& list = s.frontend().battlez_levels();
    check(list.size() == 9 && list[0] == "GAME/BATTLEZ/TRAINING.WWD", "9 Karten, Übung zuerst (" + std::to_string(list.size()) + ")");
    check(list.size() == 9 && list[1] == "GAME/BATTLEZ/RUMBLE IN THE ROCKZ.WWD" && list[8] == "GAME/BATTLEZ/STAR WARZ.WWD",
          "danach nach der Zahl im Kopf (Battlez 1 bis 29)");
    check(press_button(s, "BATTLE1"), "Eintrag angeklickt");
    for (int t = 0; t < 4000 && !s.level(); t += 20) s.update(20, idle);
    check(s.level() && s.level()->path() == "GAME/BATTLEZ/TRAINING.WWD", "Karte aus dem Archiv gestartet");
    SessionInput esc;
    esc.escape = true;
    for (int t = 0; t < 200; t += 20) s.update(20, idle);
    s.update(20, esc);
    s.update(20, idle);
    check(!s.level() && s.frontend().page() == Frontend::Page::Battlez, "Esc: zurück zu den Battlez-Karten");
    check(!s.frontend().level_won("GAME/BATTLEZ/TRAINING.WWD"), "Battlez schaltet keine Questz-Level frei");
}
