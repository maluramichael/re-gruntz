#pragma once
// What the window, a script or a test hands to the session for one frame (flow/session.h).
#include <string>
#include <vector>

#include "flow/pointer.h"

namespace gruntz {

struct SessionInput {
    PointerInput pointer;  // Bildpixel
    bool escape = false;   // Esc gedrückt (Zustand)
    bool pause = false;  // P gedrückt (Zustand): Level anhalten oder weiter (Taste vermutet, nicht am Original geprüft)
    // Vorläufige Tasten, bis das Spielmenü (Karte 3263) Knöpfe dafür hat: R Level neu, C zurück zum Kontrollpunkt.
    bool restart = false;
    bool checkpoint = false;
    bool scroll_left = false, scroll_right = false, scroll_up = false, scroll_down = false;
    bool edge_scroll = false;
    bool tool_key = false, toy_key = false;  // T und Y (LevelInput)
    std::vector<int> keys;  // Karte 3442: in diesem Bild neu gedrückte Tasten (flow/keys.h), siehe LevelInput
    std::string text;       // typed characters of this frame (Window::take_text), for the chat
    bool ctrl = false;
};

}  // namespace gruntz
