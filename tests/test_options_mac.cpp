// Start auf dem Mac ohne Launcher: ohne Argumente das Menü mit den Daten neben dem Programm, -data und -level weichen
// ab.
#ifndef _WIN32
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
#endif
