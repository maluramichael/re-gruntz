#pragma once
// Minimaler Testrahmen: Jede tests/test_*.cpp registriert Fälle mit GRUNTZ_TEST(name) { ... }
// und prüft mit check(bedingung, text). Fälle bekommen das Spielverzeichnis als Argument.
// GRUNTZ_TEST_DATA(name) für Fälle, die die Spieldaten brauchen: ohne <spielverzeichnis>/GRUNTZ.REZ werden sie
// übersprungen und als "skipped" gemeldet, nicht als bestanden (re-sacredgold tests/check.h).
// GRUNTZ_TEST_ORIGINAL(name) für Vergleiche mit Aufnahmen des Originals (docs/original-vergleich.md): braucht neben
// den Spieldaten den Ordner <spielverzeichnis>/../orig-ref/level. Ohne ihn "skipped_original"; tools/progress.py
// behält dann die zuletzt aufgezeichnete Zahl.
#include <string>
#include <vector>

namespace gruntz {
// Benannte Wahrheitswerte für Aufrufe in Tests (sauber: kein bool-Literal am Aufruf).
constexpr bool kUse = true;               // walk/order: Werkzeug benutzen statt nur hinlaufen
constexpr bool kArrive = true;            // place_grunt: wie angekommen behandeln
constexpr bool kIntegerScale = true;      // fit_view: ganzzahlige Skalierung
constexpr bool kFractionalScale = false;  // fit_view: stufenlose Skalierung
constexpr bool kWithBar = true;           // LevelPlay: mit Seitenleiste
constexpr bool kRepeat = true;            // MidiSequencer: from the start again after the end
}  // namespace gruntz

namespace gruntz::test {

using TestFn = void (*)(const std::string& game_dir);

struct Registry {
    struct Entry {
        const char* name;
        TestFn fn;
        bool needs_data;
        bool needs_original;
    };
    static std::vector<Entry>& all() {
        static std::vector<Entry> entries;
        return entries;
    }
};

struct Registrar {
    Registrar(const char* name, TestFn fn, bool needs_data = false, bool needs_original = false) {
        Registry::all().push_back({name, fn, needs_data, needs_original});
    }
};

void check(bool ok, const std::string& what);

// Fortschrittszahl für tools/progress.py: done von total unter einem festen Schlüssel. Nur aufrufen, wenn der Fall
// die Zahl selbst nachgewiesen hat. Landet mit den Ergebnissen aller Fälle in test-results.json neben
// gruntz_test.exe (nur bei einem Lauf ohne Filter).
void progress(const std::string& key, long long done, long long total);

}  // namespace gruntz::test

// NOLINTBEGIN(bugprone-macro-parentheses): name ist ein Bezeichner, &(name) brächte nichts.
#define GRUNTZ_TEST(name)                                                  \
    static void name(const std::string& game_dir);                         \
    static const ::gruntz::test::Registrar name##_registrar(#name, &name); \
    static void name([[maybe_unused]] const std::string& game_dir)

#define GRUNTZ_TEST_DATA(name)                                                   \
    static void name(const std::string& game_dir);                               \
    static const ::gruntz::test::Registrar name##_registrar(#name, &name, true); \
    static void name([[maybe_unused]] const std::string& game_dir)

#define GRUNTZ_TEST_ORIGINAL(name)                                                     \
    static void name(const std::string& game_dir);                                     \
    static const ::gruntz::test::Registrar name##_registrar(#name, &name, true, true); \
    static void name([[maybe_unused]] const std::string& game_dir)
// NOLINTEND(bugprone-macro-parentheses)
