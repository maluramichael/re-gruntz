#!/bin/sh
# Draws app/macos/gruntz.icns from app/macos/icon.svg (own drawing, no assets from the game).
# Needs rsvg-convert (brew install librsvg) and iconutil (macOS). The .icns is committed, so the app build depends
# neither on this tool nor on the fonts of the machine.
#   tools/make-icon-mac.sh
set -eu
cd "$(dirname "$0")/.."
work=.local/gruntz.iconset
mkdir -p "$work"
for s in 16 32 128 256 512; do
  rsvg-convert -w "$s" -h "$s" app/macos/icon.svg -o "$work/icon_${s}x${s}.png"
  rsvg-convert -w $((s * 2)) -h $((s * 2)) app/macos/icon.svg -o "$work/icon_${s}x${s}@2x.png"
done
iconutil -c icns "$work" -o app/macos/gruntz.icns
echo "wrote app/macos/gruntz.icns"
