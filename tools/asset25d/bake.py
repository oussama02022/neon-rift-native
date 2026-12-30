#!/usr/bin/env python3
"""NEON RIFT 2.5D asset baker (numpy, no GPU / no Blender needed).

A model is a list of parts (see models.py).  The baker renders the model orthographically from above, exactly like a Blender
orthographic top camera would, and writes three maps per asset:
    <name>_a.png   albedo RGB + alpha (AO baked in, straight alpha, edge colour bled)
    <name>_n.png   object-space normal (x right, y down, z toward the camera) RGB + A = metalness / specular mask
    <name>_e.png   emissive RGB
The same models are built in Blender by bake_blender.py (CI); both produce the same three maps, the game loads them identically.

usage: bake.py <model> [--size 256] [--out DIR]       |  bake.py --all
"""
import argparse, json, math, os, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import models as M

SS = 2  # supersampling


def hash2(ix, iy, seed=0):
    h = (ix * 374761393 + iy * 668265263 + seed * 2147483647) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def blur(a, r):
    if r <= 0: return a
    k = np.exp(-0.5 * (np.arange(-3 * r, 3 * r + 1) / r) ** 2); k /= k.sum()
    a = np.apply_along_axis(lambda v: np.convolve(np.pad(v, 3 * r, mode='edge'), k, 'valid'), 0, a)
    return np.apply_along_axis(lambda v: np.convolve(np.pad(v, 3 * r, mode='edge'), k, 'valid'), 1, a)


def part_height(p, X, Y):
    """returns (z, inside) of the part's top surface at world coords X,Y (unit square [-1,1]^2, +x = nose)."""
    t = p['t']
    cx, cy = p.get('at', (0, 0)); rot = math.radians(p.get('rot', 0))
    if p.get('mirror_y'): Y = np.abs(Y)
    x = X - cx; y = Y - cy
    c, s = math.cos(-rot), math.sin(-rot)
    u = x * c - y * s; v = x * s + y * c
    z0, z1 = p.get('z', (0.0, 0.3)); bev = p.get('bevel', 0.04); pw = p.get('prof', 0.6)
    if t == 'poly':  # convex polygon, extruded with a bevelled top; sdf = max over half planes
        pts = np.array(p['pts'], float); n = len(pts)
        d = np.full(X.shape, -1e9)
        for i in range(n):
            a = pts[i]; b = pts[(i + 1) % n]; e = b - a; ln = math.hypot(*e); nx, ny = e[1] / ln, -e[0] / ln
            d = np.maximum(d, (u - a[0]) * nx + (v - a[1]) * ny)
        inside = d < 0
        k = np.clip(-d / max(bev, 1e-4), 0, 1) ** pw
        z = z0 + (z1 - z0) * k
    elif t == 'dome':  # ellipsoid cap
        rx, ry = p['r']; q = (u / rx) ** 2 + (v / ry) ** 2
        inside = q < 1
        z = z0 + (z1 - z0) * np.sqrt(np.clip(1 - q, 0, 1))
    elif t == 'cyl':  # flat-topped (rounded) elliptical cylinder
        rx, ry = p['r']; q = np.sqrt((u / rx) ** 2 + (v / ry) ** 2)
        inside = q < 1
        k = np.clip((1 - q) * min(rx, ry) / max(bev, 1e-4), 0, 1) ** pw
        z = z0 + (z1 - z0) * k
    elif t == 'ridge':  # a roof: height falls off linearly with |v| inside a rectangle |u|<=l, |v|<=w
        l, w = p['size']
        inside = (np.abs(u) < l) & (np.abs(v) < w)
        z = z0 + (z1 - z0) * np.clip(1 - np.abs(v) / w, 0, 1) ** pw * np.clip((l - np.abs(u)) / max(bev, 1e-4), 0, 1) ** .5
    else:
        raise ValueError(t)
    return np.where(inside, z, -1.0), inside


def render(model, size):
    n = size * SS
    ax = (np.arange(n) + .5) / n * 2 - 1
    X, Y = np.meshgrid(ax, ax)  # Y grows downward (image space = game space)
    Z = np.full((n, n), -1.0); MID = np.full((n, n), -1, int)
    parts = model['parts']
    for i, p in enumerate(parts):
        z, ins = part_height(p, X, Y)
        up = ins & (z >= Z - 1e-6)
        Z = np.where(up, z, Z); MID = np.where(up, i, MID)
    return X, Y, Z, MID


def detail(model, X, Y, Z, MID):
    """procedural surface detail: panel lines + rivets as extra height, per-part tint noise. returns (height, tint, rough)."""
    n = Z.shape[0]
    H = np.zeros_like(Z); tint = np.ones(Z.shape + (3,)); metal = np.zeros_like(Z)
    for i, p in enumerate(model['parts']):
        m = MID == i
        if not m.any(): continue
        mat = M.MATS[p.get('mat', 'steel')]
        metal[m] = mat['metal']
        base = np.array(mat['rgb'], float)
        tint[m] = base
        det = p.get('detail', mat.get('detail', 1.0))
        if det <= 0: continue
        # panel tiles: brightness per cell + groove lines at the cell borders
        cs = p.get('panel', mat.get('panel', 0.22))
        gx = (X + 3) / cs; gy = (Y + 3) / cs
        ix = np.floor(gx).astype(int); iy = np.floor(gy).astype(int)
        r = np.vectorize(lambda a, b: hash2(a, b, i), otypes=[float])(ix, iy) if False else hash2(ix, iy, i)
        fx = gx - ix; fy = gy - iy
        edge = np.minimum(np.minimum(fx, 1 - fx), np.minimum(fy, 1 - fy)) * cs
        groove = np.clip(1 - edge / 0.006, 0, 1)
        H[m] -= (groove * 0.012 * det)[m]
        tint[m] *= (0.93 + 0.14 * r[m])[:, None]
        # brushed streaks along the nose axis
        st = hash2((Y * 260).astype(int), 7, i)
        tint[m] *= (0.95 + 0.07 * st[m])[:, None]
        # rivets near panel corners
        rv = np.clip(1 - np.hypot(fx - .12, fy - .12) * cs / 0.0075, 0, 1) + np.clip(1 - np.hypot(fx - .88, fy - .88) * cs / 0.0075, 0, 1)
        H[m] += (rv * 0.010 * det)[m]
        H[m] += (0.002 * (st - .5))[m]
    return H, tint, metal


def downsample(a, k):
    n = a.shape[0] // k
    return a.reshape(n, k, n, k, -1).mean(axis=(1, 3)) if a.ndim == 3 else a.reshape(n, k, n, k).mean(axis=(1, 3))


def bake(name, size=256, out='.'):
    model = M.MODELS[name]
    X, Y, Z, MID = render(model, size)
    cover = (Z >= 0).astype(float)
    H, tint, metal = detail(model, X, Y, Z, MID)
    h = np.where(Z >= 0, Z + H, 0.0)
    # edge-aware smoothing keeps the bevel profile but removes the stair steps from the supersampled heightfield
    hs = blur(h, 1)
    gy, gx = np.gradient(hs, 2.0 / Z.shape[0])
    sl = model.get('normal_strength', 0.9)
    nx = -gx * sl; ny = -gy * sl; nz = np.ones_like(nx)
    ln = np.sqrt(nx * nx + ny * ny + nz * nz); nx /= ln; ny /= ln; nz /= ln
    # ambient occlusion from the height field: lower than the blurred neighbourhood -> darker
    ao = np.clip(1 - 3.2 * np.clip(blur(h, 8) - h, 0, 0.3), 0.35, 1)
    ao *= np.clip(0.80 + 0.45 * (h / max(h.max(), 1e-3)), 0, 1)
    alb = np.clip(tint * ao[..., None], 0, 1)
    # emissive
    em = np.zeros(Z.shape + (3,))
    for i, p in enumerate(model['parts']):
        mat = M.MATS[p.get('mat', 'steel')]
        if mat.get('emit') is None: continue
        m = MID == i
        k = p.get('emit', 1.0)
        em[m] = np.array(mat['emit'], float) * k
        alb[m] *= 0.5
    # edge lines inside emissive parts: slits only (use panel groove mask)
    nrm = np.stack([nx * .5 + .5, ny * .5 + .5, nz * .5 + .5, np.clip(metal, 0, 1)], -1)
    A = np.concatenate([alb, cover[..., None]], -1)
    # downsample (premultiplied so the edge colour does not darken)
    A_p = A.copy(); A_p[..., :3] *= cover[..., None]
    A_d = downsample(A_p, SS); a = A_d[..., 3]
    rgb = np.where(a[..., None] > 1e-3, A_d[..., :3] / np.maximum(a[..., None], 1e-3), 0)
    N_d = downsample(nrm * cover[..., None], SS)
    N_d[..., :3] = np.where(a[..., None] > 1e-3, N_d[..., :3] / np.maximum(a[..., None], 1e-3), .5)
    N_d[..., 3] = np.where(a > 1e-3, N_d[..., 3] / np.maximum(a, 1e-3), 0)
    E_d = downsample(em * cover[..., None], SS)
    a8 = lambda v: np.clip(v * 255 + .5, 0, 255).astype(np.uint8)
    os.makedirs(out, exist_ok=True)
    # bleed edge colours into the transparent area (no dark / green halos when the atlas is filtered)
    mask = a > 0.02
    from PIL import ImageFilter
    rgbi = Image.fromarray(a8(rgb))
    for _ in range(3):
        rgbi = rgbi.filter(ImageFilter.MaxFilter(3))
    rgbf = np.where(mask[..., None], rgb, np.asarray(rgbi) / 255.0)
    Image.fromarray(np.dstack([a8(rgbf), a8(a)]), 'RGBA').save(f'{out}/{name}_a.png')
    Image.fromarray(a8(N_d[..., :3] * 1.0 + 0)).save(f'{out}/{name}_n.png')
    Image.fromarray(np.dstack([a8(N_d[..., :3]), a8(N_d[..., 3])]), 'RGBA').save(f'{out}/{name}_n.png')
    Image.fromarray(a8(E_d)).save(f'{out}/{name}_e.png')
    return a.sum()


def bake_tile(name, size=512, out='.'):
    """seamless floor tile (wraps in both axes)."""
    spec = M.TILES[name]
    n = 480  # period; the 512 px cell holds it plus a 16 px wrapped gutter (bilinear / mip safe, tiles without seams)
    ax = np.arange(n) / n
    X, Y = np.meshgrid(ax, ax)
    cells = spec['cells']  # panels per tile side
    gx = X * cells; gy = Y * cells
    ix = np.floor(gx).astype(int) % cells; iy = np.floor(gy).astype(int) % cells
    fx = gx - np.floor(gx); fy = gy - np.floor(gy)
    r = hash2(ix, iy, 3)
    edge = np.minimum(np.minimum(fx, 1 - fx), np.minimum(fy, 1 - fy)) / cells
    seam = np.clip(1 - edge / 0.0045, 0, 1)
    bevel = np.clip(edge / 0.012, 0, 1)
    H = bevel * 0.5 - seam * 0.6
    # diamond plate on every second panel: raised ribs along two diagonals (periodic in the tile)
    dp = ((ix + iy) % 3 == 0)
    d1 = np.abs(((fx + fy) * 6) % 1 - .5); d2 = np.abs(((fx - fy) * 6) % 1 - .5)
    rib = np.clip(1 - np.minimum(d1, d2) * 9, 0, 1)
    H += np.where(dp, rib * 0.35, 0)
    # vent slats on some panels
    vent = ((ix * 7 + iy * 3) % 5 == 1)
    slat = (np.sin(fy * 26) > 0.2) & (fx > .2) & (fx < .8) & (fy > .15) & (fy < .85)
    H -= np.where(vent & slat, 0.5, 0)
    # rivets at panel corners
    for ox, oy in ((.1, .1), (.9, .1), (.1, .9), (.9, .9)):
        dd = np.hypot(((fx - ox + .5) % 1) - .5, ((fy - oy + .5) % 1) - .5) * (1 / cells)
        H += np.clip(1 - dd / 0.0065, 0, 1) * 0.5
    H += (hash2((X * 1024).astype(int), (Y * 1024).astype(int), 9) - .5) * 0.06  # grain
    base = np.array(spec['rgb'], float)
    alb = base[None, None, :] * (0.78 + 0.30 * r[..., None]) * (0.78 + 0.28 * np.clip(H + .6, 0, 1.2)[..., None])
    alb = alb * np.where(dp, 1.12, 1.0)[..., None]
    # wrap-around gradients
    gxs = (np.roll(H, -1, 1) - np.roll(H, 1, 1)) * 0.5 * n * 0.0045
    gys = (np.roll(H, -1, 0) - np.roll(H, 1, 0)) * 0.5 * n * 0.0045
    nx, ny, nz = -gxs, -gys, np.ones_like(H)
    ln = np.sqrt(nx * nx + ny * ny + nz * nz); nx /= ln; ny /= ln; nz /= ln
    metal = np.where(dp, 0.9, 0.55) * np.clip(1 - seam, 0, 1)
    em = np.zeros((n, n, 3))
    # glowing seam strips on the panel borders of a few panels + status lights
    strip = ((ix * 5 + iy * 11) % 7 == 2) & (edge < 0.0035) & (edge > 0.0012)
    em[strip] = np.array(spec['emit'], float) * .9
    for ox, oy in ((.5, .5),):
        led = ((ix * 3 + iy * 5) % 4 == 1) & (np.hypot(fx - ox, fy - oy) < 0.022)
        em[led] = np.array(spec['emit2'], float)
    a8 = lambda v: np.clip(v * 255 + .5, 0, 255).astype(np.uint8)
    pad = lambda arr: np.pad(arr, ((16, 16), (16, 16)) + ((0, 0),) * (arr.ndim - 2), mode='wrap')
    os.makedirs(out, exist_ok=True)
    Image.fromarray(np.dstack([a8(pad(alb)), np.full((n + 32, n + 32), 255, np.uint8)]), 'RGBA').save(f'{out}/{name}_a.png')
    Image.fromarray(np.dstack([a8(pad(nx * .5 + .5)), a8(pad(ny * .5 + .5)), a8(pad(nz * .5 + .5)), a8(pad(metal))]), 'RGBA').save(f'{out}/{name}_n.png')
    Image.fromarray(a8(pad(em))).save(f'{out}/{name}_e.png')
    # pre-lit variant: the floor never rotates and the key light is fixed, so the exact in-shader lighting (diffuse + spec + emissive) can be
    # baked once -> the game draws the floor with ONE texture fetch instead of three
    L = np.array([-0.50, -0.62, 0.72]); L /= np.linalg.norm(L)
    Hh = L + np.array([0, 0, 1.0]); Hh /= np.linalg.norm(Hh)
    N = np.stack([nx, ny, nz], -1)
    diff = np.clip((N * L).sum(-1), 0, 1); spec = np.clip((N * Hh).sum(-1), 0, 1) ** 26 * metal * 0.75
    lit = alb * (0.40 + 0.80 * diff)[..., None] + spec[..., None] * np.array([0.85, 0.92, 1.0]) + em
    Image.fromarray(np.dstack([a8(pad(np.clip(lit, 0, 1))), np.full((n + 32, n + 32), 255, np.uint8)]), 'RGBA').save(f'{out}/floor_prelit_a.png')


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('model', nargs='?'); ap.add_argument('--size', type=int, default=512)
    ap.add_argument('--out', default='app/src/main/assets/lit25'); ap.add_argument('--all', action='store_true')
    a = ap.parse_args()
    names = list(M.MODELS) if a.all else [a.model]
    for nm in names:
        if nm in M.TILES: bake_tile(nm, 512, a.out)
        else: bake(nm, a.size, a.out)
        print('baked', nm)
    if a.all:
        for nm in M.TILES: bake_tile(nm, 512, a.out); print('baked tile', nm)
