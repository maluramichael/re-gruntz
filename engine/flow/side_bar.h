#pragma once
// Seitenleiste im Level (Karte 3263): 160 Pixel breit am rechten Bildrand, oben fünf Reiter (Gruntz, Resource, Statz,
// Multiplayer, Game). Bilder aus GAME/IMAGEZ/STATUSBAR, Lage und Inhalt der Reiter nach Dizgruntled draw/SideBar.ts
// (Stellen relativ zur Mitte der Leiste, Bilder um ihren Anker gezeichnet). Gruntz: Öfen und Brunnen mit Goo;
// Resource: Grunt-Maschine mit den 12 Plätzen und dem nächsten Megaphon-Gegenstand; Game: Warpsteine, Pause, Quit
// (Save und Load sind gezeichnet, tun aber noch nichts, Karte 3262). Statz und Multiplayer zeigen nur den Rahmen.
#include <string>

#include "flow/pointer.h"

namespace gruntz {

class Game;
class SpriteCache;
class Surface;
struct Sprite;

class SideBar {
public:
    static constexpr int kWidth = 160;
    static constexpr int kHeight = 480;
    enum class Tab { Gruntz, Resource, Statz, Multiplayer, Game };
    enum class Action { None, Pause, Quit };

    explicit SideBar(SpriteCache& sprites) : sprites_(sprites) {}

    // Maus in Bildpixeln, left = linke Kante der Leiste. Ein Linksklick (beim Drücken) in der Leiste wechselt den
    // Reiter oder löst einen Knopf aus. Läuft jedes Bild, auch in der Pause.
    Action update(const PointerInput& p, int left);
    void draw(Surface& s, int left, const Game& game, int warpstones);

    Tab tab() const { return tab_; }
    void set_tab(Tab t) { tab_ = t; }
    // Mitte eines Knopfs des Game-Reiters ("PAUSE", "QUIT") bzw. eines Reiters ("TAB:GAME") in Bildpixeln, für
    // Skripte und Tests; false, wenn unbekannt.
    bool button_center(const std::string& name, int left, int& x, int& y);

private:
    const Sprite* img(const std::string& path, int frame = 1, const std::string& color = std::string());
    void put(Surface& s, const std::string& path, int frame, int dx, int dy, const std::string& color = std::string());
    bool hit(const std::string& path, int dx, int dy, int x, int y);

    SpriteCache& sprites_;
    Tab tab_ = Tab::Gruntz;
    int left_ = 0;  // linke Kante beim letzten update/draw
    int mouse_x_ = -1, mouse_y_ = -1;
    bool was_left_ = true;  // erst nach dem Loslassen scharf
};

}  // namespace gruntz
