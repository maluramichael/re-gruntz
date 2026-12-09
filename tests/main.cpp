// gruntz_test.exe <spielverzeichnis> [filter]: führt alle registrierten Fälle aus (optional nur Namen mit filter).
// Ohne Filter schreibt der Lauf test-results.json neben die Exe: Ergebnis je Fall, übersprungene Fälle und die
// Fortschrittszahlen, Grundlage für tools/progress.py (re-playbook HANDBUCH.md Abschnitt 16, nach re-sacredgold).
// Im Debug-Build (tools/check.ps1, RE_CHECK=leak) läuft jeder Fall zweimal; was beim zweiten Lauf liegen bleibt, ist
// ein Fehler (common/include/re/leak_check.h). Fälle müssen deshalb wiederholbar sein.
// Ein Lauf ohne einen einzigen Fall ist ein Fehler (HANDBUCH.md Abschnitt 26).
// Läuft ein Fall länger als GRUNTZ_TEST_TIMEOUT_S Sekunden (Vorgabe 1800, 0 aus), nennt der Lauf ihn und endet mit 124.
#include <windows.h>

#include <crtdbg.h>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "check.h"
#include "mem_limit.h"
#include "re/leak_check.h"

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
    char buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    const std::string p(buf, n);
    const size_t cut = p.find_last_of("\\/");
    return cut == std::string::npos ? std::string(".") : p.substr(0, cut);
}

std::string results_path() {
    return exe_dir() + "\\test-results.json";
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

// CRT-Meldungen (assert, Iteratorprüfung, /RTC1, abort, Absturz) nach stderr statt in ein Fenster: ein Dialog hielte
// den unbeaufsichtigten Lauf an (HANDBUCH.md Abschnitt 18; aus re-playbook common/src/test_main.cpp).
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

// Zeitgrenze je Fall wie im gemeinsamen Testrahmen (common/src/test_main.cpp). Das eigene main bleibt, weil dort die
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

// Eigener Temp-Ordner neben der Exe: Fälle legen unter %TEMP% Ordner mit festen Namen an und leeren sie vorher, zwei
// Testprogramme (Worktrees, normal und ASan) löschten sich so gegenseitig die Dateien (aus re-playbook
// common/src/test_main.cpp). ponytail: zwei Läufe derselben Exe teilen sich den Ordner weiter.
void own_temp_dir() {
    const std::string temp = exe_dir() + "\\test-temp";
    if (!CreateDirectoryA(temp.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return;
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
    quiet_crt();
    limit_test_memory();
    own_temp_dir();
    const std::string game = argc > 1 ? argv[1] : ".local/game";
    const std::string filter = argc > 2 ? argv[2] : "";
    // Spieldaten vorhanden? Ohne sie laufen nur die Fälle, die keine brauchen (GRUNTZ_TEST_DATA, check.h).
    const DWORD attr = GetFileAttributesA((game + "/GRUNTZ.REZ").c_str());
    const bool have_data = attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
    if (!have_data) std::printf("Keine Spieldaten in %s: Fälle mit Spieldaten werden übersprungen\n", game.c_str());
    // Aufnahmen des Originals (GRUNTZ_TEST_ORIGINAL), nur lokal neben den Spieldaten.
    const DWORD ref = GetFileAttributesA((game + "/../orig-ref/level").c_str());
    const bool have_original = have_data && ref != INVALID_FILE_ATTRIBUTES && (ref & FILE_ATTRIBUTE_DIRECTORY);
    // Vor einem vollen Lauf das alte Ergebnis löschen: nach einem Absturz darf kein alter Stand aufgezeichnet werden.
    if (filter.empty()) std::remove(results_path().c_str());
    std::vector<std::pair<std::string, bool>> cases;
    std::vector<std::string> skipped, skipped_original;
    const unsigned long limit = timeout_ms();
    for (const Registry::Entry& e : Registry::all()) {
        if (!filter.empty() && std::string(e.name).find(filter) == std::string::npos) continue;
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
        std::fflush(stdout);  // bricht die Zeitgrenze oder build.ps1 den Lauf ab, steht der Name schon in der Ausgabe
        HANDLE timer = nullptr;
        if (limit)
            CreateTimerQueueTimer(&timer, nullptr, time_up, const_cast<char*>(e.name), limit, 0, WT_EXECUTEONLYONCE);
        const int before = g_failures;
        const long long leaked = re::leaked_bytes([&] { run_case(e, game); });
        if (leaked > 0) check(false, std::string(e.name) + ": Speicherleck, " + std::to_string(leaked) + " Byte");
        if (timer) DeleteTimerQueueTimer(nullptr, timer, nullptr);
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
