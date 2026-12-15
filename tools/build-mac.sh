#!/bin/sh
# Baut re-gruntz nativ auf macOS (Apple Silicon) mit clang und SDL2 (docs/macos.md).
#   tools/build-mac.sh [-t]          baut nach .local/build-mac, Ergebnis in .local/bin-mac; -t läuft danach gruntz_test
# Spieldaten für den Test: Ordner aus der Umgebungsvariable GRUNTZ_GAME_DIR, sonst ~/Games/gruntz.
# anvil (gemeinsamer Code) kommt per FetchContent auf dem Tag aus CMakeLists.txt; ANVIL_DIR=<pfad> nimmt stattdessen einen
# lokalen Checkout (FETCHCONTENT_SOURCE_DIR_ANVIL).
# Voraussetzung: brew install cmake sdl2 (cmake 3.20 oder neuer).
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
build="$root/.local/build-mac"
bin="$root/.local/bin-mac"
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_RUNTIME_OUTPUT_DIRECTORY="$bin" \
  ${ANVIL_DIR:+"-DFETCHCONTENT_SOURCE_DIR_ANVIL=$ANVIL_DIR"}
cmake --build "$build" --parallel --target gruntz gruntz_test
# Routen des Schaufensters (-showcase) liegen neben dem Programm.
rm -rf "$bin/routes" && cp -R "$root/routes" "$bin/routes"
if [ "${1:-}" = "-t" ]; then
  "$bin/gruntz_test" "${GRUNTZ_GAME_DIR:-$HOME/Games/gruntz}"
fi
