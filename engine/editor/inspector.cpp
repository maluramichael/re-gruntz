#include "editor/inspector.h"

#include <algorithm>

#include "editor/level_document.h"
#include "frontend/font.h"
#include "game/tile_rules.h"
#include "gfx/surface.h"
#include "mods/object_fields.h"

namespace gruntz {
namespace {

constexpr int kValueX = 104, kMargin = 6;
constexpr size_t kMaxTyped = 128;
constexpr uint32_t kBack = rgb(24, 26, 32), kEditedBack = rgb(60, 66, 84), kTitle = rgb(255, 216, 96);
constexpr uint32_t kName = rgb(150, 156, 170), kValue = rgb(232, 234, 240), kChanged = rgb(120, 224, 120);

// The part that fits into `width`, from the start or, while typing, from the end.
std::string fitted(const BitmapFont& font, std::string text, int width, bool keep_end) {
    while (!text.empty() && font.text_width(text) > width) text.erase(keep_end ? 0 : text.size() - 1, 1);
    return text;
}

std::vector<Inspector::Row> object_rows(const LevelDocument& document, const ObjectKey& key, const WwdObject& object) {
    std::vector<Inspector::Row> rows;
    for (const ObjectField& field : object_fields()) {
        Inspector::Row row{field.name, field_value(object, field)};
        row.changed = document.field_changed(key, field.name);
        rows.push_back(row);
    }
    return rows;
}

std::vector<Inspector::Row> tile_rows(const LevelDocument& document, int x, int y, int32_t number) {
    Inspector::Row value{"number", std::to_string(number)};
    value.changed = document.tile_changed(x, y);
    Inspector::Row kind{"kind", TileRules(level_area_number(document.level())).type_name(number)};
    kind.editable = false;
    return {value, kind};
}

}  // namespace

void Inspector::show(const LevelDocument& document, const Selection& selection) {
    std::string shown;
    rows_.clear();
    title_ = "Nothing selected";
    const ObjectKey key = selection.object.value_or(ObjectKey());
    const WwdObject* object = selection.object ? document.object(key) : nullptr;
    if (object) {
        shown = "object " + key_text(key);
        title_ = object->logic + " " + key_text(key);
        rows_ = object_rows(document, key, *object);
    } else if (selection.tile) {
        const int x = selection.tile->first, y = selection.tile->second;
        const std::optional<int32_t> number = document.tile(x, y);
        shown = "tile " + std::to_string(x) + " " + std::to_string(y);
        title_ = "Tile " + std::to_string(x) + ", " + std::to_string(y);
        if (number) rows_ = tile_rows(document, x, y, *number);
    }
    if (shown == shown_) return;
    shown_ = shown;
    first_ = 0;
    edited_.reset();
}

void Inspector::click(int y, int height) {
    edited_.reset();
    if (y < kListTop) return;
    const size_t row = size_t(first_ + (y - kListTop) / kRowHeight);
    if (row < rows_.size() && rows_[row].editable) edit(row, height);
}

void Inspector::scroll(int rows, int height) {
    const int last = (std::max)(0, int(rows_.size()) - visible_rows(height));
    first_ = (std::max)(0, (std::min)(last, first_ + rows));
}

void Inspector::edit(size_t row, int height) {
    edited_ = Edited{row, rows_[row].value};
    if (int(row) < first_) first_ = int(row);
    first_ = (std::max)(first_, int(row) - visible_rows(height) + 1);
}

void Inspector::type(const std::string& text) {
    if (!edited_ || text.empty()) return;
    if (edited_->fresh) edited_->text.clear();
    edited_->fresh = false;
    if (edited_->text.size() + text.size() <= kMaxTyped) edited_->text += text;
}

void Inspector::erase() {
    if (!edited_) return;
    edited_->fresh = false;
    if (!edited_->text.empty()) edited_->text.pop_back();
}

std::optional<Inspector::Entry> Inspector::take_entry() {
    if (!edited_) return std::nullopt;
    Entry entry{rows_[edited_->row].name, edited_->text};
    edited_.reset();
    return entry;
}

void Inspector::edit_next(const std::string& name, int height) {
    const auto at = std::find_if(rows_.begin(), rows_.end(), [&](const Row& r) { return r.name == name; });
    if (at == rows_.end()) return;
    const auto next = std::find_if(at + 1, rows_.end(), [](const Row& r) { return r.editable; });
    if (next != rows_.end()) edit(size_t(next - rows_.begin()), height);
}

void Inspector::draw(Surface& target, const BitmapFont& font, int x, int height) const {
    target.fill_rect(x, 0, kWidth, height, kBack);
    const int value_width = kWidth - kValueX - kMargin;
    constexpr bool kFromStart = false, kFromEnd = true;
    font.draw(target, x + kMargin, 4, fitted(font, title_, kWidth - 2 * kMargin, kFromStart), kTitle);
    const int end = (std::min)(int(rows_.size()), first_ + visible_rows(height));
    for (int i = first_; i < end; ++i) {
        const Row& row = rows_[size_t(i)];
        const int y = kListTop + (i - first_) * kRowHeight;
        font.draw(target, x + kMargin, y, row.name, kName);
        if (edited_ && int(edited_->row) == i) {
            target.fill_rect(x + kValueX - 2, y, value_width + 4, kRowHeight, kEditedBack);
            font.draw(target, x + kValueX, y, fitted(font, edited_->text + "_", value_width, kFromEnd), kValue);
        } else {
            font.draw(target, x + kValueX, y, fitted(font, row.value, value_width, kFromEnd),
                      row.changed    ? kChanged
                      : row.editable ? kValue
                                     : kName);
        }
    }
}

}  // namespace gruntz
