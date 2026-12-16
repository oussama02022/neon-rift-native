#!/bin/bash
# Contact sheet of one designed boss in every state: tools/hostrender/boss_sheet.sh <endless boss id> [outdir]
# Needs the harness built (tools/hostrender/run.sh builds it into /tmp/hostrender) and EGL on the host (Mesa llvmpipe).
# Panels: phase 1 idle | phase 2 wind-up (telegraph) | phase 3 idle | phase 3 just fired (muzzle flash + the boss's own bullets).
set -e
cd "$(dirname "$0")/../.."
ID=${1:?usage: boss_sheet.sh <boss id> [outdir]}; OUT=${2:-/tmp/hostrender}; mkdir -p "$OUT"
export EGL_PLATFORM=surfaceless
BIN="$OUT/hostrender"; [ -x "$BIN" ] || { echo "build the harness first: tools/hostrender/run.sh $OUT"; exit 1; }
python3 tools/hostrender/pack_atlas.py app/src/main/assets/sprites "$OUT/atlas.rgba"
i=0
for st in "BOSSPHASE=1" "BOSSPHASE=2 BOSSTELE=1" "BOSSPHASE=3" "BOSSPHASE=3 BOSSFIRE=1"; do
  env $st "$BIN" boss$ID "$OUT/bs$i.ppm" 2400 1080 2.75 "$OUT/atlas.rgba" >/dev/null 2>&1; i=$((i+1))
done
python3 - "$OUT" "$ID" <<'P'
import sys
from PIL import Image
out, bid = sys.argv[1], sys.argv[2]
tiles = []
for i in range(4):
    im = Image.open(f"{out}/bs{i}.ppm"); w, h = im.size
    tiles.append(im.crop((w // 2 - 120, h // 2 - 330, w // 2 + 780, h // 2 + 330)))  # the boss sits right of the ship
sheet = Image.new("RGB", (tiles[0].width * 2, tiles[0].height * 2))
for i, t in enumerate(tiles): sheet.paste(t, ((i % 2) * t.width, (i // 2) * t.height))
sheet.save(f"{out}/boss{bid}_sheet.png"); print(f"{out}/boss{bid}_sheet.png")
P
