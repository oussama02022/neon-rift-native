"""Model specs shared by bake.py (numpy) and bake_blender.py (Blender).
Coordinates: unit square [-1,1]^2 seen from above, +x = nose / forward, +y = down on screen.  z = height (0..~0.6).
Part types: poly (convex polygon, bevelled extrusion), dome (ellipsoid cap), cyl (flat cylinder), ridge (roof).
Later parts overwrite earlier ones where they are higher.  mirror_y mirrors the part across the x axis (wings, pods ...).
"""

MATS = {
    # rgb = albedo, metal = specular mask (0..1), emit = emissive colour (None = no glow), panel = panel cell size, detail = surface detail amount
    'hull':    dict(rgb=(0.62, 0.74, 0.90), metal=0.75, panel=0.20),
    'hull2':   dict(rgb=(0.26, 0.40, 0.66), metal=0.80, panel=0.15),
    'dark':    dict(rgb=(0.14, 0.16, 0.20), metal=0.55, panel=0.12),
    'trim':    dict(rgb=(0.20, 0.72, 0.95), metal=0.40, panel=0.30, detail=0.4),
    'glass':   dict(rgb=(0.05, 0.16, 0.22), metal=0.95, emit=(0.05, 0.35, 0.5), detail=0.0),
    'engine':  dict(rgb=(0.10, 0.10, 0.12), metal=0.6, emit=(0.15, 0.85, 1.0), detail=0.0),
    'steel':   dict(rgb=(0.45, 0.47, 0.52), metal=0.7, panel=0.2),
    # hostile (red/orange) set for the enemy
    'armor':   dict(rgb=(0.40, 0.19, 0.18), metal=0.7, panel=0.18),
    'armor2':  dict(rgb=(0.25, 0.12, 0.12), metal=0.75, panel=0.14),
    'ironx':   dict(rgb=(0.20, 0.19, 0.21), metal=0.8, panel=0.10),
    'eye':     dict(rgb=(0.20, 0.02, 0.03), metal=0.3, emit=(1.0, 0.22, 0.18), detail=0.0),
    'vent':    dict(rgb=(0.08, 0.04, 0.04), metal=0.3, emit=(1.0, 0.45, 0.12), detail=0.0),
}

MODELS = {}

# ---------------------------------------------------------------- player ship ("Vanguard"), nose to +x
MODELS['ship_default'] = dict(normal_strength=1.7, parts=[
    # swept wings (mirrored), low
    dict(t='poly', mat='hull2', z=(0.04, 0.16), bevel=0.05, mirror_y=True,
         pts=[(0.30, 0.10), (-0.50, 0.60), (-0.80, 0.58), (-0.66, 0.30), (-0.42, 0.14)]),
    # wing leading-edge trim
    dict(t='poly', mat='trim', z=(0.10, 0.19), bevel=0.02, mirror_y=True, detail=0.3,
         pts=[(0.18, 0.14), (-0.44, 0.52), (-0.48, 0.49), (0.12, 0.12)]),
    # wing-tip pods
    dict(t='cyl', mat='dark', z=(0.04, 0.24), bevel=0.03, r=(0.20, 0.06), at=(-0.64, 0.55), mirror_y=True),
    dict(t='cyl', mat='engine', z=(0.20, 0.26), bevel=0.01, r=(0.05, 0.035), at=(-0.80, 0.55), mirror_y=True),
    # main fuselage
    dict(t='poly', mat='hull', z=(0.06, 0.34), bevel=0.14, pts=[(0.98, 0.0), (0.55, 0.16), (-0.05, 0.22), (-0.72, 0.20), (-0.88, 0.0 + 0.10), (-0.88, -0.10), (-0.72, -0.20), (-0.05, -0.22), (0.55, -0.16)]),
    # dorsal spine
    dict(t='ridge', mat='hull2', z=(0.30, 0.46), size=(0.62, 0.09), at=(-0.02, 0), bevel=0.2, prof=0.7),
    # intakes
    dict(t='poly', mat='dark', z=(0.28, 0.36), bevel=0.02, mirror_y=True, pts=[(0.20, 0.13), (-0.22, 0.17), (-0.22, 0.10), (0.16, 0.085)]),
    # cockpit canopy
    dict(t='dome', mat='glass', z=(0.30, 0.55), r=(0.30, 0.11), at=(0.34, 0)),
    # rear engine block + nozzles
    dict(t='poly', mat='dark', z=(0.10, 0.30), bevel=0.05, pts=[(-0.68, 0.19), (-0.92, 0.17), (-0.92, -0.17), (-0.68, -0.19)]),
    dict(t='cyl', mat='engine', z=(0.18, 0.28), bevel=0.02, r=(0.10, 0.075), at=(-0.90, 0.10)),
    dict(t='cyl', mat='engine', z=(0.18, 0.28), bevel=0.02, r=(0.10, 0.075), at=(-0.90, -0.10)),
    # nose light strip
    dict(t='poly', mat='trim', z=(0.34, 0.37), bevel=0.01, pts=[(0.86, 0.02), (0.62, 0.06), (0.62, -0.06), (0.86, -0.02)], detail=0.0),
])

# ---------------------------------------------------------------- enemy: TANK (heavy armoured crawler), faces +x
MODELS['enemy_tank'] = dict(normal_strength=1.7, parts=[
    # tracks / side skirts
    dict(t='poly', mat='ironx', z=(0.02, 0.22), bevel=0.05, mirror_y=True, pts=[(0.70, 0.56), (0.74, 0.92), (-0.74, 0.92), (-0.70, 0.56)]),
    dict(t='cyl', mat='dark', z=(0.10, 0.30), bevel=0.02, r=(0.07, 0.07), at=(0.58, 0.74), mirror_y=True),
    dict(t='cyl', mat='dark', z=(0.10, 0.30), bevel=0.02, r=(0.07, 0.07), at=(-0.58, 0.74), mirror_y=True),
    # hull (octagon)
    dict(t='poly', mat='armor', z=(0.10, 0.36), bevel=0.12, pts=[(0.72, 0.30), (0.40, 0.66), (-0.40, 0.66), (-0.74, 0.34), (-0.74, -0.34), (-0.40, -0.66), (0.40, -0.66), (0.72, -0.30)]),
    # front glacis wedge
    dict(t='poly', mat='armor2', z=(0.20, 0.44), bevel=0.10, pts=[(0.86, 0.0 + 0.24), (0.52, 0.40), (0.40, 0.0), (0.52, -0.40), (0.86, -0.24)]),
    # side armour plates
    dict(t='poly', mat='armor2', z=(0.30, 0.46), bevel=0.04, mirror_y=True, pts=[(0.20, 0.40), (-0.30, 0.46), (-0.34, 0.58), (0.18, 0.54)]),
    # engine deck vents (glowing slits)
    dict(t='poly', mat='vent', z=(0.34, 0.38), bevel=0.0, pts=[(-0.50, 0.28), (-0.66, 0.28), (-0.66, 0.18), (-0.50, 0.18)], mirror_y=True),
    dict(t='poly', mat='vent', z=(0.34, 0.38), bevel=0.0, pts=[(-0.50, 0.08), (-0.66, 0.08), (-0.66, 0.0 - 0.08), (-0.50, -0.08)]),
    # turret ring + turret
    dict(t='cyl', mat='ironx', z=(0.30, 0.50), bevel=0.04, r=(0.34, 0.34), at=(0.04, 0)),
    dict(t='cyl', mat='armor', z=(0.40, 0.66), bevel=0.10, r=(0.28, 0.26), at=(0.02, 0)),
    # barrel + muzzle brake
    dict(t='poly', mat='ironx', z=(0.44, 0.60), bevel=0.04, pts=[(0.98, 0.07), (0.20, 0.08), (0.20, -0.08), (0.98, -0.07)]),
    dict(t='poly', mat='dark', z=(0.46, 0.66), bevel=0.02, pts=[(0.98, 0.12), (0.86, 0.12), (0.86, -0.12), (0.98, -0.12)]),
    dict(t='dome', mat='eye', z=(0.60, 0.70), r=(0.07, 0.07), at=(0.10, 0.0)),
    dict(t='dome', mat='eye', z=(0.55, 0.62), r=(0.045, 0.045), at=(-0.12, 0.12), mirror_y=True),
])

# ---------------------------------------------------------------- seamless floor tiles (not parts: procedural, see bake_tile)
TILES = {
    'floor_deck': dict(cells=4, rgb=(0.085, 0.10, 0.13), emit=(0.06, 0.32, 0.50), emit2=(0.55, 0.16, 0.12)),
}

