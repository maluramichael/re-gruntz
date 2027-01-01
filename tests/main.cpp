// gruntz_test.exe <spielverzeichnis> [filter]: führt alle registrierten Fälle aus (optional nur Namen mit filter).
// "=name" as the filter runs only the case of exactly that name, "gruntz_test.exe --list" prints the names of all cases
// (tools/affected.py starts the cases one by one, as anvil src/test_main.cpp does).
// Ohne Filter schreibt der Lauf test-results.json neben die Exe: Ergebnis je Fall, übersprungene Fälle und die
// Fortschrittszahlen, Grundlage für tools/progress.py (re-playbook HANDBUCH.md Abschnitt 16, nach re-sacredgold).
// Im Debug-Build (tools/check.py, RE_CHECK=leak) läuft jeder Fall zweimal; was beim zweiten Lauf liegen bleibt, ist
// ein Fehler (anvil include/re/leak_check.h). Fälle müssen deshalb wiederholbar sein.
// Ein Lauf ohne einen einzigen Fall ist ein Fehler (HANDBUCH.md Abschnitt 26).
// Läuft ein Fall länger als GRUNTZ_TEST_TIMEOUT_S Sekunden (Vorgabe 1800, 0 aus), nennt der Lauf ihn und endet mit 124.
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "check.h"
#include "core/file.h"
#include "platform/win_types.h"
#include "re/leak_check.h"
#include "re/mem_limit.h"

#ifdef _WIN32
#include <crtdbg.h>
#else
#include <sys/stat.h>
#include <unistd.h>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#endif

namespace gruntz::test {
namespace {
int g_failures = 0;
std::map<std::string, std::pair<long long, long long>> g_progress;

std::string json_escape(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '"' || c == '\\') o += '\\';
        if (static_cast<unsigned char>(c) < 0x20) continue;
        o += c;
    }
    return o;
}

std::string exe_dir() {
    return exe_directory();
}

std::string results_path() {
    return path_join(exe_dir(), "test-results.json");
}

void write_results(const std::vector<std::pair<std::string, bool>>& cases, const std::vector<std::string>& skipped,
                   const std::vector<std::string>& skipped_original) {
    const std::string path = results_path();
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "{\n  \"failures\": %d,\n  \"cases\": {", g_failures);
    for (size_t i = 0; i < cases.size(); ++i)
        std::fprintf(f, "%s\n    \"%s\": %s", i ? "," : "", json_escape(cases[i].first).c_str(),
                     cases[i].second ? "true" : "false");
    std::fprintf(f, "\n  },\n  \"skipped\": [");
    for (size_t i = 0; i < skipped.size(); ++i)
        std::fprintf(f, "%s\n    \"%s\"", i ? "," : "", json_escape(skipped[i]).c_str());
    std::fprintf(f, "\n  ],\n  \"skipped_original\": [");
    for (size_t i = 0; i < skipped_original.size(); ++i)
        std::fprintf(f, "%s\n    \"%s\"", i ? "," : "", json_escape(skipped_original[i]).c_str());
    std::fprintf(f, "\n  ],\n  \"progress\": {");
    size_t i = 0;
    for (const auto& kv : g_progress)
        std::fprintf(f, "%s\n    \"%s\": [%lld, %lld]", i++ ? "," : "", json_escape(kv.first).c_str(), kv.second.first,
                     kv.second.second);
    std::fprintf(f, "\n  }\n}\n");
    std::fclose(f);
    std::printf("Ergebnisse: %s\n", path.c_str());
}

// A run of one case ("=name") gets a temp folder of its own: tools/affected.py runs four cases at once, and cases of
// one topic use the same folder names (re-gruntz-custom-host, gruntz.ini). Its number in the list is the folder name:
// short, some cases create deep folders and Windows ends a path at 260 characters. "" for every other run.
// ponytail: two runs of the same case still share the folder.
std::string case_folder(const std::string& filter) {
    const std::vector<Registry::Entry>& all = Registry::all();
    for (size_t i = 0; i < all.size(); ++i)
        if (filter == std::string("=") + all[i].name) return std::to_string(i);
    return "";
}

#ifdef _WIN32
// CRT-Meldungen (assert, Iteratorprüfung, /RTC1, abort, Absturz) nach stderr statt in ein Fenster: ein Dialog hielte
// den unbeaufsichtigten Lauf an (HANDBUCH.md Abschnitt 18; aus re-playbook anvil src/test_main.cpp).
void quiet_crt() {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#ifdef _DEBUG
    for (const int kind : {_CRT_ERROR, _CRT_ASSERT}) {
        _CrtSetReportMode(kind, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(kind, _CRTDBG_FILE_STDERR);
    }
#endif
}

// Zeitgrenze je Fall wie im gemeinsamen Testrahmen (anvil src/test_main.cpp). Das eigene main bleibt, weil dort die
// Kategorie "braucht das Original" (skipped_original) fehlt. WriteFile statt printf: hängt der Fall mit der Sperre
// von stdout, bliebe die Meldung sonst auch hängen.
void CALLBACK time_up(void* name, BOOLEAN) {
    char line[256];
    const int length =
        std::snprintf(line, sizeof(line), "\nFAIL %s: Zeitgrenze überschritten\n", static_cast<const char*>(name));
    DWORD written = 0;
    if (length > 0 && length < static_cast<int>(sizeof(line)))
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, static_cast<DWORD>(length), &written, nullptr);
    TerminateProcess(GetCurrentProcess(), 124);
}

bool make_dir(const std::string& path) {
    return CreateDirectoryA(path.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
}

// Eigener Temp-Ordner neben der Exe: Fälle legen unter %TEMP% Ordner mit festen Namen an und leeren sie vorher, zwei
// Testprogramme (Worktrees, normal und ASan) löschten sich so gegenseitig die Dateien (aus re-playbook
// anvil src/test_main.cpp). Darunter der eigene Ordner eines einzelnen Falls (case_folder).
void own_temp_dir(const std::string& filter) {
    std::string temp = exe_dir() + "\\test-temp";
    if (!make_dir(temp)) return;
    const std::string own = case_folder(filter);
    if (!own.empty() && make_dir(temp + "\\" + own)) temp += "\\" + own;
    for (const char* var : {"TMP", "TEMP"}) {
        SetEnvironmentVariableA(var, temp.c_str());
        _putenv_s(var, temp.c_str());
    }
}

unsigned long timeout_ms() {
    char value[32];
    const DWORD n = GetEnvironmentVariableA("GRUNTZ_TEST_TIMEOUT_S", value, sizeof(value));
    const unsigned long seconds = n > 0 && n < sizeof(value) ? std::strtoul(value, nullptr, 10) : 1800;
    return seconds > 4000000 ? 4000000000UL : seconds * 1000;
}
#else
// Zeitgrenze je Fall (wie unter Windows): läuft ein Fall länger, nennt der Wächterfaden ihn und beendet den Lauf mit
// 124. write statt printf: hängt der Fall mit der Sperre von stdout, bliebe die Meldung sonst auch hängen.
class CaseTimer {
public:
    CaseTimer(const char* name, unsigned long limit_ms) {
        if (limit_ms == 0) return;
        thread_ = std::thread([this, name, limit_ms] {
            std::unique_lock<std::mutex> lock(lock_);
            if (cv_.wait_for(lock, std::chrono::milliseconds(limit_ms), [this] { return done_; })) return;
            char line[256];
            const int length = std::snprintf(line, sizeof(line), "\nFAIL %s: Zeitgrenze überschritten\n", name);
            if (length > 0 && length < int(sizeof(line))) {
                const ssize_t ignored = write(STDOUT_FILENO, line, size_t(length));
                (void)ignored;
            }
            _exit(124);
        });
    }
    ~CaseTimer() {
        if (!thread_.joinable()) return;
        {
            std::lock_guard<std::mutex> guard(lock_);
            done_ = true;
        }
        cv_.notify_all();
        thread_.join();
    }
    CaseTimer(const CaseTimer&) = delete;
    CaseTimer& operator=(const CaseTimer&) = delete;

private:
    std::mutex lock_;
    std::condition_variable cv_;
    bool done_ = false;
    std::thread thread_;
};

bool make_dir(const std::string& path) {
    struct stat st;
    return mkdir(path.c_str(), 0755) == 0 || (stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode));
}

// Eigener Temp-Ordner neben dem Programm (wie unter Windows): zwei Testprogramme löschen sich sonst Dateien.
void own_temp_dir(const std::string& filter) {
    std::string temp = gruntz::path_join(exe_dir(), "test-temp");
    if (!make_dir(temp)) return;
    const std::string own = case_folder(filter);
    if (!own.empty() && make_dir(gruntz::path_join(temp, own))) temp = gruntz::path_join(temp, own);
    for (const char* var : {"TMPDIR", "TMP", "TEMP"}) setenv(var, temp.c_str(), 1);
}

unsigned long timeout_ms() {
    const char* value = std::getenv("GRUNTZ_TEST_TIMEOUT_S");
    const unsigned long seconds = value && *value ? std::strtoul(value, nullptr, 10) : 1800;
    return seconds > 4000000 ? 4000000000UL : seconds * 1000;
}
#endif

bool dir_exists(const std::string& path) {
#ifdef _WIN32
    const DWORD attr = GetFileAttributesA(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st;
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
#endif
}

// "text" takes every case whose name contains it, "=text" only the case of exactly that name.
bool selected(const std::string& name, const std::string& filter) {
    if (!filter.empty() && filter[0] == '=') return filter.compare(1, std::string::npos, name) == 0;
    return name.find(filter) != std::string::npos;
}

void run_case(const Registry::Entry& e, const std::string& game) {
    try {
        e.fn(game);
    } catch (const std::exception& ex) {
        check(false, std::string(e.name) + ": Ausnahme: " + ex.what());
    }
}

}  // namespace

void check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++g_failures;
}

void progress(const std::string& key, long long done, long long total) {
    g_progress[key] = {done, total};
    std::printf("     Fortschritt %s: %lld von %lld\n", key.c_str(), done, total);
}

}  // namespace gruntz::test

int main(int argc, char** argv) {
    using namespace gruntz::test;
#ifdef _WIN32
    quiet_crt();
#endif
    if (argc > 1 && std::string(argv[1]) == "--list") {
        for (const Registry::Entry& e : Registry::all()) std::printf("%s\n", e.name);
        return 0;
    }
    re::limit_memory("GRUNTZ_TEST_MEM_MB");
    const std::string game = argc > 1 ? argv[1] : ".local/game";
    const std::string filter = argc > 2 ? argv[2] : "";
    own_temp_dir(filter);
    // Spieldaten vorhanden? Ohne sie laufen nur die Fälle, die keine brauchen (GRUNTZ_TEST_DATA, check.h).
    const bool have_data = gruntz::file_exists(gruntz::path_join(game, "GRUNTZ.REZ"));
    if (!have_data) std::printf("Keine Spieldaten in %s: Fälle mit Spieldaten werden übersprungen\n", game.c_str());
    // Aufnahmen des Originals (GRUNTZ_TEST_ORIGINAL), nur lokal neben den Spieldaten.
    const bool have_original = have_data && dir_exists(game + "/../orig-ref/level");
    // Delete the old result before every run, filtered or not: after a crash or a filtered run of a newer build, the
    // pre-push hook (tools/progress.py --record) would otherwise record an old full run under the current commit.
    std::remove(results_path().c_str());
    std::vector<std::pair<std::string, bool>> cases;
    std::vector<std::string> skipped, skipped_original;
    const unsigned long limit = timeout_ms();
    for (const Registry::Entry& e : Registry::all()) {
        if (!selected(e.name, filter)) continue;
        if (e.needs_data && !have_data) {
            std::printf("== %s (übersprungen, braucht Spieldaten)\n", e.name);
            skipped.push_back(e.name);
            continue;
        }
        if (e.needs_original && !have_original) {
            std::printf("== %s (übersprungen, braucht Aufnahmen des Originals)\n", e.name);
            skipped_original.push_back(e.name);
            continue;
        }
        std::printf("== %s\n", e.name);
        std::fflush(stdout);  // bricht die Zeitgrenze oder build.py den Lauf ab, steht der Name schon in der Ausgabe
#ifdef _WIN32
        HANDLE timer = nullptr;
        if (limit)
            CreateTimerQueueTimer(&timer, nullptr, time_up, const_cast<char*>(e.name), limit, 0, WT_EXECUTEONLYONCE);
#else
        const CaseTimer timer(e.name, limit);
#endif
        const int before = g_failures;
        const long long leaked = re::leaked_bytes([&] { run_case(e, game); });
        if (leaked > 0) check(false, std::string(e.name) + ": Speicherleck, " + std::to_string(leaked) + " Byte");
#ifdef _WIN32
        if (timer) DeleteTimerQueueTimer(nullptr, timer, nullptr);
#endif
        cases.emplace_back(e.name, g_failures == before);
    }
    // Ein Lauf, in dem nichts lief, ist kein grüner Lauf (Tippfehler im Filter, Fälle nicht gelinkt).
    const size_t not_run = skipped.size() + skipped_original.size();
    if (cases.empty() && not_run == 0) check(false, "kein Testfall lief");
    if (filter.empty()) write_results(cases, skipped, skipped_original);
    std::printf("%s (%d Fehler, %zu Fälle gelaufen, %zu übersprungen)\n", g_failures ? "FEHLGESCHLAGEN" : "BESTANDEN",
                g_failures, cases.size(), not_run);
    return g_failures ? 1 : 0;
}
