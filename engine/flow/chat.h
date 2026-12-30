#pragma once
// The chat of a network game (GRU-7631, docs/module-netz.md "Chat"): the line being typed and the lines of all players.
// Behaviour and places as in Gruntz.exe 1.01 (0x00421bb0 to 0x004222b0, 0x00420f50). Knows neither network nor keys.
#include <deque>
#include <memory>
#include <string>

#include "scene/sprite_cache.h"

namespace gruntz {

class BitmapFont;
class GameData;
class Surface;

// Where the chat is drawn, in pixels of the picture: the playfield of a level or the 640x480 page of the lobby.
struct ChatArea {
    int x = 0, y = 0, w = 0, h = 0;
    int lines_top = 0;    // the lines begin this far below y
    bool page = false;    // on a menu page: dark ground behind the lines, and a hint how to open the chat
    bool folded = false;  // the side bar is folded away: the wide box
};

class Chat {
public:
    static constexpr size_t kMaxTyped = 80;  // 0x00421d70
    static constexpr size_t kMaxLines = 8;   // 0x004d00d0

    explicit Chat(const GameData& data);
    ~Chat();
    Chat(const Chat&) = delete;
    Chat& operator=(const Chat&) = delete;

    bool is_open() const { return open_; }
    void open();
    void close();
    const std::string& typed() const { return typed_; }
    // The keys of one frame for the open line. Returns the text to send when Enter ends it, and closes the line. On an
    // empty line Enter does nothing, as in the original.
    std::string type(const std::string& text, size_t backspaces, bool enter);

    struct Line {
        std::string text;
        int seat = 0;  // gives the colour
    };
    void add(const std::string& name, const std::string& text, int seat);
    const std::deque<Line>& lines() const { return lines_; }
    void clear_lines() { lines_.clear(); }
    void update(int ms);

    void draw(Surface& target, const ChatArea& area);
    // Is this point on the open box? A click there is none on the playfield (0x00421150).
    bool covers(const ChatArea& area, int px, int py) const;

private:
    void draw_lines(Surface& target, const ChatArea& area) const;
    void draw_box(Surface& target, const ChatArea& area);

    const GameData& data_;
    SpriteCache sprites_;
    std::unique_ptr<BitmapFont> font_;
    bool font_wanted_ = true;
    bool open_ = false;
    std::string typed_;
    std::deque<Line> lines_;
    int line_ms_ = 0;  // since the oldest line became the oldest
    int caret_ms_ = 0;
};

}  // namespace gruntz
