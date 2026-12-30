// The HOST page: name and the maps for a network game, first those of the archive, then those of the Custom folder.
#include <algorithm>
#include <cstdlib>

#include "assets/custom_levels.h"
#include "frontend/button.h"
#include "frontend/font.h"
#include "frontend/frontend.h"

namespace gruntz {

namespace {

constexpr size_t kMapRows = 8;  // with more maps the last row is MORE

}  // namespace

const std::vector<std::string>& Frontend::net_maps() {
    if (!net_maps_.empty()) return net_maps_;
    // The maps of the archives alone: the other machine does not have the mods.
    scan_maps(data_.without_mods(), "GAME/MULTI", net_maps_, net_map_areas_);
    if (custom_dir_.empty()) return net_maps_;
    const std::vector<std::string> custom = custom_net_maps(custom_dir_);
    net_maps_.insert(net_maps_.end(), custom.begin(), custom.end());
    return net_maps_;
}

void Frontend::layout_host() {
    add_text_button("NAME", "NAME: " + net_name_, kEnabled);
    const std::vector<std::string>& maps = net_maps();
    const size_t end = map_pages_.show(maps.size(), kMapRows);
    for (size_t i = map_pages_.first; i < end; ++i) {
        std::string name = file_name_of(maps[i]);
        if (name.size() > 4) name.resize(name.size() - 4);
        add_text_button("HOSTMAP" + std::to_string(i + 1), name, kEnabled);
    }
    if (maps.size() > kMapRows) add_text_button("MORE", "MORE MAPZ", kEnabled);
    add_button("BACK", kEnabled);
}

void Frontend::click_host(const std::string& id, FrontendResult& r) {
    if (id == "MORE") {
        map_pages_.next();
        layout_page();
    } else if (id.compare(0, 7, "HOSTMAP") == 0) {
        const size_t n = size_t(std::atoi(id.c_str() + 7)) - 1;
        if (n >= net_maps_.size()) return;
        r.action = FrontendResult::Action::HostGame;
        r.level_path = net_maps_[n];
    }
}

}  // namespace gruntz
