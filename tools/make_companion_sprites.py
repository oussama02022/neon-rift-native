#!/usr/bin/env python3
"""Cuts the designed companion renders (black background, head UP) into game sprites.

usage: tools/make_companion_sprites.py IDX=path.png [IDX=path.png ...]     (IDX = companion index 0..11 in COMPANIONS order)
Output: app/src/main/assets/sprites/comp_<IDX>.png (256x256 RGBA, head pointing RIGHT = the atlas sprite convention,
art fitted into FILL of the cell, centred on its bounding box). Same background removal as make_ship_sprites.py
(pixels connected to the border that are near black; interior dark panels are kept, edge band feathered).
"""
import sys
import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage as ndi

CELL, FILL = 256, 0.94
THR, LO, HI = 40, 12, 52

def cut(path, down=False):
    im = Image.open(path).convert("RGB")
    a = np.asarray(im).astype(np.float32)
    mx = np.asarray(im.filter(ImageFilter.GaussianBlur(1.0))).max(2)
    bg = mx < THR
    lab, _ = ndi.label(bg)
    border = set(np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]))) - {0}
    bgm = np.isin(lab, list(border))
    near = ndi.binary_dilation(bgm, iterations=3)
    ramp = np.clip((a.max(2) - LO) / (HI - LO), 0, 1)
    alpha = np.where(bgm, 0.0, np.where(near, ramp, 1.0))
    alpha = ndi.gaussian_filter(alpha, .7)
    alpha = np.where(bgm & ~ndi.binary_dilation(~bgm, iterations=1), 0, alpha)
    # drop tiny stray specks far from the body (sparks keep their glow, but isolated dots would shift the bounding box)
    solid = alpha > .25
    lab2, n = ndi.label(ndi.binary_dilation(solid, iterations=6))
    if n > 1:
        sizes = ndi.sum(solid, lab2, range(1, n + 1))
        keep = np.isin(lab2, [i + 1 for i, s in enumerate(sizes) if s > 0.02 * sizes.max()])
        alpha = np.where(keep, alpha, 0)
    rgba = np.dstack([a, alpha * 255]).clip(0, 255).astype(np.uint8)
    out = Image.fromarray(rgba, "RGBA")
    ys, xs = np.where(alpha > .04)
    out = out.crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))
    out = out.rotate(90 if down else -90, expand=True)  # head up -> head right (head down: prefix index with "d", e.g. d6=img.png)
    w, h = out.size
    k = CELL * FILL / max(w, h)
    out = out.resize((max(1, round(w * k)), max(1, round(h * k))), Image.LANCZOS)
    cell = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
    cell.paste(out, ((CELL - out.width) // 2, (CELL - out.height) // 2), out)
    return cell

if __name__ == "__main__":
    for arg in sys.argv[1:]:
        i, p = arg.split("=", 1)
        down = i.startswith("d"); i = i.lstrip("d")
        cut(p, down).save(f"app/src/main/assets/sprites/comp_{int(i)}.png", optimize=True)
        print("comp_" + i, "<-", p)
