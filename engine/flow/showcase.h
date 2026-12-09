#pragma once
// Schaufenster (HANDBUCH.md Abschnitt 31, -showcase): der Kampagnenfahrer (flow/campaign_player.h) spielt das Spiel
// sichtbar in einer Kachel. Hier die Regeln ohne Fenster: Tempostufen, Pause bis zum nächsten Bild, Einblendung. Das
// Fenster und die Schleife stehen in app/showcase.cpp. Vorlage: re-evermore engine/autopilot/showcase.{h,cpp}.
#include <optional>
#include <string>

namespace gruntz {

constexpr int kMaxShowcaseSpeed = 128;                    // höchste Stufe mit Takt
constexpr int kShowcaseUnlocked = 2 * kMaxShowcaseSpeed;  // die Stufe darüber: ungebremst ("max")
constexpr int kShowcaseFilmSpeed = 16;                    // Mindesttempo in Filmen ohne Ton
constexpr double kShowcaseLinger = 10;                    // Sekunden Schlussbild

// "-showcase-speed": 1 bis 128 oder "max" (kShowcaseUnlocked); alles andere gilt als 1.
int parse_showcase_speed(const std::string& text);
// Außenmaß einer Kachel in echten Pixeln.
struct ShowcaseTile {
    int x = 0, y = 0, w = 0, h = 0;
};
// "x,y,b,h"; leer bei einem Schreibfehler oder b, h <= 0.
std::optional<ShowcaseTile> parse_showcase_tile(const std::string& text);
enum class Scene { Game, Movie };
enum class Sound { Off, On };
// Sekunden Uhrzeit für einen Schritt der Spielzeit (step_ms). Im Film läuft es ohne Ton mindestens mit
// kShowcaseFilmSpeed. Ungebremst 0.
double showcase_step_seconds(int step_ms, int speed, Scene scene, Sound sound);
// Pause ab dem Ende des Zeichnens bis zum nächsten gezeichneten Bild: doppelt so lang, wie das letzte gekostet hat,
// mindestens 7 ms, höchstens 0,25 s. Ab Beginn gemessen wäre sie bei teuren Bildern schon um und max bliebe bei 1x.
double showcase_present_gap(double draw_seconds);
// Tempo nach + (direction > 0) bzw. -: verdoppelt oder halbiert, 1 bis kMaxShowcaseSpeed, darüber ungebremst.
int showcase_speed_step(int speed, int direction);
// Bis zu 2x wird jedes Bild gezeichnet, darüber nur nach der Pause.
bool showcase_draws_every_step(int speed);
// "4x" bzw. "max".
std::string showcase_speed_caption(int speed);
// Einblendung oben rechts: laufendes Level und Zahl der Hilfen (ein Lauf mit Spielerbefehlen hat keine).
std::string showcase_caption(const std::string& level, int helps, int speed);
// Schlusstext: "fertig, Hilfen: n" wenn alle Level gespielt sind, sonst mit der Zahl.
std::string showcase_end_caption(int won, int total, int helps);

}  // namespace gruntz
