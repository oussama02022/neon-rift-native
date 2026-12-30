#!/usr/bin/env python3
"""Packs enemy_0..13, player, boss_0..19, comp_0..11 into the same 11x11 atlas the app builds (128px cells) -> raw RGBA."""
import sys
from PIL import Image
src, out = sys.argv[1], sys.argv[2]
names = [f"enemy_{i}" for i in range(14)] + ["player"] + [f"boss_{i}" for i in range(20)] + [f"comp_{i}" for i in range(12)] + [f"skin_{n}" for n in "default crimson frost emerald golden void inferno spectral".split()] + [f"bossorn_{i}" for i in range(20)] + [f"bul_{n}" for n in "smg flame disc cryo swarm rift rocket grenade railgun sniper".split()] + ["en_swarm_wings", "en_orbiter_ring", "en_elite_blades"] + [f"sboss_{i}" for i in range(20)]
names += [f"en2_{i}" for i in range(35)]  # 108.. designed enemy sprites (owner 80)
import os
CELL = int(os.environ.get("ATLASCELL", "128"))  # the app uses 128 / 192 / 256 by device RAM (NativeGameView.buildAtlas)
sheet = Image.new("RGBA", (12 * CELL, 12 * CELL), (0, 0, 0, 0))
for i, n in enumerate(names):
    if n.startswith("enemy_") or n=="player": continue  # drawn by C++ (game/art) at run time
    if n.startswith("en2_") and not os.path.exists(f"{src}/{n}.png"): continue
    im = Image.open(f"{src}/{n}.png").convert("RGBA").resize((CELL, CELL), Image.BILINEAR)
    sheet.paste(im, ((i % 12) * CELL, (i // 12) * CELL))
open(out, "wb").write(sheet.tobytes())

# high-resolution boss atlas (4x4 x 512, cells 0..7 bosshi_<id>, 8..15 bossornhi_<id>) -> <out>.boss.rgba + mask in <out>.boss.mask
hi = Image.new("RGBA", (2048, 2048), (0, 0, 0, 0)); mask = 0
for i in range(16):
    f = f"{src}/bosshi_{i}.png" if i < 8 else f"{src}/bossornhi_{i - 8}.png"
    if not os.path.exists(f): continue
    hi.paste(Image.open(f).convert("RGBA"), ((i % 4) * 512, (i // 4) * 512)); mask |= 1 << i
open(out + ".boss.rgba", "wb").write(hi.tobytes()); open(out + ".boss.mask", "w").write(str(mask))

# visual-25d lit atlas: rows = ship_default, enemy_tank, floor_deck; columns = albedo | normal | emissive (512 px cells) -> <out>.lit.rgba
LIT = ["ship_default", "enemy_tank", "floor_deck", "floor_prelit"]
lit_dir = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../app/src/main/assets/lit25")
la = Image.new("RGBA", (1536, 512 * len(LIT)), (0, 0, 0, 0))
for r_, nm in enumerate(LIT):
    for c_, k in enumerate("ane"):
        f = os.path.join(lit_dir, f"{nm}_{k}.png")
        if os.path.exists(f): la.paste(Image.open(f).convert("RGBA"), (c_ * 512, r_ * 512))
open(out + ".lit.rgba", "wb").write(la.tobytes())
