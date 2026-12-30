#include "editor/inspector.h"

#include <algorithm>
#include <cstdlib>

#include "editor/field_names.h"
#include "editor/level_document.h"
#include "frontend/font.h"
#include "game/tile_rules.h"
#include "gfx/surface.h"
#include "mods/object_fields.h"

namespace gruntz {
namespace {

constexpr int kValueX = 104, kMargin = 6;
constexpr size_t kMaxTyped = 128;
constexpr uint32_t kEditedBack = rgb(60, 66, 84), kTitle = rgb(255, 216, 96);
constexpr uint32_t kName = rgb(150, 156, 170), kValue = rgb(232, 234, 240), kChanged = rgb(120, 224, 120);
constexpr uint32_t kLabel = rgb(140, 200, 255);

// The part that fits into `width`, from the start or, while typing, from the end.
std::string fitted(const BitmapFont& font, std::string text, int width, bool keep_end) {
    while (!text.empty() && font.text_width(text) > width) text.erase(keep_end ? 0 : text.size() - 1, 1);
    return text;
}

std::vector<Inspector::Row> object_rows(const LevelDocument& document, const ObjectKey& key, const WwdObject& object) {
    const std::vector<NamedField> named = named_fields(object.logic);
    std::vector<Inspector::Row> rows, others;
    const auto add = [&](std::vector<Inspector::Row>& to, const ObjectField& field, const std::string& label) {
        Inspector::Row row{field.name, field_value(object, field), label};
        row.changed = document.field_changed(key, field.name);
        to.push_back(row);
    };
    // The kind first, then what matters for it, then the rest.
    for (const NamedField& n : named) add(rows, *find_object_field(n.field), n.label);
    for (const ObjectField& field : object_fields()) {
        const bool shown = std::any_of(named.begin(), named.end(),
                                       [&](const NamedField& n) { return std::string(n.field) == field.name; });
        if (!shown) add(others, field, "");
    }
    rows.insert(rows.begin(), others.front());
    rows.insert(rows.end(), others.begin() + 1, others.end());
    return rows;
}

std::vector<Inspector::Row> tile_rows(const LevelDocument& document, const TileRules& rules, TilePos tile,
                                      int32_t number) {
    Inspector::Row value{"number", std::to_string(number)};
    value.changed = document.tile_changed(tile.x, tile.y);
    Inspector::Row kind{"kind", rules.type_name(number)};
    kind.editable = false;
    return {value, kind};
}

}  // namespace

void Inspector::show(const LevelDocument& document, const Selection& selection) {
    std::string shown;
    rows_.clear();
    logic_.clear();
    if (!tiles_) tiles_.emplace(level_area_number(document.level()));
    title_ = "Nothing selected";
    const ObjectKey key = selection.object.value_or(ObjectKey());
    const WwdObject* object = selection.object ? document.object(key) : nullptr;
    if (object) {
        shown = "object " + key_text(key);
        title_ = object->logic + " " + key_text(key);
        logic_ = object->logic;
        rows_ = object_rows(document, key, *object);
        for (Row& row : rows_) row.meaning = meaning_of(row.name, row.value);
    } else if (selection.tile) {
        const int x = selection.tile->first, y = selection.tile->second;
        const std::optional<int32_t> number = document.tile(x, y);
        shown = "tile " + std::to_string(x) + " " + std::to_string(y);
        title_ = "Tile " + std::to_string(x) + ", " + std::to_string(y);
        if (number) rows_ = tile_rows(document, *tiles_, {x, y}, *number);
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

void Inspector::step(int by) {
    int64_t value = 0;
    if (!edited_ || !parse_number(edited_->text, value) || std::abs(value) > WwdLevel::kMaxNumber) return;
    edited_->text = std::to_string(step_value(logic_, rows_[edited_->row].name, {int32_t(value), by}, *tiles_));
    edited_->fresh = true;
}

std::string Inspector::meaning_of(const std::string& name, const std::string& value) const {
    int64_t number = 0;
    if (!tiles_ || !parse_number(value, number) || std::abs(number) > WwdLevel::kMaxNumber) return "";
    return value_name(logic_, name, int32_t(number), *tiles_);
}

std::optional<Inspector::Entry> Inspector::take_entry() {
    if (!edited_) return std::nullopt;
    Entry entry{rows_[edited_->row].name, edited_->text};
    if (const auto value = value_of_name(logic_, entry.name, entry.value, *tiles_))
        entry.value = std::to_string(*value);
    edited_.reset();
    return entry;
}

void Inspector::edit_next(const std::string& name, int height) {
    const auto at = std::find_if(rows_.begin(), rows_.end(), [&](const Row& r) { return r.name == name; });
    if (at == rows_.end()) return;
    const auto next = std::find_if(at + 1, rows_.end(), [](const Row& r) { return r.editable; });
    if (next != rows_.end()) edit(size_t(next - rows_.begin()), height);
}

void Inspector::draw(Surface& target, const BitmapFont& font, const PanelArea& area) const {
    constexpr bool kFromStart = false;
    font.draw(target, area.x + kMargin, area.y + 4, fitted(font, title_, kWidth - 2 * kMargin, kFromStart), kTitle);
    const int end = (std::min)(int(rows_.size()), first_ + visible_rows(area.height));
    for (int i = first_; i < end; ++i) {
        const Row& row = rows_[size_t(i)];
        const int top = area.y + kListTop + (i - first_) * kRowHeight;
        font.draw(target, area.x + kMargin, top, row.label.empty() ? row.name : row.label,
                  row.label.empty() ? kName : kLabel);
        draw_value(target, font, size_t(i), area);
    }
}

// The number and in grey what it means, a long text from its end on.
void Inspector::draw_value(Surface& target, const BitmapFont& font, size_t row, const PanelArea& area) const {
    const int x = area.x + kValueX, y = area.y + kListTop + (int(row) - first_) * kRowHeight;
    const Row& r = rows_[row];
    const bool edited = edited_ && edited_->row == row;
    const int width = kWidth - kValueX - kMargin;
    if (edited) target.fill_rect(x - 2, y, width + 4, kRowHeight, kEditedBack);
    constexpr bool kFromStart = false, kFromEnd = true;
    const std::string text = fitted(font, edited ? edited_->text + "_" : r.value, width, kFromEnd);
    font.draw(target, x, y, text, r.changed && !edited ? kChanged : r.editable ? kValue : kName);
    const int used = font.text_width(text + " ");
    const std::string meaning = edited ? meaning_of(r.name, edited_->text) : r.meaning;
    if (used < width) font.draw(target, x + used, y, fitted(font, meaning, width - used, kFromStart), kName);
}

}  // namespace gruntz
