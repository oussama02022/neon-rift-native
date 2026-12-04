#!/usr/bin/env python3
"""Packs enemy_0..13, player, boss_0..19, comp_0..11 into the same 9x9 atlas the app builds (128px cells) -> raw RGBA."""
import sys
from PIL import Image
src, out = sys.argv[1], sys.argv[2]
names = [f"enemy_{i}" for i in range(14)] + ["player"] + [f"boss_{i}" for i in range(20)] + [f"comp_{i}" for i in range(12)] + [f"skin_{n}" for n in "default crimson frost emerald golden void inferno spectral".split()] + [f"bossorn_{i}" for i in range(20)] + [f"bul_{n}" for n in "smg flame disc cryo swarm rift rocket grenade railgun sniper".split()] + ["en_swarm_wings", "en_orbiter_ring", "en_elite_blades"]
sheet = Image.new("RGBA", (1280, 1280), (0, 0, 0, 0))
for i, n in enumerate(names):
    im = Image.open(f"{src}/{n}.png").convert("RGBA").resize((128, 128), Image.BILINEAR)
    sheet.paste(im, ((i % 10) * 128, (i // 10) * 128))
open(out, "wb").write(sheet.tobytes())
