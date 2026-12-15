// Standardstart auf dem Mac (kein Launcher): ohne Argumente Level 1, Daten neben dem Programm, andere Modi unberührt.
#ifndef _WIN32
#include <cstdlib>
#include <string>
#include <vector>

#include "app.h"
#include "check.h"
#include "core/background.h"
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

// Hintergrundmodus für die Lebenszeit aus, danach der alte Stand (parse_options setzt ihn nur bei -shot, -quit usw.).
class ForegroundScope {
public:
    ForegroundScope() {
        const char* old = std::getenv("GRUNTZ_BACKGROUND");
        had_ = old != nullptr;
        if (had_) saved_ = old;
        unsetenv("GRUNTZ_BACKGROUND");
    }
    ~ForegroundScope() {
        if (had_)
            setenv("GRUNTZ_BACKGROUND", saved_.c_str(), 1);
        else
            unsetenv("GRUNTZ_BACKGROUND");
    }
    ForegroundScope(const ForegroundScope&) = delete;
    ForegroundScope& operator=(const ForegroundScope&) = delete;

private:
    bool had_ = false;
    std::string saved_;
};

}  // namespace

GRUNTZ_TEST(options_mac_default_start) {
    const ForegroundScope foreground;
    const Options plain = parse({});
    check(plain.level == "1", "ohne Argumente: Level 1");
    check(plain.data_dir == exe_directory(), "ohne -data: Ordner des Programms");
    check(parse({"-level", "7"}).level == "7", "-level gewinnt");
    check(parse({"-data", "/tmp/x"}).data_dir == "/tmp/x", "-data gewinnt");
    check(parse({"-data", "/tmp/x"}).level == "1", "-data allein startet Level 1");
    check(parse({"-menu"}).level.empty(), "-menu bleibt Menü");
    check(parse({"-menu", "main"}).level.empty(), "-menu mit Ziel bleibt Menü");
    check(parse({"-host"}).level.empty(), "-host bleibt Lobby");
    check(parse({"-join", "127.0.0.1"}).level.empty(), "-join bleibt Beitritt");
    check(parse({"-replay", "a.rec"}).level.empty(), "-replay bleibt Wiedergabe");
    check(parse({"-showcase"}).level.empty(), "-showcase bleibt Schaufenster");
    check(parse({"-music", "X"}).level.empty(), "-music bleibt Vorschau");
}

GRUNTZ_TEST(options_mac_background_keeps_menu) {
    const ForegroundScope foreground;
    setenv("GRUNTZ_BACKGROUND", "1", 1);
    check(parse({}).level.empty(), "Hintergrundmodus: keine Vorgabe");
}
#endif
