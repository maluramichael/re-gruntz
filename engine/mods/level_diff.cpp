#include "mods/level_diff.h"

#include <algorithm>
#include <cstdio>
#include <sstream>
#include <stdexcept>

#include "assets/rez_archive.h"
#include "mods/object_fields.h"

namespace gruntz {
namespace {

constexpr char kHeader[] = "re-gruntz level diff 1";
constexpr size_t kMaxNewObjects = 10000;  // the largest original level has 1281 objects
constexpr int64_t kMaxCoordinate = 4096;  // like the tiles per axis in WwdLevel::decode

class Fnv1a {
public:
    void add(const std::string& bytes) {
        for (const char c : bytes) hash_ = (hash_ ^ uint8_t(c)) * 0x01000193u;
        hash_ = (hash_ ^ 0xFFu) * 0x01000193u;  // end mark: "ab" "c" is not "a" "bc"
    }
    uint32_t value() const { return hash_; }

private:
    uint32_t hash_ = 0x811C9DC5u;
};

std::string trimmed(const std::string& s) {
    const char* const blank = " \t\r";
    const size_t from = s.find_first_not_of(blank);
    return from == std::string::npos ? std::string() : s.substr(from, s.find_last_not_of(blank) - from + 1);
}

// Reads one line after the other into the diff.
class Parser {
public:
    LevelDiff parse(const std::string& text) {
        std::istringstream in(text);
        std::string line;
        bool header = false;
        while (std::getline(in, line)) {
            ++line_number_;
            line = trimmed(line);
            if (line.empty() || line[0] == '#') continue;
            if (header)
                read(line);
            else if (line != kHeader)
                fail("this is no level diff of version 1");
            header = true;
        }
        if (diff_.level.empty()) fail("no level named");
        return std::move(diff_);
    }

private:
    [[noreturn]] void fail(const std::string& why) const {
        throw std::runtime_error("line " + std::to_string(line_number_) + ": " + why);
    }

    int32_t number(const std::string& text, int64_t low, int64_t high) const {
        int64_t n = 0;
        if (!parse_number(text, n) || n < low || n > high) fail("bad number '" + text + "'");
        return int32_t(n);
    }

    ObjectKey key(const std::string& text) const {
        const size_t mark = text.find('#');
        ObjectKey k;
        k.id = number(text.substr(0, mark), -WwdLevel::kMaxNumber, WwdLevel::kMaxNumber);
        if (mark != std::string::npos) k.nth = number(text.substr(mark + 1), 1, WwdLevel::kMaxNumber);
        return k;
    }

    void read(const std::string& line) {
        const size_t equals = line.find('=');
        std::istringstream words(line.substr(0, equals));
        const std::string value = equals == std::string::npos ? std::string() : trimmed(line.substr(equals + 1));
        std::string what, first, second;
        words >> what >> first >> second;
        if (what == "level")
            diff_.level = normalize_rez_path(trimmed(line.substr(what.size())));
        else if (what == "original")
            read_checksum(first);
        else if (what == "tile")
            diff_.tiles[{number(second, 0, kMaxCoordinate), number(first, 0, kMaxCoordinate)}] =
                number(value, WwdPlane::kEmptyTile, WwdLevel::kMaxTileNumber);
        else if (what == "object")
            read_value(key(first), second, value);
        else if (what == "remove")
            diff_.objects[key(first)] = {ObjectDiff::Kind::Removed, {}};
        else if (what == "add")
            read_new(key(first));
        else
            fail("unknown entry '" + what + "'");
    }

    void read_checksum(const std::string& hex) {
        int64_t n = 0;
        if (hex.size() > 8 || !parse_number("0x" + hex, n)) fail("bad checksum");
        diff_.original = uint32_t(n);
    }

    void read_new(const ObjectKey& k) {
        if (k.id < kFirstNewObject || k.nth != 1) fail("new objects have ids from 1000000 on");
        if (++new_objects_ > kMaxNewObjects) fail("too many new objects");
        diff_.objects[k] = {ObjectDiff::Kind::Added, {}};
    }

    void read_value(const ObjectKey& k, const std::string& name, const std::string& value) {
        const ObjectField* field = find_object_field(name);
        if (!field) fail("unknown value '" + name + "'");
        WwdObject checked;
        if (!set_field_value(checked, *field, value)) fail("bad value for '" + name + "'");
        diff_.objects[k].fields[name] = field_value(checked, *field);
    }

    LevelDiff diff_;
    int line_number_ = 0;
    size_t new_objects_ = 0;
};

void set_fields(WwdObject& object, const ObjectDiff& change) {
    for (const auto& f : change.fields)
        if (const ObjectField* field = find_object_field(f.first)) set_field_value(object, *field, f.second);
}

int32_t next_new_id(const std::map<ObjectKey, ObjectDiff>& objects) {
    return objects.empty() ? kFirstNewObject : (std::max)(kFirstNewObject, objects.rbegin()->first.id + 1);
}

}  // namespace

std::string key_text(const ObjectKey& key) {
    return std::to_string(key.id) + (key.nth > 1 ? "#" + std::to_string(key.nth) : std::string());
}

uint32_t level_checksum(const WwdLevel& level) {
    Fnv1a sum;
    const WwdPlane& plane = level.main_plane();
    sum.add(std::to_string(plane.tiles_x));
    for (const int32_t t : plane.tiles) sum.add(std::to_string(t));
    for (const WwdObject& o : plane.objects) {
        sum.add(std::to_string(o.id));
        for (const ObjectField& f : object_fields()) sum.add(field_value(o, f));
    }
    return sum.value();
}

uint32_t diff_fingerprint(const LevelDiff& diff) {
    if (diff.empty()) return 0;
    Fnv1a sum;
    sum.add(format_diff(diff));
    return (std::max)(1u, sum.value());
}

std::string format_diff(const LevelDiff& diff) {
    char checksum[16];
    std::snprintf(checksum, sizeof(checksum), "%08x", unsigned(diff.original));
    std::ostringstream out;
    out << kHeader << "\nlevel " << diff.level << "\noriginal " << checksum << "\n";
    for (const auto& t : diff.tiles)
        out << "tile " << t.first.second << " " << t.first.first << " = " << t.second << "\n";
    for (const auto& o : diff.objects) {
        const std::string key = key_text(o.first);
        if (o.second.kind == ObjectDiff::Kind::Removed) out << "remove " << key << "\n";
        if (o.second.kind == ObjectDiff::Kind::Added) out << "add " << key << "\n";
        for (const auto& f : o.second.fields) out << "object " << key << " " << f.first << " = " << f.second << "\n";
    }
    return out.str();
}

LevelDiff parse_diff(const std::string& text) {
    return Parser().parse(text);
}

LevelDiff merge_diffs(const LevelDiff& bottom, const LevelDiff& top) {
    LevelDiff both = top;
    both.tiles.insert(bottom.tiles.begin(), bottom.tiles.end());
    for (const auto& o : bottom.objects) {
        if (o.second.kind == ObjectDiff::Kind::Added) continue;
        const auto placed = both.objects.insert(o);
        ObjectDiff& kept = placed.first->second;
        if (kept.kind == ObjectDiff::Kind::Changed && o.second.kind == ObjectDiff::Kind::Changed)
            kept.fields.insert(o.second.fields.begin(), o.second.fields.end());
    }
    for (const auto& o : bottom.objects)
        if (o.second.kind == ObjectDiff::Kind::Added && !both.objects.insert(o).second)
            both.objects[ObjectKey{next_new_id(both.objects)}] = o.second;
    return both;
}

bool diffs_collide(const LevelDiff& a, const LevelDiff& b) {
    if (a.level != b.level) return false;
    const auto other_value = [](const auto& in, const auto& entry) {
        const auto same = in.find(entry.first);
        return same != in.end() && same->second != entry.second;
    };
    for (const auto& tile : a.tiles)
        if (other_value(b.tiles, tile)) return true;
    for (const auto& [key, change] : a.objects) {
        const auto same = b.objects.find(key);
        // Two new objects with the same number stay apart, see merge_diffs.
        if (same == b.objects.end() || change.kind == ObjectDiff::Kind::Added) continue;
        if (same->second.kind != change.kind) return true;
        for (const auto& field : change.fields)
            if (other_value(same->second.fields, field)) return true;
    }
    return false;
}

PatchedLevel apply_diff(const WwdLevel& original, const LevelDiff& diff) {
    PatchedLevel out;
    out.level = original;
    WwdPlane& plane = out.level.main_plane();
    for (const auto& t : diff.tiles) {
        const int32_t y = t.first.first, x = t.first.second;
        if (x < plane.tiles_x && y < plane.tiles_y)
            plane.tiles[size_t(y) * size_t(plane.tiles_x) + size_t(x)] = t.second;
        else
            ++out.skipped;
    }
    std::vector<WwdObject> objects;
    objects.swap(plane.objects);
    std::map<int32_t, int32_t> seen;
    size_t used = 0;
    for (WwdObject& o : objects) {
        const ObjectKey key{o.id, ++seen[o.id]};
        const auto change = diff.objects.find(key);
        if (change != diff.objects.end()) {
            ++used;
            if (change->second.kind == ObjectDiff::Kind::Removed) continue;
            set_fields(o, change->second);
        }
        plane.objects.push_back(std::move(o));
        out.keys.push_back(key);
    }
    for (const auto& o : diff.objects) {
        if (o.second.kind != ObjectDiff::Kind::Added || seen.count(o.first.id)) continue;
        ++used;
        WwdObject added;
        added.id = o.first.id;
        set_fields(added, o.second);
        plane.objects.push_back(std::move(added));
        out.keys.push_back(o.first);
    }
    out.skipped += diff.objects.size() - used;
    return out;
}

}  // namespace gruntz
