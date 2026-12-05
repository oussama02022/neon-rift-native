// Player ships (one per skin), lit/bevelled like the enemies. Included by spritegen.cpp. Coordinates: px from the centre, +x = nose, y down.
// Designed at "192 space" (ship length about 140) and scaled by mainShips() to the size of the original skin art (about 52% of the cell).

struct ShipPal { uint32_t hull, hull2, dark, trim, glow, glass, light1, light2; };

// shared detail: panel lines clipped to `surf`, cockpit, engines, nose tip
static void shipDetails(std::vector<Layer>& v, const SDF& surf, const ShipPal& P, float cockX, float cockLen, float cockW, float engX, float engSpread, float tipX) {
    Mat line = M(0x0e1422, 1.4f); line.noise = 0; line.spec = 0;
    Mat hi = M(0xdbe6f6, 1.1f); hi.noise = 0; hi.alpha = .5f; hi.spec = 0;
    for (float px : {cockX - cockLen - 10, cockX - cockLen - 28, cockX + cockLen + 6}) {
        SDF s = isect(mirrorY(segment({px, 0}, {px - 5, 40}, .8f)), surf);
        v.push_back(L(s, line)); v.push_back(L(move(s, 1.1f, 1.1f), hi));
    }
    Mat eng = M(0x161d2e, 5); eng.spec = .7f; eng.shine = 24;
    v.push_back(L(mirrorY(segment({engX, engSpread}, {engX - 13, engSpread}, 6.5f)), eng));
    Mat core = M(P.light1, 4); core.emit = hex(P.glow); core.noise = 0; core.spec = 0;
    v.push_back(L(mirrorY(circle(engX - 14, engSpread, 3.6f)), core));
    Mat glass = M(P.glass, 9); glass.spec = 1.6f; glass.shine = 64; glass.rim = hex(P.trim); glass.rimPow = 2; glass.emit = hex(P.glass); glass.emitFromEdge = 0; glass.noise = .03f; glass.grad = .5f; glass.spec2 = {.85f, 1, 1};
    v.push_back(Sh(ellipse(cockX, 0, cockLen, cockW), 1, 3, 3.5f, .7f));
    v.push_back(L(ellipse(cockX, 0, cockLen, cockW), glass));
    Mat tip = M(0xffffff, 3); tip.emit = hex(P.light2); tip.noise = 0;
    v.push_back(L(circle(tipX, 0, 2.3f), tip));
}
static Mat shipHull(uint32_t base, uint32_t rim, float bevel = 14) { Mat m = M(base, bevel); m.spec = .95f; m.shine = 40; m.rim = hex(rim); m.rimPow = 2.2f; m.scratch = .45f; return m; }
static Mat shipNeon(uint32_t c, float b = 2) { Mat m = M(c, b); m.emit = hex(c); m.noise = 0; m.spec = .3f; return m; }
static Layer shipNav(float x, float y, uint32_t c) { Mat m = M(c, 3); m.emit = hex(c); m.noise = 0; m.spec = 0; return L(circle(x, y, 2.6f), m); }

static std::vector<Layer> shipDefault() {  // cyan interceptor: swept wings with wing-tip pods
    ShipPal P{0x8196b4, 0x5b6f8c, 0x2a3550, 0x1dd3ff, 0x35e8ff, 0x0a2c4e, 0xbff6ff, 0xffffff};
    std::vector<Layer> v; v.push_back(G(ellipse(-60, 0, 12, 18), 0x35e0ff, 16, .95f));
    SDF wing = mirrorY(polygon({{28, 9}, {-12, 62}, {-48, 70}, {-42, 14}}, 3));
    v.push_back(Sh(wing, 2, 4, 5, .55f)); v.push_back(L(wing, shipHull(0x5b6f8c, 0x2a6e8a, 9)));
    v.push_back(L(mirrorY(polygon({{-40, 11}, {-60, 40}, {-72, 38}, {-62, 10}}, 2)), shipHull(0x2a3550, 0x1f4f66, 6)));
    SDF pod = mirrorY(segment({6, 66}, {-30, 66}, 5.5f));  // slim wing-tip pods with a nose cone and a vent
    v.push_back(Sh(pod, 1, 3, 3, .5f)); v.push_back(L(pod, shipHull(0x3a4a68, 0x1dd3ff, 5)));
    v.push_back(L(mirrorY(circle(9, 66, 3.2f)), shipHull(0xcfe6f6, 0xffffff, 3)));
    v.push_back(L(mirrorY(segment({-6, 66}, {-24, 66}, 1.2f)), shipNeon(0x1dd3ff, 1.2f)));
    SDF body = smoothUni(ellipse(-2, 0, 68, 17), circle(-44, 0, 17), 10);
    v.push_back(Sh(body, 2, 4, 5, .6f)); v.push_back(L(body, shipHull(0x8196b4, 0x4ad8ff, 15)));
    v.push_back(L(mirrorY(segment({24, 13}, {-14, 58}, 1.5f)), shipNeon(0x1dd3ff)));
    v.push_back(L(mirrorY(segment({-44, 64}, {-48, 14}, 1.1f)), shipNeon(0x1dd3ff)));
    shipDetails(v, uni(body, wing), P, 14, 24, 8.6f, -52, 10, 64);
    v.push_back(shipNav(-12, 65, 0xff4d6d)); v.push_back(shipNav(-12, -65, 0x4dff88));
    return v;
}
static std::vector<Layer> shipCrimson() {  // red delta stiletto, gold trim, needle nose
    ShipPal P{0x4a1020, 0x7a1a2e, 0x1a0710, 0xffc247, 0xff6b4d, 0x3a0c14, 0xffe0a0, 0xffd9a0};
    std::vector<Layer> v; v.push_back(G(ellipse(-64, 0, 10, 14), 0xff5a3a, 18, .95f));
    SDF wing = mirrorY(polygon({{34, 8}, {-6, 36}, {-46, 76}, {-58, 66}, {-40, 12}}, 2));
    v.push_back(Sh(wing, 2, 4, 5, .55f)); v.push_back(L(wing, shipHull(0x6b1428, 0xff5a3a, 9)));
    v.push_back(L(mirrorY(segment({30, 10}, {-50, 70}, 1.6f)), shipNeon(0xffc247)));
    v.push_back(L(mirrorY(segment({-6, 38}, {-24, 14}, 1.0f)), shipNeon(0xffc247, 1.5f)));
    SDF body = smoothUni(polygon({{74, 0}, {20, 11}, {-52, 13}, {-60, 0}, {-52, -13}, {20, -11}}, 5), ellipse(-30, 0, 34, 14), 8);
    v.push_back(Sh(body, 2, 4, 5, .6f)); v.push_back(L(body, shipHull(0x2a0a14, 0xff5a3a, 13)));
    v.push_back(L(mirrorY(segment({60, 5}, {-48, 11}, 1.2f)), shipNeon(0xffc247)));
    shipDetails(v, uni(body, wing), P, 16, 22, 7.2f, -54, 8, 74);
    v.push_back(shipNav(-52, 68, 0x4dff88)); v.push_back(shipNav(-52, -68, 0xff4d6d));
    return v;
}
static std::vector<Layer> shipFrost() {  // ice crystal gunship: faceted body ringed with shards
    ShipPal P{0x9fc8ee, 0xe6f4ff, 0x4a6e96, 0xd0ecff, 0xa0d8ff, 0x1a4a7a, 0xffffff, 0xffffff};
    std::vector<Layer> v; v.push_back(G(circle(-6, 0, 40), 0x9fd0ff, 20, .8f));
    for (int i = 0; i < 9; i++) {
        float a = -2.7f + i * .68f, r1 = 40, r2 = (i % 2 ? 66.f : 56.f), w = .17f;
        SDF s = polygon({{std::cos(a - w) * r1, std::sin(a - w) * r1}, {std::cos(a) * r2, std::sin(a) * r2}, {std::cos(a + w) * r1, std::sin(a + w) * r1}}, 1.5f);
        v.push_back(Sh(s, 2, 3, 4, .5f)); v.push_back(L(s, shipHull(0x8ab8e0, 0xe6f4ff, 8)));
    }
    SDF body = polygon({{62, 0}, {20, 26}, {-34, 30}, {-52, 0}, {-34, -30}, {20, -26}}, 5);
    v.push_back(Sh(body, 2, 4, 5, .6f)); Mat ice = shipHull(0xb8d8f4, 0xffffff, 16); ice.alpha = .98f; ice.noise = .16f; v.push_back(L(body, ice));
    Mat facet = M(0xe8f6ff, 1.5f); facet.noise = 0; facet.spec = 0; facet.alpha = .5f;
    for (V2 p : {V2{20, 26}, V2{-34, 30}}) v.push_back(L(mirrorY(segment({p.x, p.y}, {6, 0}, .7f)), facet));
    v.push_back(L(mirrorY(segment({62, 0}, {6, 0}, .7f)), facet));
    Mat core = M(0xffffff, 8); core.emit = hex(0x8fd0ff); core.noise = 0;
    v.push_back(L(ellipse(8, 0, 20, 11), shipHull(0x1a4a7a, 0xa0d8ff, 8)));
    v.push_back(L(circle(10, 0, 6), core));
    Mat eng = M(0x2a4466, 5); eng.spec = .8f; v.push_back(L(mirrorY(segment({-44, 12}, {-58, 12}, 6)), eng));
    v.push_back(L(mirrorY(circle(-59, 12, 3.4f)), core));
    return v;
}
static std::vector<Layer> shipEmerald() {  // armoured hex-core cruiser with shield arc
    ShipPal P{0x1f6b4a, 0x2a8c5e, 0x0e2c20, 0xe0b040, 0x4dffb8, 0x0a3a2a, 0xe8ffd8, 0xffffff};
    std::vector<Layer> v; v.push_back(G(ellipse(-60, 0, 12, 20), 0x4dff90, 16, .9f));
    SDF body = smoothUni(ellipse(-4, 0, 58, 40), polygon({{70, 0}, {40, 18}, {40, -18}}, 4), 12);
    v.push_back(Sh(body, 2, 5, 6, .65f)); v.push_back(L(body, shipHull(0x1d6a48, 0x4dffb8, 16)));
    for (float r : {30.f, 41.f}) {  // armour plates
        SDF ring = sub(circle(-6, 0, r + 1.1f), circle(-6, 0, r - 1.1f));
        v.push_back(L(isect(ring, body), shipNeon(0xe0b040, 1.1f)));
        for (int q = 0; q < 8; q++) { float a = q * .785f + .2f; v.push_back(L(isect(segment({-6 + std::cos(a) * (r - 8), std::sin(a) * (r - 8)}, {-6 + std::cos(a) * (r + 1), std::sin(a) * (r + 1)}, .8f), body), shipHull(0x0e2c20, 0x4dffb8, 1.5f)));
    }
    }
    SDF hexS = polygon({{20, 0}, {10, 17}, {-10, 17}, {-20, 0}, {-10, -17}, {10, -17}}, 3);
    Mat gold = shipHull(0xc99a2e, 0xffe08a, 9); gold.spec = 1.2f; v.push_back(Sh(move(hexS, -6, 0), 1, 3, 4, .6f)); v.push_back(L(move(hexS, -6, 0), gold));
    Mat gem = M(0x1bd68a, 9); gem.emit = hex(0x19c47e); gem.spec = 1.6f; gem.shine = 60; gem.rim = hex(0xb8ffe0); gem.rimPow = 2; gem.noise = .03f;
    v.push_back(L(move(polygon({{12, 0}, {6, 10.5f}, {-6, 10.5f}, {-12, 0}, {-6, -10.5f}, {6, -10.5f}}, 2.5f), -6, 0), gem));
    Mat bolt = M(0xffe9a8, 2); bolt.emit = hex(0xffd060); bolt.noise = 0; bolt.spec = 0;
    for (int i = 0; i < 6; i++) { float a = i * 1.0472f + .3f; v.push_back(L(circle(-6 + std::cos(a) * 33, std::sin(a) * 33, 1.6f), bolt)); }
    v.push_back(L(mirrorY(segment({-40, 30}, {-52, 40}, 4)), shipHull(0x0e2c20, 0x4dffb8, 4)));
    Mat eng = M(0x161d2e, 5); v.push_back(L(mirrorY(segment({-50, 16}, {-62, 16}, 6)), eng));
    Mat core = M(0xe8ffd8, 4); core.emit = hex(0x7affc0); core.noise = 0; v.push_back(L(mirrorY(circle(-63, 16, 3.4f)), core));
    return v;
}
static std::vector<Layer> shipGolden() {  // gold angular striker with blue canopy
    ShipPal P{0xc99a2e, 0xffe08a, 0x6a4a10, 0xfff0b0, 0xffc860, 0x0e3a7a, 0xfff4c0, 0xffffff};
    std::vector<Layer> v; v.push_back(G(ellipse(-62, 0, 11, 16), 0xffb840, 17, .95f));
    SDF wing = mirrorY(polygon({{22, 10}, {-4, 66}, {-26, 72}, {-30, 40}, {-52, 66}, {-60, 58}, {-44, 12}}, 2));
    v.push_back(Sh(wing, 2, 4, 5, .55f)); v.push_back(L(wing, shipHull(0xd9a93a, 0xffe9a0, 9)));
    v.push_back(L(mirrorY(segment({20, 12}, {-6, 62}, 1.5f)), shipNeon(0xfff0b0)));
    SDF body = smoothUni(polygon({{72, 0}, {30, 14}, {-52, 15}, {-60, 0}, {-52, -15}, {30, -14}}, 6), ellipse(-26, 0, 30, 18), 8);
    v.push_back(Sh(body, 2, 4, 5, .6f)); v.push_back(L(body, shipHull(0xeac060, 0xffffff, 14)));
    v.push_back(L(mirrorY(segment({50, 6}, {-40, 13}, 1.2f)), shipNeon(0x8a5a10, 1.4f)));
    shipDetails(v, uni(body, wing), P, 12, 20, 7.8f, -54, 9, 72);
    v.push_back(shipNav(-6, 70, 0xff4d6d)); v.push_back(shipNav(-6, -70, 0x4dff88));
    return v;
}
static std::vector<Layer> shipInferno() {  // fire drake: jagged blade wings, glowing vents
    ShipPal P{0xb84a1a, 0xff9a3a, 0x2a0e06, 0xffd060, 0xff8a30, 0x4a1206, 0xffe8a0, 0xfff0c0};
    std::vector<Layer> v; v.push_back(G(ellipse(-58, 0, 16, 20), 0xff6a20, 22, 1.0f));
    SDF wing = mirrorY(polygon({{30, 8}, {6, 44}, {18, 74}, {-14, 56}, {-22, 82}, {-40, 46}, {-62, 70}, {-54, 14}}, 2));
    v.push_back(Sh(wing, 2, 4, 5, .55f)); v.push_back(L(wing, shipHull(0x8a2a0e, 0xff9a3a, 9)));
    v.push_back(L(mirrorY(segment({26, 10}, {-50, 62}, 1.6f)), shipNeon(0xffb040)));
    v.push_back(L(mirrorY(segment({6, 44}, {-14, 54}, 1.2f)), shipNeon(0xffd060, 1.6f)));
    SDF body = smoothUni(polygon({{70, 0}, {30, 16}, {-40, 18}, {-62, 0}, {-40, -18}, {30, -16}}, 6), ellipse(-20, 0, 36, 18), 8);
    v.push_back(Sh(body, 2, 4, 5, .6f)); v.push_back(L(body, shipHull(0x5a1a0a, 0xff8a30, 14)));
    Mat vent = M(0x2a0e06, 2); vent.emit = hex(0xff7a20); vent.noise = 0; vent.emitFromEdge = .0f; vent.spec = 0;
    for (float px : {-10.f, -26.f, -42.f}) v.push_back(L(mirrorY(segment({px, 7}, {px - 8, 7}, 1.7f)), vent));
    shipDetails(v, uni(body, wing), P, 20, 18, 6.6f, -56, 8, 70);
    return v;
}
static std::vector<Layer> shipSpectral() {  // pale manta: translucent wings with trailing streamers
    ShipPal P{0xc8c8f0, 0xe0e0ff, 0x4a4a78, 0xe0e0ff, 0xb0b0ff, 0x2a2a6a, 0xffffff, 0xffffff};
    std::vector<Layer> v; v.push_back(G(circle(-10, 0, 46), 0xb8b8ff, 22, .7f));
    SDF wing = mirrorY(polygon({{26, 8}, {-4, 40}, {-30, 78}, {-44, 60}, {-38, 30}, {-60, 22}, {-44, 8}}, 6));
    Mat wm = shipHull(0xb8b8f0, 0xffffff, 10); wm.alpha = .88f; wm.noise = .1f;
    v.push_back(Sh(wing, 2, 4, 5, .45f)); v.push_back(L(wing, wm));
    for (float k : {0.f, 1.f, 2.f}) v.push_back(L(mirrorY(segment({20 - k * 14, 10 + k * 3}, {-34 - k * 3, 62 - k * 10}, .9f)), shipNeon(0xffffff, 1.2f)));
    v.push_back(L(mirrorY(segment({-44, 14}, {-74, 30}, 1.4f)), shipNeon(0xc0c0ff)));  // streamers
    SDF body = smoothUni(ellipse(4, 0, 62, 15), circle(-42, 0, 13), 10);
    v.push_back(Sh(body, 2, 4, 5, .6f)); v.push_back(L(body, shipHull(0xd8d8f8, 0xffffff, 13)));
    shipDetails(v, uni(body, wing), P, 12, 22, 7.6f, -50, 8, 64);
    return v;
}
static std::vector<Layer> shipVoid() {  // purple vortex wing: dark hull wrapped by a spiral of violet light
    ShipPal P{0x3a2268, 0x6a42b8, 0x120a24, 0xc8a0ff, 0xa060ff, 0x14082a, 0xe8d0ff, 0xffffff};
    std::vector<Layer> v; v.push_back(G(circle(-10, 0, 44), 0x9050ff, 24, .9f));
    SDF wing = mirrorY(polygon({{24, 9}, {-8, 38}, {-30, 76}, {-40, 54}, {-58, 62}, {-54, 14}}, 4));
    v.push_back(Sh(wing, 2, 4, 5, .55f)); v.push_back(L(wing, shipHull(0x3a2268, 0xa060ff, 9)));
    v.push_back(L(mirrorY(segment({22, 11}, {-30, 70}, 1.6f)), shipNeon(0xb080ff)));
    SDF body = smoothUni(polygon({{72, 0}, {26, 15}, {-48, 17}, {-58, 0}, {-48, -17}, {26, -15}}, 7), ellipse(-24, 0, 30, 17), 8);
    v.push_back(Sh(body, 2, 4, 5, .6f)); v.push_back(L(body, shipHull(0x1e1040, 0xa060ff, 14)));
    Mat swirl = M(0x8a50ff, 2); swirl.emit = hex(0xa070ff); swirl.noise = 0; swirl.spec = 0;
    for (int i = 0; i < 18; i++) { float a = i * .22f, r = 4 + i * 1.5f; v.push_back(L(circle(-10 + std::cos(a * 2.3f) * r * .8f, std::sin(a * 2.3f) * r * .5f, 1.5f), swirl)); }
    shipDetails(v, uni(body, wing), P, 20, 16, 6.2f, -50, 8, 70);
    return v;
}
