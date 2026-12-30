#include "editor/level_document.h"

#include <algorithm>
#include <iterator>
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

bool LevelDocument::set_tiles(const std::vector<TileChange>& tiles) {
    const WwdPlane& plane = std::as_const(original_).main_plane();
    Step step;
    for (const TileChange& t : tiles) {
        const std::optional<int32_t> now = tile(t.x, t.y);
        if (!now || *now == t.tile || t.tile < WwdPlane::kEmptyTile || t.tile > WwdLevel::kMaxTileNumber) continue;
        TileStep change;
        change.place = {t.y, t.x};
        if (tile_changed(t.x, t.y)) change.before = now;
        if (t.tile != plane.tile(t.x, t.y)) change.after = t.tile;
        step.tiles.push_back(change);
    }
    if (step.tiles.empty()) return false;
    perform(std::move(step));
    return true;
}

bool LevelDocument::set_field(const ObjectKey& key, const std::string& name, const std::string& value) {
    const WwdObject* now = object(key);
    const ObjectField* field = find_object_field(name);
    if (!now || !field) return false;
    WwdObject wanted = *now;
    return set_field_value(wanted, *field, value) && set_object(key, wanted);
}

bool LevelDocument::set_object(const ObjectKey& key, const WwdObject& wanted) {
    const WwdObject* now = object(key);
    if (!now) return false;
    bool changes = false;
    for (const ObjectField& field : object_fields()) {
        const std::string value = field_value(wanted, field);
        if (value == field_value(*now, field)) continue;
        WwdObject checked;
        if (!set_field_value(checked, field, value)) return false;
        changes = true;
    }
    if (!changes) return false;
    perform({{}, {ObjectStep{key, change_of(key), difference(key, wanted)}}});
    return true;
}

bool LevelDocument::remove_object(const ObjectKey& key) {
    if (!object(key)) return false;
    ObjectStep step;
    step.key = key;
    step.before = change_of(key);
    if (original_object(key)) step.after = ObjectDiff{ObjectDiff::Kind::Removed, {}};
    perform({{}, {step}});
    return true;
}

std::optional<ObjectKey> LevelDocument::add_object(const WwdObject& wanted) {
    const auto added = std::count_if(diff_.objects.begin(), diff_.objects.end(),
                                     [](const auto& o) { return o.second.kind == ObjectDiff::Kind::Added; });
    const ObjectKey key{next_new_id(diff_)};
    if (size_t(added) >= kMaxNewObjects || key.id > WwdLevel::kMaxNumber) return std::nullopt;
    perform({{}, {ObjectStep{key, std::nullopt, difference(key, wanted)}}});
    return key;
}

void LevelDocument::join_steps(size_t first) {
    if (done_ != steps_.size() || first + 1 >= done_) return;
    Step joined;
    for (size_t i = first; i < done_; ++i) {
        std::move(steps_[i].tiles.begin(), steps_[i].tiles.end(), std::back_inserter(joined.tiles));
        std::move(steps_[i].objects.begin(), steps_[i].objects.end(), std::back_inserter(joined.objects));
    }
    if (saved_ && *saved_ > first) saved_ = *saved_ == done_ ? std::optional<size_t>(first + 1) : std::nullopt;
    steps_.resize(first);
    steps_.push_back(std::move(joined));
    done_ = steps_.size();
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

std::optional<ObjectDiff> LevelDocument::difference(const ObjectKey& key, const WwdObject& wanted) const {
    const WwdObject* original = original_object(key);
    const WwdObject nothing;
    ObjectDiff change;
    if (!original) change.kind = ObjectDiff::Kind::Added;
    for (const ObjectField& field : object_fields()) {
        const std::string value = field_value(wanted, field);
        if (value != field_value(original ? *original : nothing, field)) change.fields[field.name] = value;
    }
    if (original && change.fields.empty()) return std::nullopt;
    return change;
}

void LevelDocument::perform(Step step) {
    if (saved_ && *saved_ > done_) saved_.reset();
    steps_.resize(done_);
    steps_.push_back(std::move(step));
    redo();
}

void LevelDocument::apply(const Step& step, bool forward) {
    // A joined step can change the same place twice: backwards the first value has to win.
    const auto each = [forward](const auto& changes, auto& map, const auto& place) {
        if (forward)
            for (const auto& c : changes) put(map, place(c), c.after);
        else
            for (auto c = changes.rbegin(); c != changes.rend(); ++c) put(map, place(*c), c->before);
    };
    each(step.tiles, diff_.tiles, [](const TileStep& t) { return t.place; });
    each(step.objects, diff_.objects, [](const ObjectStep& o) { return o.key; });
    ++revision_;
    patched_ = apply_diff(original_, diff_);
}

}  // namespace gruntz
