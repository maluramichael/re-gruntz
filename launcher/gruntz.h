// What re-gruntz-launcher adds to the launcher of anvil (re::launcher, docs/launcher.md there): the controls of this
// game, its ini files, its game folder and its art. One control per start switch of gruntz.exe (app/options.cpp) and
// per key of gruntz.ini and options.ini (tests/test_launcher.cpp holds this, docs/launcher.md here).
#pragma once
#include <optional>
#include <string>
#include <vector>

#include "re/launcher/box_view.h"

namespace gruntz::launcher {

re::launcher::Info info();
// Colours, icon and the art of the launcher (launcher/art: title picture, lettering, spine).
re::launcher::ui::Theme theme();

class Launcher : public re::launcher::Launcher {
public:
    using re::launcher::Launcher::Launcher;

    // Public for the tests: the command line with -cam in two arguments and the end of unattended runs.
    std::vector<std::string> arguments() override;
    bool save() override;

protected:
    void declare() override;
    std::vector<std::string> folder_candidates() override;
    re::launcher::FolderState check_folder(const std::string& folder) override;
    std::optional<std::string> read_value(const re::launcher::Control& control, const re::launcher::IniFile& ini,
                                          const re::launcher::IniRef& ref) override;
    // As the engine sees them (mods/mod_set.h): only files and texts that both mods really replace.
    std::vector<re::launcher::ModConflict> mod_conflicts() override;
    void loaded() override;

private:
    void declare_mods();
};

}  // namespace gruntz::launcher
