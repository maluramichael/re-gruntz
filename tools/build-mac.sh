#!/bin/sh
# Baut re-gruntz nativ auf macOS (Apple Silicon) mit clang und SDL2 (docs/macos.md).
#   tools/build-mac.sh [-t] [-i] [-a]     baut nach .local/build-mac, Ergebnis in .local/bin-mac; -t läuft danach gruntz_test,
#                                    -i kopiert gruntz und routes nach ~/Games/gruntz (neben die Spieldaten),
#                                    -a baut Gruntz.app und legt es nach /Applications (tools/make-app-mac.sh)
# Spieldaten für Test und Installation: Ordner aus der Umgebungsvariable GRUNTZ_GAME_DIR, sonst ~/Games/gruntz.
# anvil (gemeinsamer Code) kommt per FetchContent auf dem Tag aus CMakeLists.txt; ANVIL_DIR=<pfad> nimmt stattdessen einen
# lokalen Checkout (FETCHCONTENT_SOURCE_DIR_ANVIL).
# Voraussetzung: brew install cmake sdl2 (cmake 3.20 oder neuer).
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
build="$root/.local/build-mac"
bin="$root/.local/bin-mac"
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_RUNTIME_OUTPUT_DIRECTORY="$bin" \
  ${ANVIL_DIR:+"-DFETCHCONTENT_SOURCE_DIR_ANVIL=$ANVIL_DIR"}
cmake --build "$build" --parallel "$(sysctl -n hw.ncpu)" --target gruntz gruntz_test
# Routen des Schaufensters (-showcase) liegen neben dem Programm.
rm -rf "$bin/routes" && cp -R "$root/routes" "$bin/routes"
game="${GRUNTZ_GAME_DIR:-$HOME/Games/gruntz}"
for opt in "$@"; do
  case "$opt" in
    -t) GRUNTZ_BACKGROUND=1 SDL_AUDIODRIVER=dummy "$bin/gruntz_test" "$game" ;;
    -i)
      mkdir -p "$game"
      rm -f "$game/gruntz"  # overwriting a signed program in place ends in "Killed: 9"
      cp "$bin/gruntz" "$game/gruntz"
      rm -rf "$game/routes" && cp -R "$bin/routes" "$game/routes"
      echo "installiert: $game/gruntz (Start: $game/gruntz)" ;;
    -a) sh "$root/tools/make-app-mac.sh" --install ;;
  esac
done
