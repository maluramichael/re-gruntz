#pragma once
// Testskript für gruntz.exe -script: Eingaben und Bildaufnahmen zu festen Zeitpunkten, damit sich Menüablauf und
// Laufbefehle ohne echte Maus belegen lassen (Entwicklungsrechner und XP-Testrechner, keine Eingabe-Automatik nötig).
//
// Schreibweise: Schritte mit ';' getrennt, jeder "t=<ms>:<befehl> <werte>" (Zeit ab Programmstart in Ablaufzeit,
// siehe Session) oder "+<ms>:<befehl>" (nach dem vorigen Schritt); ohne Zeitangabe gilt die Zeit des vorigen.
// Koordinaten x y sind Bildpixel (640x480 bei -res 640x480), unabhängig von -scale. Statt Leerzeichen trennt auch ','
// die Wörter, dann braucht das Skript auf der Befehlszeile keine Anführungszeichen ("t=7000:grunt,1;+300:rtile,20,13").
//   move x y            Maus hinbewegen
//   click x y           Linksklick (Menüknopf, Grunt wählen, Werkzeugbefehl)
//   sclick x y          Linksklick mit Umschalt (zur Auswahl hinzufügen)
//   rclick x y          Rechtsklick (laufen)
//   drag x0 y0 x1 y1    Rahmen mit links aufziehen
//   esc                 Esc drücken und loslassen
//   key CODE            Taste im Level (Windows-Tastencode als Zahl, flow/keys.h; 219 '[', 221 ']', 189 '-', 187 '+')
//   ckey CODE           the same key with Ctrl held
//   button ID           Linksklick auf einen Menüknopf ("SINGLEPLAYER", "QUICKSTART", "STAGE1" ...)
//                       oder im Level auf die Seitenleiste ("PAUSE", "QUIT", Reiter "TAB:GAMETAB" ...)
//   grunt N             Linksklick auf den N-ten eigenen Grunt (1 = erster)
//   tile TX TY          Linksklick auf die Mitte der Kachel (TX, TY) der Hauptebene
//   rtile TX TY         Rechtsklick auf die Mitte der Kachel (TX, TY)
//   cam X Y             Kamera im Level auf Weltpixel (X, Y) setzen
//   teleport TX TY      Entwicklerhilfe: ersten eigenen Grunt auf die Kachel setzen, Kamera dorthin
//   give WERKZEUG       Entwicklerhilfe: ersten eigenen Grunt ausrüsten ("GAUNTLETZ", "WARPSTONEZ1" ...)
//   shot DATEI          Bild nach dem Zeichnen als BMP speichern
//   quit                Programm beenden
// "-script @datei" liest die Schritte aus einer Datei: je Zeile einer oder mehrere, Zeilen mit # sind Kommentare.
// Beispiel: -script "t=7000:grunt 1; +300:rtile 20 13; +2500:shot lauf.bmp; +100:quit"
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <vector>

#include "flow/pointer.h"

namespace gruntz {

struct ScriptStep {
    enum class Kind {
        Move,
        Click,
        ShiftClick,
        RightClick,
        Drag,
        Escape,
        Button,
        Grunt,
        Tile,
        RightTile,
        Camera,
        Shot,
        Quit,
        Teleport,
        Give,
        Key,
        CtrlKey
    };
    int32_t time_ms = 0;
    Kind kind = Kind::Move;
    int v[4] = {0, 0, 0, 0};
    std::string text;  // Button: Knopfname, Shot: Datei, Give: Werkzeug
};

// "@datei": Inhalt der Datei als Skripttext (Zeilen zu Schritten), sonst der Text selbst. Wirft, wenn sie fehlt.
std::string load_script_text(const std::string& arg);
// Wirft std::runtime_error mit deutscher Meldung (Schritt und Grund), wenn das Skript nicht lesbar ist.
std::vector<ScriptStep> parse_script(const std::string& text);

// Was das Skript in einem Bild vorgibt.
struct ScriptFrame {
    PointerInput pointer;
    bool escape = false;
    std::vector<int> keys;  // in diesem Bild gedrückt
    bool ctrl = false;      // with Ctrl
    bool camera = false;
    int cam_x = 0, cam_y = 0;
    std::vector<std::string> shots;     // nach dem Zeichnen speichern
    bool quit = false;                  // nach den Bildaufnahmen beenden
    std::vector<ScriptStep> actions;    // Entwicklerhilfen (teleport, give), siehe Session::script_action
    std::vector<std::string> messages;  // für das Log (z. B. Knopf nicht gefunden)
};

// Spielt die Schritte ab: fällige Schritte werden in Teilschritte zerlegt (hinfahren, drücken, loslassen), je Bild
// einer, damit Menü und Spiel jede Flanke sehen. Mauslage und Tasten bleiben bis zum nächsten Teilschritt stehen.
class ScriptPlayer {
public:
    // Bildpixel eines Ziels (button, grunt, tile, rtile) zur Zeit des Teilschritts; false, wenn es das Ziel nicht gibt.
    using Locator = std::function<bool(const ScriptStep& step, int& x, int& y)>;

    explicit ScriptPlayer(std::vector<ScriptStep> steps);

    ScriptFrame frame(int32_t now_ms, const Locator& locate);
    bool done() const { return next_ >= steps_.size() && queue_.empty(); }

private:
    struct Micro {
        enum class Op { State, Locate, Camera, Shot, Quit, Action, Key };
        Op op = Op::State;
        PointerInput pointer;
        bool escape = false;
        ScriptStep step;  // Locate, Camera, Shot
    };
    void expand(const ScriptStep& s, std::deque<Micro>& out) const;
    static void click_states(int x, int y, bool right, bool shift, std::deque<Micro>& out);

    std::vector<ScriptStep> steps_;
    size_t next_ = 0;
    std::deque<Micro> queue_;
    PointerInput pointer_;
    bool escape_ = false;
};

}  // namespace gruntz
