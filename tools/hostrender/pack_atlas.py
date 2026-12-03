#!/usr/bin/env python3
"""Packs enemy_0..13, player, boss_0..19 into the same 6x6 atlas the app builds (128px cells) -> raw RGBA."""
import sys
from PIL import Image
src, out = sys.argv[1], sys.argv[2]
names = [f"enemy_{i}" for i in range(14)] + ["player"] + [f"boss_{i}" for i in range(20)]
sheet = Image.new("RGBA", (768, 768), (0, 0, 0, 0))
for i, n in enumerate(names):
    im = Image.open(f"{src}/{n}.png").convert("RGBA").resize((128, 128), Image.BILINEAR)
    sheet.paste(im, ((i % 6) * 128, (i // 6) * 128))
open(out, "wb").write(sheet.tobytes())
