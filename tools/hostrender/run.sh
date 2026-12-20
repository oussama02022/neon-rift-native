#!/bin/bash
# Renders sample frames of the native game on the host (Mesa llvmpipe): tools/hostrender/run.sh [outdir]
# Boss clip: BOSSVIDEO=out.mp4 BOSSNAME="5 STORM BREAKER" EGL_PLATFORM=surfaceless hostrender boss5 x.ppm 2400 1080 2.75 atlas.rgba  (15 s, 30 fps, needs ffmpeg)
set -e
cd "$(dirname "$0")/../.."
OUT=${1:-/tmp/hostrender}; mkdir -p "$OUT"
CPP=app/src/main/cpp
g++ -std=c++17 -O1 -Itools/hostrender -I$CPP/game tools/hostrender/harness.cpp $CPP/game/*.cpp $CPP/game/render/*.cpp $CPP/game/art/*.cpp \
    -L/usr/lib/x86_64-linux-gnu -l:libEGL.so.1 -l:libGLESv2.so.2 -o "$OUT/hostrender"
python3 tools/hostrender/pack_atlas.py app/src/main/assets/sprites "$OUT/atlas.rgba"
for s in start mid boss late; do
  "$OUT/hostrender" $s "$OUT/$s.ppm" 2400 1080 2.75 "$OUT/atlas.rgba"
  python3 -c "from PIL import Image;Image.open('$OUT/$s.ppm').resize((1200,540)).save('$OUT/$s.png')"
done
ls "$OUT"/*.png
