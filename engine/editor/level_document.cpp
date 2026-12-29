#include "editor/level_document.h"

#include <algorithm>
#include <utility>

#include "mods/object_fields.h"

namespace gruntz {
namespace {

template <class Map, class Value>
void put(Map& map, const typename Map::key_type& key, const std::optional<Value>& value) {
    if (value)
        map[key] = *value;
    else
        map.erase(key);
}

}  // namespace

LevelDocument::LevelDocument(WwdLevel original, LevelDiff diff)
    : original_(std::move(original)), diff_(std::move(diff)), patched_(apply_diff(original_, diff_)) {
    const uint32_t checksum = level_checksum(original_);
    other_original_ = !diff_.empty() && diff_.original != checksum;
    diff_.original = checksum;
}

const WwdObject* LevelDocument::object(const ObjectKey& key) const {
    const auto at = std::find(patched_.keys.begin(), patched_.keys.end(), key);
    return at == patched_.keys.end() ? nullptr : &objects()[size_t(at - patched_.keys.begin())];
}

std::optional<int32_t> LevelDocument::tile(int x, int y) const {
    const WwdPlane& plane = level().main_plane();
    if (x < 0 || y < 0 || x >= plane.tiles_x || y >= plane.tiles_y) return std::nullopt;
    return plane.tiles[size_t(y) * size_t(plane.tiles_x) + size_t(x)];
}

bool LevelDocument::set_tile(int x, int y, int32_t number) {
    const std::optional<int32_t> now = tile(x, y);
    if (!now || *now == number || number < WwdPlane::kEmptyTile || number > WwdLevel::kMaxTileNumber) return false;
    const WwdPlane& plane = std::as_const(original_).main_plane();
    TileStep step;
    step.place = {y, x};
    if (tile_changed(x, y)) step.before = now;
    if (number != plane.tiles[size_t(y) * size_t(plane.tiles_x) + size_t(x)]) step.after = number;
    perform({step, std::nullopt});
    return true;
}

bool LevelDocument::set_field(const ObjectKey& key, const std::string& name, const std::string& value) {
    const WwdObject* now = object(key);
    const ObjectField* field = find_object_field(name);
    if (!now || !field) return false;
    WwdObject wanted = *now;
    if (!set_field_value(wanted, *field, value)) return false;
    const std::string text = field_value(wanted, *field);
    if (text == field_value(*now, *field)) return false;

    ObjectStep step;
    step.key = key;
    step.before = change_of(key);
    ObjectDiff change = step.before.value_or(ObjectDiff());
    const WwdObject* original = original_object(key);
    if (text == field_value(original ? *original : WwdObject(), *field))
        change.fields.erase(name);
    else
        change.fields[name] = text;
    if (change.kind == ObjectDiff::Kind::Added || !change.fields.empty()) step.after = change;
    perform({std::nullopt, step});
    return true;
}

bool LevelDocument::remove_object(const ObjectKey& key) {
    if (!object(key)) return false;
    ObjectStep step;
    step.key = key;
    step.before = change_of(key);
    if (original_object(key)) step.after = ObjectDiff{ObjectDiff::Kind::Removed, {}};
    perform({std::nullopt, step});
    return true;
}

bool LevelDocument::field_changed(const ObjectKey& key, const std::string& field) const {
    const auto at = diff_.objects.find(key);
    return at != diff_.objects.end() && at->second.fields.count(field) != 0;
}

bool LevelDocument::undo() {
    if (!can_undo()) return false;
    constexpr bool kBack = false;
    apply(steps_[--done_], kBack);
    return true;
}

bool LevelDocument::redo() {
    if (!can_redo()) return false;
    constexpr bool kForward = true;
    apply(steps_[done_++], kForward);
    return true;
}

std::optional<ObjectDiff> LevelDocument::change_of(const ObjectKey& key) const {
    const auto at = diff_.objects.find(key);
    if (at == diff_.objects.end()) return std::nullopt;
    return at->second;
}

const WwdObject* LevelDocument::original_object(const ObjectKey& key) const {
    int32_t nth = 0;
    for (const WwdObject& o : original_.main_plane().objects)
        if (o.id == key.id && ++nth == key.nth) return &o;
    return nullptr;
}

void LevelDocument::perform(Step step) {
    if (saved_ && *saved_ > done_) saved_.reset();
    steps_.resize(done_);
    steps_.push_back(std::move(step));
    redo();
}

void LevelDocument::apply(const Step& step, bool forward) {
    if (step.tile) put(diff_.tiles, step.tile->place, forward ? step.tile->after : step.tile->before);
    if (step.object) put(diff_.objects, step.object->key, forward ? step.object->after : step.object->before);
    patched_ = apply_diff(original_, diff_);
}

}  // namespace gruntz
