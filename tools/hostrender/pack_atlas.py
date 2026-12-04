#!/usr/bin/env python3
"""Packs enemy_0..13, player, boss_0..19, comp_0..11 into the same 7x7 atlas the app builds (128px cells) -> raw RGBA."""
import sys
from PIL import Image
src, out = sys.argv[1], sys.argv[2]
names = [f"enemy_{i}" for i in range(14)] + ["player"] + [f"boss_{i}" for i in range(20)] + [f"comp_{i}" for i in range(12)]
sheet = Image.new("RGBA", (896, 896), (0, 0, 0, 0))
for i, n in enumerate(names):
    im = Image.open(f"{src}/{n}.png").convert("RGBA").resize((128, 128), Image.BILINEAR)
    sheet.paste(im, ((i % 7) * 128, (i // 7) * 128))
open(out, "wb").write(sheet.tobytes())
