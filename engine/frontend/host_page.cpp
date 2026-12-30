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
    if (net_maps_first_ >= maps.size()) net_maps_first_ = 0;
    const bool paged = maps.size() > kMapRows;
    const size_t end = (std::min)(maps.size(), net_maps_first_ + (paged ? kMapRows - 1 : kMapRows));
    for (size_t i = net_maps_first_; i < end; ++i) {
        std::string name = file_name_of(maps[i]);
        if (name.size() > 4) name.resize(name.size() - 4);
        add_text_button("HOSTMAP" + std::to_string(i + 1), name, kEnabled);
    }
    if (paged) add_text_button("MORE", "MORE MAPZ", kEnabled);
    net_maps_shown_ = end - net_maps_first_;
    add_button("BACK", kEnabled);
}

void Frontend::click_host(const std::string& id, FrontendResult& r) {
    if (id == "MORE") {
        net_maps_first_ += net_maps_shown_;
        layout_page();
    } else if (id.compare(0, 7, "HOSTMAP") == 0) {
        const size_t n = size_t(std::atoi(id.c_str() + 7)) - 1;
        if (n >= net_maps_.size()) return;
        r.action = FrontendResult::Action::HostGame;
        r.level_path = net_maps_[n];
    }
}

}  // namespace gruntz
