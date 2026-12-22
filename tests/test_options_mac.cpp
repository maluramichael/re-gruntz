// Start auf dem Mac ohne Launcher: ohne Argumente das Menü mit den Daten neben dem Programm, -data und -level weichen
// ab.
#ifndef _WIN32
#include <filesystem>
#include <string>
#include <vector>

#include "app.h"
#include "check.h"
#include "core/file.h"

using namespace gruntz;
using gruntz::test::check;

namespace {

Options parse(std::vector<std::string> args) {
    args.insert(args.begin(), "gruntz");
    std::vector<char*> argv;
    for (std::string& a : args) argv.push_back(a.data());
    return parse_options(int(argv.size()), argv.data());
}

}  // namespace

GRUNTZ_TEST(options_mac_default_start) {
    const Options plain = parse({});
    check(plain.level.empty(), "ohne Argumente: kein Level, es startet das Menü");
    check(plain.data_dir == exe_directory(), "ohne -data: Ordner des Programms");
    check(parse({"-level", "7"}).level == "7", "-level weicht ab");
    check(parse({"-data", "/tmp/x"}).data_dir == "/tmp/x", "-data weicht ab");
    check(parse({"-data", "/tmp/x"}).level.empty(), "-data allein startet das Menü");
}

GRUNTZ_TEST(app_bundle_directories) {
    // Outside of a bundle (~/Games/gruntz/gruntz, .local/bin-mac) everything stays next to the program.
    check(program_directory_for("/x/gruntz", "/home") == "/x/gruntz", "no bundle: folder of the program");
    check(resource_directory_for("/x/gruntz") == "/x/gruntz", "no bundle: routes next to the program");

    const std::filesystem::path root = std::filesystem::temp_directory_path() / "gruntz-bundle-test";
    std::filesystem::create_directories(root);
    const std::string exe = (root / "Gruntz.app/Contents/MacOS").string();
    check(resource_directory_for(exe) == (root / "Gruntz.app/Contents/Resources").string(), "bundle: Resources");
    check(program_directory_for(exe, "/home") == "/home/Games/gruntz", "bundle without data beside it: ~/Games/gruntz");
    write_file((root / "GRUNTZ.REZ").string(), {0});
    check(program_directory_for(exe, "/home") == root.string(), "bundle with data beside it: that folder");
    std::filesystem::remove(root / "GRUNTZ.REZ");
    std::filesystem::remove(root);
}
#endif
