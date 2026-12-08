#!/usr/bin/env python3
"""Cuts the 8 designed ship renders (black background, nose up) into game sprites.

usage: tools/make_ship_sprites.py default.png crimson.png frost.png emerald.png golden.png void.png inferno.png spectral.png
Output: app/src/main/assets/sprites/skin_<id>.png  (384x384 RGBA, nose pointing RIGHT = the sprite convention of the atlas,
ship length = LEN of the cell, centred on its bounding box). Background = pixels connected to the border that are near black
(interior black panels are kept); the edge band is feathered so the ship blends over the dark game background without a fringe.
"""
import sys, numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage as ndi

IDS = ["default", "crimson", "frost", "emerald", "golden", "void", "inferno", "spectral"]
CELL, LEN, MAXW = 384, 0.84, 0.92
THR, LO, HI = 46, 14, 54

def cut(path):
    im = Image.open(path).convert("RGB")
    a = np.asarray(im).astype(np.float32)
    mx = np.asarray(im.filter(ImageFilter.GaussianBlur(1.2))).max(2)
    bg = mx < THR
    lab, n = ndi.label(bg)
    border = set(np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]))) - {0}
    bgm = np.isin(lab, list(border))
    # feathered alpha: solid inside the ship, ramp on the band next to the background
    near = ndi.binary_dilation(bgm, iterations=3)
    mxr = a.max(2)
    ramp = np.clip((mxr - LO) / (HI - LO), 0, 1)
    alpha = np.where(bgm, 0.0, np.where(near, ramp, 1.0))
    alpha = ndi.gaussian_filter(alpha, .7)
    alpha = np.where(bgm & ~ndi.binary_dilation(~bgm, iterations=1), 0, alpha)
    rgba = np.dstack([a, alpha * 255]).clip(0, 255).astype(np.uint8)
    out = Image.fromarray(rgba, "RGBA")
    ys, xs = np.where(alpha > .04)
    out = out.crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))
    out = out.rotate(-90, expand=True)  # nose up -> nose right
    w, h = out.size
    k = min(CELL * LEN / w, CELL * MAXW / h)
    out = out.resize((max(1, round(w * k)), max(1, round(h * k))), Image.LANCZOS)
    cell = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
    cell.paste(out, ((CELL - out.width) // 2, (CELL - out.height) // 2), out)
    return cell

if __name__ == "__main__":
    for i, p in zip(IDS, sys.argv[1:9]):
        cut(p).save(f"app/src/main/assets/sprites/skin_{i}.png", optimize=True)
        print("skin_" + i)
