#!/usr/bin/env python3
"""Cuts the designed boss renders (flat green / magenta key background, top-down, nose UP = towards the top of the screen) into
atlas cells.   usage: tools/make_boss_sprites.py --src DIR [--preview DIR] [--only 5,6,7]

tools/boss_sprites.json: {"<endless boss id 0..19>": {"name", "body": {"file","key"}, "part": {"file","key","mode"}}}
  body -> app/src/main/assets/sprites/boss_<id>.png     (256x256 RGBA, atlas cell 15+id)
  part -> app/src/main/assets/sprites/bossorn_<id>.png  (256x256 RGBA, atlas cell 55+id; the animated detached layer)
Modes of `part`:
  ring      same framing as the body (whole frame scaled like the body), so a ring / halo drawn at the same quad lines up with it.
  arm_left  the LEFT half of a two-piece image (e.g. two gatling arms), tight-cropped and fitted to the cell. The renderer mirrors it
            for the right piece and places it with constants in game/render/BossArt.cpp.
  tight     the whole image, tight-cropped (single detached part).
`part.keyall: true` also clears key-coloured holes that do not touch the border (the inside of a ring).
The body keeps the source framing: the whole source square is scaled to 97% of the cell and centred (so symmetric art stays centred and
the renderer's rotation/sway pivots on the middle of the boss).  Source images are NOT committed (big): pass the folder with --src.
"""
import sys, json, os, numpy as np
from PIL import Image
from scipy import ndimage as ndi

CELL = 256
FRAME = 0.97

def keydist(a, key):
    k = np.array({"green": (0, 255, 0), "magenta": (255, 0, 255)}[key], np.float32)
    return np.sqrt(((a - k) ** 2).sum(2))

def keyed(path, key, keyall=False):
    """RGBA at source resolution: key colour connected to the border -> transparent, feathered edge, de-spilled.
    keyall=True also removes key-coloured pixels NOT connected to the border (holes: the inside of a ring); only for art with no key colour."""
    a = np.asarray(Image.open(path).convert("RGB")).astype(np.float32)
    d = keydist(a, key)
    lab, n = ndi.label(d < 90)
    border = set(np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]))) - {0}
    bgm = (d < 90) if keyall else np.isin(lab, list(border))
    near = ndi.binary_dilation(bgm, iterations=4)
    ramp = np.clip((d - 60) / 140.0, 0, 1)
    alpha = np.where(bgm, 0.0, np.where(near, ramp, 1.0))
    alpha = ndi.gaussian_filter(alpha, .6)
    alpha = np.where(bgm & ~ndi.binary_dilation(~bgm, iterations=1), 0, alpha)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    edge = near & ~bgm
    if key == "green":
        g = np.where(edge, np.minimum(g, np.maximum(r, b) * 1.05 + 4), g)
    else:
        m = np.where(edge, g * 1.05 + 4, 1e9)
        r = np.minimum(r, np.maximum(m, g)); b = np.minimum(b, np.maximum(m, g))
    return Image.fromarray(np.dstack([r, g, b, alpha * 255]).clip(0, 255).astype(np.uint8), "RGBA")

def frame_cell(img, side):
    """whole source square -> FRAME of the cell, centred (source `side` px is the reference so body and ring share a scale)."""
    k = CELL * FRAME / side
    w, h = max(1, round(img.width * k)), max(1, round(img.height * k))
    out = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
    out.alpha_composite(img.resize((w, h), Image.LANCZOS), ((CELL - w) // 2, (CELL - h) // 2))
    return out

def tight_cell(img):
    img = img.crop(img.getbbox())
    k = CELL * .96 / max(img.size)
    img = img.resize((max(1, round(img.width * k)), max(1, round(img.height * k))), Image.LANCZOS)
    out = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
    out.alpha_composite(img, ((CELL - img.width) // 2, (CELL - img.height) // 2))
    return out

if __name__ == "__main__":
    if "--src" not in sys.argv: sys.exit(__doc__)
    src = sys.argv[sys.argv.index("--src") + 1]
    prev = sys.argv[sys.argv.index("--preview") + 1] if "--preview" in sys.argv else None
    cfg = json.load(open("tools/boss_sprites.json"))
    only = set(sys.argv[sys.argv.index("--only") + 1].split(",")) if "--only" in sys.argv else None  # e.g. --only 5,6,7
    for idx, c in sorted(cfg.items(), key=lambda kv: int(kv[0])):
        if only and idx not in only: continue
        body = keyed(os.path.join(src, c["body"]["file"]), c["body"]["key"], c["body"].get("keyall", False))
        side = max(body.size)
        outs = {"boss": frame_cell(body, side)}
        if "part" in c:
            p = c["part"]; part = keyed(os.path.join(src, p["file"]), p["key"], p.get("keyall", False)); mode = p.get("mode", "ring")
            if mode == "ring": outs["bossorn"] = frame_cell(part, side)
            elif mode == "arm_left": outs["bossorn"] = tight_cell(part.crop((0, 0, part.width // 2, part.height)))
            else: outs["bossorn"] = tight_cell(part)
        for k, im in outs.items():
            im.save(f"app/src/main/assets/sprites/{k}_{idx}.png", optimize=True)
            if prev:
                bg = Image.new("RGBA", im.size, (12, 16, 30, 255)); bg.alpha_composite(im); bg.convert("RGB").save(f"{prev}/{k}_{idx}.png")
        print(f"boss {idx} {c.get('name','')}: " + ", ".join(outs))
