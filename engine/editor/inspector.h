#pragma once
// The panel at the right edge of the editor: every value of the selected object or tile in a list. A click on a value
// edits it, Enter takes it, Tab takes it and goes to the next one, Esc drops it. A value with names ("CLUB" for tool 4)
// can be typed as such, or stepped through.
#include <optional>
#include <string>
#include <vector>

#include "editor/panel_area.h"
#include "game/tile_rules.h"
#include "mods/level_diff.h"

namespace gruntz {

class BitmapFont;
class LevelDocument;
class Surface;

// What is selected: an object, or else a tile.
struct Selection {
    std::optional<ObjectKey> object;
    std::optional<std::pair<int, int>> tile;  // x, y
};

class Inspector {
public:
    static constexpr int kWidth = 232, kRowHeight = 16, kListTop = 24;

    struct Row {
        std::string name, value;
        std::string label, meaning;  // for a player (editor/field_names.h), "" without one
        bool editable = true;
        bool changed = false;  // other than in the original
    };

    // Shows the selection as it is in the document now. Another selection ends the editing of a value.
    void show(const LevelDocument& document, const Selection& selection);
    const std::vector<Row>& rows() const { return rows_; }

    // A click at y pixels below the top of the panel, which is `height` pixels high.
    void click(int y, int height);
    void scroll(int rows, int height);

    bool editing() const { return edited_.has_value(); }
    std::string edited_name() const { return edited_ ? rows_[edited_->row].name : std::string(); }
    void type(const std::string& text);
    void erase();
    void step(int by);  // to the next value with a name, 1 or -1
    void cancel() { edited_.reset(); }
    // The typed value for the document, nothing when none is being edited. Ends the editing.
    struct Entry {
        std::string name, value;
    };
    std::optional<Entry> take_entry();
    void edit_next(const std::string& name, int height);  // the editable row after this one

    void draw(Surface& target, const BitmapFont& font, const PanelArea& area) const;

private:
    struct Edited {
        size_t row = 0;
        std::string text;
        bool fresh = true;  // the first typed character replaces the old value
    };
    void edit(size_t row, int height);
    std::string meaning_of(const std::string& name, const std::string& value) const;
    void draw_value(Surface& target, const BitmapFont& font, size_t row, const PanelArea& area) const;
    static int visible_rows(int height) { return (height - kListTop) / kRowHeight; }

    std::string title_, shown_;       // shown_: which object or tile
    std::string logic_;               // kind of the object
    std::optional<TileRules> tiles_;  // of the area
    std::vector<Row> rows_;
    int first_ = 0;
    std::optional<Edited> edited_;
};

}  // namespace gruntz
