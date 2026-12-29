#pragma once
// A level that is being edited: the original, the differences to it (mods/level_diff.h) and the way back. The diff is
// the only thing an editor changes, so what is saved can never hold more than what was changed.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "assets/world.h"
#include "mods/level_diff.h"

namespace gruntz {

class LevelDocument {
public:
    // diff: what the mod already changes in this level.
    LevelDocument(WwdLevel original, LevelDiff diff);

    // The level with all changes. Every change builds it anew: indices and references are only good until then.
    const WwdLevel& level() const { return patched_.level; }
    const LevelDiff& diff() const { return diff_; }
    // Changes of the loaded diff that this level does not have. They are kept.
    size_t skipped() const { return patched_.skipped; }
    // The diff was made for another version of the level.
    bool other_original() const { return other_original_; }

    const std::vector<WwdObject>& objects() const { return level().main_plane().objects; }
    const ObjectKey& key(size_t index) const { return patched_.keys[index]; }
    const WwdObject* object(const ObjectKey& key) const;  // nullptr: not there (any more)
    std::optional<int32_t> tile(int x, int y) const;      // nothing outside of the level

    // Each one is a step for undo. false, and no step, when nothing changes or the value is not possible.
    bool set_tile(int x, int y, int32_t number);
    bool set_field(const ObjectKey& key, const std::string& name, const std::string& value);
    bool remove_object(const ObjectKey& key);

    // Changed value of an object, for marking it in the inspector.
    bool field_changed(const ObjectKey& key, const std::string& field) const;
    bool tile_changed(int x, int y) const { return diff_.tiles.count({y, x}) != 0; }

    bool undo();
    bool redo();
    bool can_undo() const { return done_ > 0; }
    bool can_redo() const { return done_ < steps_.size(); }
    // Changed since the last mark_saved (or since the document was opened).
    bool modified() const { return saved_ != done_; }
    void mark_saved() { saved_ = done_; }

private:
    // One entry of the diff before and after the step, nothing: like the original.
    struct TileStep {
        std::pair<int32_t, int32_t> place;
        std::optional<int32_t> before, after;
    };
    struct ObjectStep {
        ObjectKey key;
        std::optional<ObjectDiff> before, after;
    };
    struct Step {
        std::optional<TileStep> tile;
        std::optional<ObjectStep> object;
    };

    std::optional<ObjectDiff> change_of(const ObjectKey& key) const;
    const WwdObject* original_object(const ObjectKey& key) const;
    void perform(Step step);
    void apply(const Step& step, bool forward);

    WwdLevel original_;
    LevelDiff diff_;
    PatchedLevel patched_;
    bool other_original_ = false;
    std::vector<Step> steps_;
    size_t done_ = 0;                  // steps_[0 .. done_) are in the diff
    std::optional<size_t> saved_ = 0;  // done_ when it was saved, nothing: that state cannot be reached any more
};

}  // namespace gruntz
