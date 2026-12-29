#!/bin/sh
# Builds re-gruntz natively on Linux with SDL2 (docs/linux.md), the counterpart of tools/build-mac.sh.
#   tools/build-linux.sh [-t] [-i]   builds in .local/build-linux, programs in .local/bin-linux; -t then runs gruntz_test,
#                                    -i copies game, launcher, sounds of the music and routes to the game folder
# Game folder for test and installation: GRUNTZ_GAME_DIR, else ~/Games/gruntz.
# ANVIL_DIR=<path> takes a local checkout of anvil instead of the tag in CMakeLists.txt.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
build="$root/.local/build-linux"
bin="$root/.local/bin-linux"
cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_RUNTIME_OUTPUT_DIRECTORY="$bin" \
  ${ANVIL_DIR:+"-DFETCHCONTENT_SOURCE_DIR_ANVIL=$ANVIL_DIR"}
cmake --build "$build" --parallel "$(nproc)" --target gruntz re_gruntz_launcher gruntz_test
cp -R "$root/routes" "$bin/"  # -showcase reads them beside the program
game="${GRUNTZ_GAME_DIR:-$HOME/Games/gruntz}"
for opt in "$@"; do
  case "$opt" in
    -t) GRUNTZ_BACKGROUND=1 SDL_AUDIODRIVER=dummy "$bin/gruntz_test" "$game" ;;
    -i)
      mkdir -p "$game"
      # A program that runs keeps its old file.
      cp --remove-destination "$bin/gruntz" "$bin/re-gruntz-launcher" "$bin/TimGM6mb.sf2" "$game/"
      cp -R "$bin/routes" "$game/"
      echo "installed: $game/re-gruntz-launcher" ;;
    *) echo "unknown option $opt (-t, -i)" >&2; exit 2 ;;
  esac
done
