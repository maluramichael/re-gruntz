#include "assets/rez_archive.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

#include "core/log.h"

namespace gruntz {
namespace {

constexpr size_t kHeaderTextSize = 127;
constexpr uint32_t kRezVersion = 1;

// Endung als u32, Zeichen vom höchsten zum niedrigsten Byte ("DIP\0" im Speicher ist 0x00504944 = "PID").
std::string decode_extension(uint32_t v) {
    std::string ext;
    for (int shift = 24; shift >= 0; shift -= 8) {
        const char c = char((v >> shift) & 0xff);
        if (c) ext.push_back(c);
    }
    return ext;
}

// Entries of `over` take the place of those with the same name in `out`, the others join them.
void lay_over(std::vector<const RezEntry*>& out, const std::vector<const RezEntry*>& over) {
    if (over.empty()) return;
    for (const RezEntry* p : over) {
        auto it = std::find_if(out.begin(), out.end(), [&](const RezEntry* e) { return e->name == p->name; });
        if (it != out.end())
            *it = p;
        else
            out.push_back(p);
    }
    std::sort(out.begin(), out.end(), [](const RezEntry* a, const RezEntry* b) { return a->name < b->name; });
}

}  // namespace

std::string normalize_rez_path(const std::string& path) {
    std::string out;
    out.reserve(path.size());
    for (char c : path) {
        if (c == '\\' || c == '/') {
            if (!out.empty() && out.back() != '/') out.push_back('/');
        } else {
            out.push_back(char(std::toupper(static_cast<unsigned char>(c))));
        }
    }
    if (!out.empty() && out.back() == '/') out.pop_back();
    return out;
}

RezArchive::RezArchive(const std::string& path) : file_(path) {
    const ByteView v = file_.view();
    if (v.size < kHeaderTextSize + 12) throw std::runtime_error("REZ zu kurz: " + path);
    if (v.read<uint32_t>(kHeaderTextSize) != kRezVersion) throw std::runtime_error("REZ-Version nicht 1: " + path);
    const uint32_t root_offset = v.read<uint32_t>(kHeaderTextSize + 4);
    const uint32_t root_size = v.read<uint32_t>(kHeaderTextSize + 8);
    // Belegt an allen drei Archiven: das Wurzelverzeichnis liegt ganz am Ende der Datei.
    if (uint64_t(root_offset) + root_size != v.size)
        throw std::runtime_error("REZ-Wurzelverzeichnis nicht am Dateiende: " + path);
    dirs_in_dir_[""];
    read_directory(root_offset, root_size, "", 0);
}

void RezArchive::read_directory(uint32_t offset, uint32_t size, const std::string& prefix, int depth) {
    if (depth > 16) throw std::runtime_error("REZ: Verzeichnisse zu tief verschachtelt: " + file_.path());
    const ByteView dir = file_.view().sub(offset, size);
    // Folders that contain each other would multiply with every level.
    directory_bytes_ += size;
    if (directory_bytes_ > file_.view().size)
        throw std::runtime_error("REZ: Verzeichnisse überlappen sich: " + file_.path());
    ByteReader r(dir);
    while (r.remaining() > 0) {
        const uint32_t is_dir = r.u32();
        const uint32_t child_offset = r.u32();
        const uint32_t child_size = r.u32();
        r.u32();  // Zeitstempel
        if (is_dir == 1) {
            const std::string name = normalize_rez_path(r.cstring());
            const std::string path = prefix.empty() ? name : prefix + "/" + name;
            dirs_in_dir_[prefix].push_back(name);
            dirs_in_dir_[path];
            read_directory(child_offset, child_size, path, depth + 1);
        } else {
            RezEntry e;
            e.id = r.u32();
            const std::string ext = decode_extension(r.u32());
            r.u32();  // immer 0
            const std::string base = normalize_rez_path(r.cstring());
            r.u8();  // immer 0
            e.name = ext.empty() ? base : base + "." + ext;
            e.path = prefix.empty() ? e.name : prefix + "/" + e.name;
            e.offset = child_offset;
            e.size = child_size;
            file_.view().sub(e.offset, e.size);  // prüft, dass die Datei im Archiv liegt
            by_path_[e.path] = entries_.size();
            files_in_dir_[prefix].push_back(entries_.size());
            entries_.push_back(std::move(e));
        }
    }
}

const RezEntry* RezArchive::find(const std::string& path) const {
    auto it = by_path_.find(normalize_rez_path(path));
    return it == by_path_.end() ? nullptr : &entries_[it->second];
}

bool RezArchive::has_directory(const std::string& path) const {
    return dirs_in_dir_.count(normalize_rez_path(path)) != 0;
}

std::vector<const RezEntry*> RezArchive::list(const std::string& directory) const {
    std::vector<const RezEntry*> out;
    auto it = files_in_dir_.find(normalize_rez_path(directory));
    if (it == files_in_dir_.end()) return out;
    for (size_t i : it->second) out.push_back(&entries_[i]);
    std::sort(out.begin(), out.end(), [](const RezEntry* a, const RezEntry* b) { return a->name < b->name; });
    return out;
}

std::vector<std::string> RezArchive::subdirectories(const std::string& directory) const {
    auto it = dirs_in_dir_.find(normalize_rez_path(directory));
    if (it == dirs_in_dir_.end()) return {};
    std::vector<std::string> out = it->second;
    std::sort(out.begin(), out.end());
    return out;
}

ByteView RezArchive::data(const RezEntry& e) const {
    return file_.view().sub(e.offset, e.size);
}

GameData::GameData(const std::string& game_dir, const GameOverlay& overlay) : mod_texts_(overlay.texts) {
    const std::string rez = path_join(game_dir, "GRUNTZ.REZ");
    // The player reads this in the error box, so it says what to do.
    if (!file_exists(rez))
        throw std::runtime_error("Game file not found: " + rez +
                                 "\nChoose the folder of your Gruntz installation in the launcher, "
                                 "or pass it with -data <folder>.");
    rez_ = std::make_shared<const RezArchive>(rez);
    // Not every edition has the patch and the voices, the game runs without them.
    const std::string zzz = path_join(game_dir, "GRUNTZ.ZZZ");
    if (file_exists(zzz))
        patch_ = std::make_shared<const RezArchive>(zzz);
    else
        log_line("No %s: the levels of patch 1.01 are not used", zzz.c_str());
    const std::string vrz = path_join(game_dir, "GRUNTZ.VRZ");
    if (file_exists(vrz))
        voices_ = std::make_shared<const RezArchive>(vrz);
    else
        log_line("No %s: no voices", vrz.c_str());
    if (!overlay.files.empty()) mods_ = std::make_shared<const OverlayFiles>(overlay.files);
}

GameData GameData::without_mods() const {
    GameData out;
    out.rez_ = rez_;
    out.patch_ = patch_;
    out.voices_ = voices_;
    return out;
}

const RezEntry* GameData::find(const std::string& path) const {
    if (mods_)
        if (const RezEntry* e = mods_->find(path)) return e;
    return find_original(path);
}

const RezEntry* GameData::find_original(const std::string& path) const {
    if (patch_)
        if (const RezEntry* e = patch_->find(path)) return e;
    if (const RezEntry* e = rez_->find(path)) return e;
    if (voices_) return voices_->find(path);
    return nullptr;
}

const RezArchive* GameData::owner(const RezEntry& e) const {
    for (const RezArchive* a : {patch_.get(), rez_.get(), voices_.get()}) {
        if (!a || a->entries().empty()) continue;
        const RezEntry* first = &a->entries().front();
        if (&e >= first && &e < first + a->entries().size()) return a;
    }
    throw std::logic_error("RezEntry gehört zu keinem Archiv");
}

std::vector<const std::vector<RezEntry>*> GameData::file_lists() const {
    std::vector<const std::vector<RezEntry>*> out;
    for (const RezArchive* a : {rez_.get(), patch_.get(), voices_.get()})
        if (a) out.push_back(&a->entries());
    if (mods_) out.push_back(&mods_->entries());
    return out;
}

std::string GameData::folder() const {
    const std::string& path = rez_->file_path();
    const size_t cut = path.find_last_of("/\\");
    return cut == std::string::npos ? std::string(".") : path.substr(0, cut);
}

const std::string* GameData::mod_text(uint32_t id) const {
    const auto it = mod_texts_.find(id);
    return it == mod_texts_.end() ? nullptr : &it->second;
}

ByteView GameData::data(const RezEntry& e) const {
    if (mods_ && mods_->owns(e)) return mods_->data(e);
    return owner(e)->data(e);
}

ByteView GameData::load(const std::string& path) const {
    const RezEntry* e = find(path);
    if (!e) throw std::runtime_error("Datei fehlt in den Spieldaten: " + path);
    return data(*e);
}

std::vector<const RezEntry*> GameData::list(const std::string& directory) const {
    std::vector<const RezEntry*> out = rez_->list(directory);
    if (patch_) lay_over(out, patch_->list(directory));
    if (out.empty() && voices_) out = voices_->list(directory);
    if (mods_) lay_over(out, mods_->list(directory));
    return out;
}

bool GameData::has_directory(const std::string& path) const {
    return rez_->has_directory(path) || (patch_ && patch_->has_directory(path)) ||
           (voices_ && voices_->has_directory(path)) || (mods_ && mods_->has_directory(path));
}

}  // namespace gruntz
