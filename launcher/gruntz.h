// What re-gruntz-launcher adds to the launcher of anvil (re::launcher, docs/launcher.md there): the controls of this
// game, its ini files, its game folder and its box. One control per start switch of gruntz.exe (app/options.cpp) and
// per key of gruntz.ini and options.ini (tests/test_launcher.cpp holds this, docs/launcher.md here).
#pragma once
#include <optional>
#include <string>
#include <vector>

#include "re/launcher/box_view.h"

namespace gruntz::launcher {

re::launcher::Info info();
// Colours, icon and our own picture; with a game folder the box shows a title screen of the game instead.
re::launcher::ui::Theme theme();

class Launcher : public re::launcher::Launcher {
public:
    using re::launcher::Launcher::Launcher;

    // The grunts of one title screen from the player's GRUNTZ.REZ, empty without it.
    re::launcher::Picture title_picture() override;
    // Public for the tests: the command line with -cam in two arguments and the end of unattended runs.
    std::vector<std::string> arguments() override;

protected:
    void declare() override;
    std::vector<std::string> folder_candidates() override;
    re::launcher::FolderState check_folder(const std::string& folder) override;
    std::optional<std::string> read_value(const re::launcher::Control& control, const re::launcher::IniFile& ini,
                                          const re::launcher::IniRef& ref) override;
};

}  // namespace gruntz::launcher
