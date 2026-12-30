#pragma once
// Pictures to choose from in the panel of the editor, in groups with a title. Coordinates count from its upper left
// corner.
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "editor/panel_area.h"

namespace gruntz {

class BitmapFont;
class Surface;
struct Sprite;

class PicturePalette {
public:
    struct Item {
        std::string label;
        const Sprite* picture = nullptr;  // nothing: an empty box
    };
    struct Group {
        std::string title;
        std::vector<Item> items;
    };
    // cell: side of the square an item gets, larger pictures are drawn smaller.
    PicturePalette(const std::vector<Group>& groups, int width, int cell);

    // Items count on over all groups.
    size_t size() const { return cells_.size(); }
    const std::string& label(size_t item) const { return cells_[item].item.label; }
    bool has_picture(size_t item) const { return cells_[item].item.picture != nullptr; }
    std::optional<size_t> at(int x, int y) const;
    // Where to click for it, for the tests.
    void middle_of(size_t item, int& x, int& y) const;

    std::optional<size_t> selected() const { return selected_; }
    // Also scrolls there when it cannot be seen in a panel of this height.
    void select(size_t item, int height);
    void scroll(int pixels, int height);

    void draw(Surface& target, const BitmapFont& font, const PanelArea& area) const;

private:
    struct Cell {
        Item item;
        int x = 0, y = 0;
    };
    struct Title {
        std::string text;
        int y = 0;
    };
    std::vector<Cell> cells_;
    std::vector<Title> titles_;
    int cell_ = 0, full_height_ = 0, scrolled_ = 0;
    std::optional<size_t> selected_;
};

}  // namespace gruntz
