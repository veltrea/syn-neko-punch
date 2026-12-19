#!/bin/sh
# Makes docs/images/neko-punch.gif and docs/images/neko-punch.png from the native build.
# Needs build/native/neko-punch.dylib (python3 ../sdk/tools/build.py .) and Pillow.
set -e
cd "$(dirname "$0")/../.."
FPS=25
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
c++ -std=c++17 -O2 -I../sdk/framework -Isrc -o "$tmp/trace" tools/demo/trace.cpp
"$tmp/trace" build/native/neko-punch.dylib "$FPS" 0 > "$tmp/trace.txt"
mkdir -p docs/images
python3 tools/demo/render.py "$tmp/trace.txt" "$FPS" docs/images/neko-punch.gif \
    docs/images/neko-punch.png "${SHOT_FRAME:-52}"
