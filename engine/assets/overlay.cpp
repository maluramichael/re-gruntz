#include "assets/overlay.h"

#include <algorithm>
#include <exception>

#include "core/log.h"

namespace gruntz {
namespace {

bool ends_with(const std::string& text, const std::string& end) {
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

std::string folder_of(const std::string& path) {
    const size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? std::string() : path.substr(0, slash);
}

bool path_before(const RezEntry& e, const std::string& path) {
    return e.path < path;
}

}  // namespace

std::string overlay_path(const std::string& relative) {
    std::string path = normalize_rez_path(relative);
    if (ends_with(path, ".PNG")) path.replace(path.size() - 4, 4, ".PID");
    return path;
}

OverlayFiles::OverlayFiles(const std::map<std::string, std::string>& files) {
    for (const auto& [path, disk] : files) {
        try {
            mapped_.push_back(std::make_unique<MappedFile>(disk));
        } catch (const std::exception& ex) {
            log_line("Mod file left out: %s", ex.what());
            continue;
        }
        RezEntry e;
        e.path = path;
        e.name = path.substr(path.find_last_of('/') + 1);  // npos + 1 is 0: a file at the top
        e.size = uint32_t(mapped_.back()->view().size);
        entries_.push_back(std::move(e));
    }
}

const RezEntry* OverlayFiles::find(const std::string& path) const {
    const std::string wanted = normalize_rez_path(path);
    const auto it = std::lower_bound(entries_.begin(), entries_.end(), wanted, path_before);
    return it != entries_.end() && it->path == wanted ? &*it : nullptr;
}

bool OverlayFiles::has_directory(const std::string& path) const {
    const std::string inside = normalize_rez_path(path) + "/";
    const auto it = std::lower_bound(entries_.begin(), entries_.end(), inside, path_before);
    return it != entries_.end() && it->path.compare(0, inside.size(), inside) == 0;
}

std::vector<const RezEntry*> OverlayFiles::list(const std::string& directory) const {
    const std::string folder = normalize_rez_path(directory);
    std::vector<const RezEntry*> out;
    for (const RezEntry& e : entries_)
        if (folder_of(e.path) == folder) out.push_back(&e);
    return out;
}

bool OverlayFiles::owns(const RezEntry& e) const {
    return !entries_.empty() && &e >= &entries_.front() && &e <= &entries_.back();
}

ByteView OverlayFiles::data(const RezEntry& e) const {
    return mapped_[size_t(&e - &entries_.front())]->view();
}

}  // namespace gruntz
