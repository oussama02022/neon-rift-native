// Boss designs (included after designs_enemies.h). Canvas 256px, body radius ~80 (sprite is drawn at 1.55 x boss.r, so the body keeps its collision size).
// Each boss = a static body (boss_N) + a rotating ornament layer (bossorn_N) that the Renderer spins; the ornament is symmetric so any spin looks right.
static SDF fold(int n, SDF piece) {  // n-fold polar repetition of a piece drawn at angle 0 (one evaluation instead of n)
    float sec = 2 * PI_ / n;
    return [=](float x, float y) { float r = std::hypot(x, y), a = std::atan2(y, x); a = std::fmod(a + sec * .5f + 20 * PI_, sec) - sec * .5f; return piece(r * std::cos(a), r * std::sin(a)); };
}
static SDF band(float r0, float r1) { return [=](float x, float y) { return std::fabs(std::hypot(x, y) - (r0 + r1) * .5f) - (r1 - r0) * .5f; }; }
static SDF arcBand(float r0, float r1, float half) {  // arc centred on angle 0
    return [=](float x, float y) { float d = std::fabs(std::hypot(x, y) - (r0 + r1) * .5f) - (r1 - r0) * .5f; float a = std::fabs(std::atan2(y, x)); return std::max(d, (a - half) * (r0 + r1) * .5f); };
}
static SDF ngon(int n, float R, float round = 0, float rot0 = 0) {
    std::vector<V2> p; for (int i = 0; i < n; i++) { float a = rot0 + i * 2 * PI_ / n; p.push_back({std::cos(a) * R, std::sin(a) * R}); } return polygon(p, round);
}
static SDF starN(int n, float R, float r, float round = 1.5f, float rot0 = 0) {
    std::vector<V2> p; for (int i = 0; i < 2 * n; i++) { float a = rot0 + i * PI_ / n, q = (i & 1) ? r : R; p.push_back({std::cos(a) * q, std::sin(a) * q}); } return polygon(p, round);
}
static Mat dk(uint32_t c = 0x08060c) { Mat m = M(c, 2); m.noise = 0; m.spec = 0; return m; }
static void eye(std::vector<Layer>& v, float x, float y, float r, uint32_t col, float slitW = .28f) {
    v.push_back(G(circle(x, y, r), col, r * .6f, .8f));
    v.push_back(Sh(circle(x, y, r), 1.5f, 3.f, 4, .6f));
    v.push_back(L(circle(x, y, r), glowMat(0xfffaf0, col, r * .55f)));
    v.push_back(L(ellipse(x + r * .15f, y, r * slitW, r * .72f), dk(0x120408)));
}
static void orb(std::vector<Layer>& v, float x, float y, float r, uint32_t col, uint32_t hot) {
    v.push_back(G(circle(x, y, r), col, r * .8f, .85f));
    v.push_back(Sh(circle(x, y, r), 1.5f, 3.f, 4, .6f));
    v.push_back(L(circle(x, y, r), glowMat(hot, col, r * .7f)));
}
static void studs(std::vector<Layer>& v, std::vector<V2> pts, float r, uint32_t c) { for (V2 p : pts) v.push_back(L(circle(p.x, p.y, r), [&] { Mat m = M(c, r); m.spec = 1.1f; m.noise = 0; return m; }())); }
static void ringTrim(std::vector<Layer>& v, float r0, float r1, uint32_t c, uint32_t emit) { v.push_back(L(band(r0, r1), neonMat(c, emit, 1.6f))); }
static std::vector<Layer> bGlow(uint32_t col) { std::vector<Layer> v; v.push_back(G(circle(0, 0, 84), col, 22, .55f)); return v; }

// ---------- bodies ----------
static std::vector<Layer> boss0() {  // red octagon fortress
    auto v = bGlow(0xff3a5a);
    for (int i = 0; i < 4; i++) { float a = PI_ / 4 + i * PI_ / 2; v.push_back(L(rot(segment({60, 0}, {100, 0}, 6), a), hullMat(0x6a2a3a, 0xff9aa8, 5, .2f))); v.push_back(L(circle(std::cos(a) * 102, std::sin(a) * 102, 5), glowMat(0xffe0e0, 0xff4060, 4))); }
    SDF o = ngon(8, 86, 5, PI_ / 8); v.push_back(Sh(o, 3, 6, 8, .6f)); v.push_back(L(o, hullMat(0x9a2038, 0xff8090, 18, .9f)));
    ringTrim(v, 64, 68, 0x2a0810, 0xff3a5a); v.push_back(L(circle(0, 0, 62), hullMat(0x5a1424, 0xff6a80, 16, .6f)));
    for (int i = 0; i < 8; i++) panel(v, isect(rot(segment({62, 0}, {84, 0}, .9f), i * PI_ / 4), o));
    studs(v, {{-50, -50}, {50, -50}, {-50, 50}, {50, 50}}, 4, 0x2a0810);
    orb(v, 0, 0, 26, 0xffb030, 0xfff0c0); return v;
}
static std::vector<Layer> boss1() {  // red shield + yellow eye
    auto v = bGlow(0xff3a3a);
    SDF sh = polygon({{-70, -62}, {70, -62}, {82, 6}, {40, 64}, {0, 84}, {-40, 64}, {-82, 6}}, 14);
    v.push_back(Sh(sh, 3, 6, 8, .6f)); v.push_back(L(sh, hullMat(0xb02030, 0xff9090, 20, .8f)));
    v.push_back(L(sub(sh, [=](float x, float y) { return sh(x * 1.14f, y * 1.14f) / 1.14f + 0.f; }), neonMat(0x601018, 0xff3030, 2)));
    panel(v, isect(segment({0, -62}, {0, 84}, 1.0f), sh)); panel(v, isect(segment({-80, 0}, {80, 0}, 1.0f), sh));
    studs(v, {{-56, -46}, {56, -46}, {0, 66}}, 6, 0xffd060);
    eye(v, 0, 4, 28, 0xffcc20, .22f); return v;
}
static std::vector<Layer> boss2() {  // purple hexagon eye
    auto v = bGlow(0xb45cff);
    SDF h = ngon(6, 88, 6, 0); v.push_back(Sh(h, 3, 6, 8, .6f)); v.push_back(L(h, hullMat(0x6a34b0, 0xd0a0ff, 18, .8f)));
    SDF h2 = ngon(6, 66, 4, 0); v.push_back(L(h2, hullMat(0x3a1a70, 0xc080ff, 12, .5f)));
    for (int i = 0; i < 6; i++) panel(v, isect(rot(segment({66, 0}, {88, 0}, .9f), i * PI_ / 3), h));
    ringTrim(v, 50, 53, 0x20083a, 0xc060ff);
    eye(v, 0, 0, 40, 0xe070ff, .2f); return v;
}
static std::vector<Layer> boss3() {  // orange vault
    auto v = bGlow(0xff8a30);
    SDF b = polygon({{-76, -76}, {76, -76}, {76, 76}, {-76, 76}}, 12); v.push_back(Sh(b, 3, 6, 8, .6f)); v.push_back(L(b, hullMat(0xc87028, 0xffd090, 16, 1.f)));
    v.push_back(L(polygon({{-56, -56}, {56, -56}, {56, 56}, {-56, 56}}, 8), hullMat(0x7a3a14, 0xffa860, 12, .8f)));
    for (int s : {-1, 1}) { v.push_back(L(rect_(s * 66.f - 5, -22, 10, 44), dk(0x1a0c04))); }
    for (int i = 0; i < 4; i++) { float a = i * PI_ / 2; studs(v, {{std::cos(a + PI_ / 4) * 82, std::sin(a + PI_ / 4) * 82}}, 9, 0xe09040); }
    studs(v, {{-44, -44}, {44, -44}, {-44, 44}, {44, 44}}, 3.5f, 0x3a1a08);
    ringTrim(v, 30, 33, 0x2a1004, 0xff8a30); orb(v, 0, 0, 24, 0xff4a80, 0xffd0e0); return v;
}
static std::vector<Layer> boss4() {  // purple crown disc
    auto v = bGlow(0xa060ff);
    v.push_back(Sh(circle(0, 0, 84), 3, 6, 8, .6f)); v.push_back(L(circle(0, 0, 84), hullMat(0x7a40c8, 0xd8b0ff, 20, .8f)));
    ringTrim(v, 66, 70, 0x24103a, 0xb070ff); v.push_back(L(circle(0, 0, 64), hullMat(0x3a1c70, 0xb888ff, 14, .5f)));
    SDF crown = polygon({{-40, 26}, {-44, -18}, {-22, 2}, {0, -34}, {22, 2}, {44, -18}, {40, 26}}, 3);
    v.push_back(Sh(crown, 2, 4, 4, .6f)); Mat gold = hullMat(0xe8b830, 0xfff0a0, 8, .3f); gold.spec = 1.4f; v.push_back(L(crown, gold));
    v.push_back(L(rect_(-40, 18, 80, 10), hullMat(0xb88820, 0xfff0a0, 4)));
    for (V2 p : std::vector<V2>{{0, -34}, {-44, -18}, {44, -18}}) v.push_back(L(circle(p.x, p.y, 5), glowMat(0xffe8f8, 0xff40d0, 5)));
    orb(v, 0, 8, 7, 0xff3070, 0xffc0d0); return v;
}
static std::vector<Layer> boss5() {  // cyan station with satellites
    auto v = bGlow(0x35e0ff);
    for (int i = 0; i < 6; i++) { float a = i * PI_ / 3; v.push_back(L(rot(segment({60, 0}, {100, 0}, 5), a), hullMat(0x2a6a80, 0x9af0ff, 4, .2f)));
        v.push_back(L(circle(std::cos(a) * 108, std::sin(a) * 108, 11), hullMat(0x2a90b0, 0xb0f8ff, 9, .3f))); v.push_back(L(circle(std::cos(a) * 108, std::sin(a) * 108, 5), glowMat(0xeaffff, 0x35e8ff, 4))); }
    SDF d = ngon(12, 82, 5, PI_ / 12); v.push_back(Sh(d, 3, 6, 8, .6f)); v.push_back(L(d, hullMat(0x1d98b8, 0xa0f4ff, 18, .8f)));
    ringTrim(v, 52, 56, 0x08303c, 0x35e8ff); v.push_back(L(circle(0, 0, 50), hullMat(0x0e5a70, 0x70e8ff, 14, .5f)));
    for (int i = 0; i < 12; i++) panel(v, isect(rot(segment({56, 0}, {82, 0}, .8f), i * PI_ / 6), d));
    orb(v, 0, 0, 28, 0x35e8ff, 0xf0ffff); return v;
}
static std::vector<Layer> boss6() {  // sun
    auto v = bGlow(0xffa020);
    SDF s = starN(14, 100, 74, 3, 0); v.push_back(Sh(s, 3, 6, 8, .6f)); v.push_back(L(s, hullMat(0xd05a10, 0xffc060, 14, .6f)));
    v.push_back(L(circle(0, 0, 66), hullMat(0xf09020, 0xffe090, 22, .2f)));
    Mat lava = M(0xff6a10, 6); lava.emit = hex(0xff7a10); lava.noise = .3f; lava.spec = 0; v.push_back(L(circle(0, 0, 50), lava));
    ringTrim(v, 48, 52, 0x601a04, 0xffd060); orb(v, 0, 0, 28, 0xffd040, 0xfffff0); return v;
}
static std::vector<Layer> boss7() {  // snowflake
    auto v = bGlow(0x90e0ff);
    SDF arm = uni(segment({0, 0}, {104, 0}, 7), uni(segment({56, 0}, {84, -26}, 4.5f), segment({56, 0}, {84, 26}, 4.5f)));
    arm = uni(arm, uni(segment({82, 0}, {98, -14}, 3.5f), segment({82, 0}, {98, 14}, 3.5f)));
    SDF fl = fold(6, arm); Mat ice = hullMat(0xb8e4ff, 0xf0ffff, 6, .2f); ice.spec = 1.4f; ice.shine = 50;
    v.push_back(Sh(fl, 2, 4, 5, .55f)); v.push_back(L(fl, ice));
    v.push_back(L(ngon(6, 44, 4, 0), hullMat(0x70b0e0, 0xe0f8ff, 12, .3f)));
    v.push_back(L(ngon(6, 30, 3, 0), [] { Mat m = glowMat(0xe8f8ff, 0x80d0ff, 9); return m; }()));
    orb(v, 0, 0, 12, 0x90e0ff, 0xffffff); return v;
}
static std::vector<Layer> boss8() {  // gold cross-plate
    auto v = bGlow(0xffd040);
    SDF c = uni(rect_(-92, -26, 184, 52), rect_(-26, -92, 52, 184)); c = smoothUni(c, circle(0, 0, 58), 14);
    v.push_back(Sh(c, 3, 6, 8, .6f)); v.push_back(L(c, hullMat(0xb89020, 0xfff0a0, 16, .9f)));
    for (int i = 0; i < 4; i++) { float a = PI_ / 4 + i * PI_ / 2; v.push_back(L(polygon({{60, -16}, {104, -16}, {104, 16}, {60, 16}}, 4), hullMat(0xd8b040, 0xfff4b0, 10, .5f))); (void)a; }
    v.push_back(L(circle(0, 0, 52), hullMat(0x8a6a14, 0xffe080, 14, .6f)));
    ringTrim(v, 34, 37, 0x2a1e04, 0xffd040); orb(v, 0, 0, 24, 0xff8060, 0xfff0e0); return v;
}
static std::vector<Layer> boss9() {  // green hydra
    auto v = bGlow(0x30ff90);
    v.push_back(Sh(circle(0, 0, 84), 3, 6, 8, .6f)); v.push_back(L(circle(0, 0, 84), hullMat(0x1a7a4a, 0x90ffc0, 18, .6f)));
    Mat cell = hullMat(0x2ab870, 0xc0ffe0, 6, .1f);
    for (int i = 0; i < 12; i++) { float a = i * PI_ / 6; v.push_back(L(circle(std::cos(a) * 66, std::sin(a) * 66, 11), cell)); }
    for (int i = 0; i < 6; i++) { float a = PI_ / 6 + i * PI_ / 3; v.push_back(L(circle(std::cos(a) * 42, std::sin(a) * 42, 10), cell)); }
    eye(v, 0, 0, 30, 0x40ffa0, .22f); return v;
}
static std::vector<Layer> boss10() {  // crystal
    auto v = bGlow(0xc8a0ff);
    SDF s = starN(7, 98, 52, 2, -PI_ / 2); v.push_back(Sh(s, 3, 6, 8, .6f));
    Mat cry = hullMat(0xa888e8, 0xf0e0ff, 16, .1f); cry.spec = 1.5f; cry.shine = 46; v.push_back(L(s, cry));
    for (int i = 0; i < 7; i++) panel(v, isect(rot(segment({0, 0}, {96, 0}, .9f), -PI_ / 2 + i * 2 * PI_ / 7), s));
    v.push_back(L(ngon(7, 40, 3, -PI_ / 2), hullMat(0x6a48b8, 0xe0d0ff, 12, .2f)));
    orb(v, 0, 0, 18, 0xe8d0ff, 0xffffff); return v;
}
static std::vector<Layer> boss11() {  // lava rock
    auto v = bGlow(0xff6a10);
    std::vector<V2> p; for (int i = 0; i < 18; i++) { float a = i * 2 * PI_ / 18, r = 82 + 10 * std::sin(i * 2.3f) + 6 * std::sin(i * 5.1f); p.push_back({std::cos(a) * r, std::sin(a) * r}); }
    SDF rock = polygon(p, 5); Mat rm = hullMat(0x3a2418, 0xff8a40, 18, .2f); rm.noise = .35f; rm.spec = .3f;
    v.push_back(Sh(rock, 3, 6, 8, .6f)); v.push_back(L(rock, rm));
    Mat crack = M(0xffc060, 2); crack.emit = hex(0xff6a10); crack.noise = 0; crack.spec = 0;
    SDF cr = uni(uni(segment({0, 0}, {-40, -54}, 2.6f), segment({-40, -54}, {-30, -80}, 2.f)), uni(uni(segment({0, 0}, {56, -34}, 2.6f), segment({56, -34}, {80, -30}, 2.f)),
         uni(uni(segment({0, 0}, {30, 60}, 2.6f), segment({30, 60}, {18, 84}, 2.f)), uni(segment({0, 0}, {-64, 26}, 2.6f), segment({-64, 26}, {-82, 40}, 2.f)))));
    v.push_back(L(isect(cr, rock), crack));
    orb(v, 0, 0, 24, 0xff8a20, 0xfff0c0); return v;
}
static std::vector<Layer> boss12() {  // storm orb
    auto v = bGlow(0xa0e0ff);
    v.push_back(Sh(circle(0, 0, 84), 3, 6, 8, .6f)); Mat g = hullMat(0x4a6a9a, 0xb0d8ff, 28, .1f); g.spec = 1.3f; g.shine = 36; g.emit = hex(0x102848); v.push_back(L(circle(0, 0, 84), g));
    Mat arc = M(0xc0e0ff, 2); arc.noise = 0; arc.emit = hex(0x80c0ff); arc.spec = 0;
    for (int i = 0; i < 6; i++) { float a = i * PI_ / 3; v.push_back(L(isect(rot(arcBand(36, 40, .9f), a), circle(0, 0, 82)), arc)); v.push_back(L(isect(rot(arcBand(58, 62, .7f), a + .5f), circle(0, 0, 82)), arc)); }
    orb(v, 0, 0, 22, 0xf0f8ff, 0xffffff); return v;
}
static std::vector<Layer> boss13() {  // purple octagon w/ core
    auto v = bGlow(0xb050ff);
    SDF o = ngon(8, 88, 4, PI_ / 8); v.push_back(Sh(o, 3, 6, 8, .6f)); v.push_back(L(o, hullMat(0x5a2a98, 0xc890ff, 18, .8f)));
    SDF o2 = ngon(8, 58, 3, PI_ / 8); v.push_back(L(o2, hullMat(0x7a40c8, 0xe0b8ff, 14, .5f)));
    for (int i = 0; i < 8; i++) panel(v, isect(rot(segment({58, 0}, {88, 0}, .9f), i * PI_ / 4 + PI_ / 8), o));
    ringTrim(v, 36, 39, 0x1a0830, 0xc060ff); orb(v, 0, 0, 24, 0xff80ff, 0xfff0ff); return v;
}
static std::vector<Layer> boss14() {  // magenta spiked orb
    auto v = bGlow(0xff40d0);
    SDF sp = fold(16, polygon({{70, -9}, {104, 0}, {70, 9}}, 2)); Mat sm = hullMat(0x8a1a70, 0xff90e8, 5); v.push_back(L(sp, sm));
    v.push_back(Sh(circle(0, 0, 76), 3, 6, 8, .6f)); v.push_back(L(circle(0, 0, 76), hullMat(0xb02a90, 0xffa0f0, 22, .6f)));
    ringTrim(v, 52, 56, 0x300828, 0xff50e0); v.push_back(L(circle(0, 0, 50), hullMat(0x6a1058, 0xff70e0, 14, .4f)));
    orb(v, 0, 0, 30, 0xff40d0, 0xffe0fa); return v;
}
static std::vector<Layer> boss15() {  // toothed maw
    auto v = bGlow(0x20e0a0);
    v.push_back(Sh(circle(0, 0, 84), 3, 6, 8, .6f)); v.push_back(L(circle(0, 0, 84), hullMat(0x108a68, 0x70ffd0, 18, .7f)));
    v.push_back(L(circle(0, 0, 62), dk(0x021a14)));
    Mat tooth = hullMat(0xe8f0e0, 0xffffff, 5, .1f); tooth.spec = 1.3f;
    SDF teeth = fold(14, polygon({{62, -8}, {32, 0}, {62, 8}}, 1.5f)); v.push_back(L(teeth, tooth));
    SDF teeth2 = fold(10, rot(polygon({{40, -7}, {20, 0}, {40, 7}}, 1.5f), 0)); v.push_back(L(teeth2, tooth));
    v.push_back(G(circle(0, 0, 14), 0x30ff90, 14, .9f)); v.push_back(L(circle(0, 0, 9), glowMat(0x90ffc0, 0x30ff90, 8)));
    return v;
}
static std::vector<Layer> boss16() {  // clock
    auto v = bGlow(0xffd060);
    v.push_back(Sh(circle(0, 0, 84), 3, 6, 8, .6f)); Mat br = hullMat(0xc8a030, 0xfff0a0, 14, .5f); br.spec = 1.3f; v.push_back(L(circle(0, 0, 84), br));
    v.push_back(L(circle(0, 0, 70), hullMat(0x0e1430, 0x8090c0, 10, 0)));
    Mat tick = M(0xffe090, 1.5f); tick.noise = 0; tick.emit = hex(0xffc040);
    v.push_back(L(fold(12, rect_(56, -2.5f, 11, 5)), tick));
    v.push_back(L(segment({0, 0}, {-30, -40}, 3.5f), hullMat(0xe8c050, 0xfff4b0, 3))); v.push_back(L(segment({0, 0}, {44, 14}, 2.5f), hullMat(0xe8c050, 0xfff4b0, 3)));
    orb(v, 0, 0, 9, 0xffc040, 0xffffff); return v;
}
static std::vector<Layer> boss17() {  // ember eye
    auto v = bGlow(0xff8a30);
    v.push_back(Sh(circle(0, 0, 84), 3, 6, 8, .6f)); Mat d = hullMat(0x5a3018, 0xff9a50, 22, .5f); d.noise = .25f; v.push_back(L(circle(0, 0, 84), d));
    ringTrim(v, 64, 68, 0x200c04, 0xff7a20);
    eye(v, 0, 0, 52, 0xff8a20, .16f); return v;
}
static std::vector<Layer> boss18() {  // black hole
    auto v = bGlow(0xff9a30);
    Mat acc = M(0xff9a30, 8); acc.emit = hex(0xffa030); acc.noise = .25f; acc.spec = 0; acc.emitFromEdge = 0;
    v.push_back(L(band(56, 90), acc));
    v.push_back(Sh(circle(0, 0, 58), 0, 0, 10, .9f)); v.push_back(L(circle(0, 0, 56), dk(0x000000)));
    v.push_back(L(band(54, 58), neonMat(0xffe0a0, 0xffc060, 1.5f))); return v;
}
static std::vector<Layer> boss19() {  // silver diamond eye (final)
    auto v = bGlow(0xe0e8ff);
    SDF d = polygon({{0, -96}, {70, 0}, {0, 96}, {-70, 0}}, 6); v.push_back(Sh(d, 3, 6, 8, .6f));
    Mat s = hullMat(0xc0c8d8, 0xffffff, 20, .6f); s.spec = 1.4f; s.shine = 40; v.push_back(L(d, s));
    panel(v, isect(segment({0, -96}, {0, 96}, 1.0f), d)); panel(v, isect(segment({-70, 0}, {70, 0}, 1.0f), d));
    v.push_back(L(sub(d, [=](float x, float y) { return d(x * 1.2f, y * 1.2f) / 1.2f; }), neonMat(0x606878, 0xa0b0ff, 2)));
    eye(v, 0, 0, 30, 0x90a8ff, .2f); return v;
}

// ---------- spinning ornaments (outside / around the body) ----------
static Mat ornM(uint32_t base, uint32_t emit, float bevel = 3) { Mat m = hullMat(base, emit, bevel, .1f); m.emit = hex(emit); m.emitFromEdge = .6f; return m; }
static std::vector<Layer> ornRing(uint32_t col, int n, float r0, float r1, float half, bool beads) {
    std::vector<Layer> v; v.push_back(L(fold(n, arcBand(r0, r1, half)), ornM(col, col)));
    if (beads) v.push_back(L(fold(n, circle((r0 + r1) * .5f, 0, 5)), glowMat(0xffffff, col, 4)));
    return v;
}
static std::vector<Layer> ornSpikes(uint32_t col, int n, float r0, float r1, float w) { std::vector<Layer> v; v.push_back(L(fold(n, polygon({{r0, -w}, {r1, 0}, {r0, w}}, 1.5f)), ornM(col, col, 4))); return v; }
static std::vector<Layer> ornDiamonds(uint32_t col, int n, float r, float s) { std::vector<Layer> v; v.push_back(L(fold(n, polygon({{r - s, 0}, {r, -s * .6f}, {r + s, 0}, {r, s * .6f}}, 1)), ornM(col, col, 3))); return v; }
static std::vector<Layer> orn(int i) {
    static const uint32_t C[20] = {0xff4060, 0xffc040, 0xb060ff, 0xff9040, 0xc080ff, 0x60f0ff, 0xffa030, 0xb0e8ff, 0xffd040, 0x40ff90,
                                   0xe0c0ff, 0xff9030, 0xc0e8ff, 0xc070ff, 0xff60e0, 0xff4060, 0xffd060, 0xffa050, 0xffa040, 0xe0e8ff};
    uint32_t c = C[i];
    switch (i) {
        case 0: return ornRing(c, 4, 108, 113, .62f, true);
        case 1: { std::vector<Layer> v; v.push_back(L(fold(3, polygon({{92, -8}, {128, -4}, {104, 22}, {92, 10}}, 1.5f)), ornM(0xc02838, c, 4))); return v; }
        case 2: return ornRing(c, 2, 106, 111, 1.0f, true);
        case 3: { std::vector<Layer> v; v.push_back(L(fold(4, rot(polygon({{96, -22}, {112, -22}, {112, 22}, {96, 22}}, 3), 0)), ornM(0xb06a30, c, 5))); return v; }
        case 4: { auto v = ornSpikes(c, 12, 100, 122, 6); v.push_back(L(fold(12, circle(108, 0, 3.5f)), glowMat(0xfff0c0, 0xffd040, 3))); return v; }
        case 5: { std::vector<Layer> v; SDF z = [=](float x, float y) { float r = std::hypot(x, y), a = std::atan2(y, x); float rr = 110 + 6 * std::sin(a * 11) + 3 * std::sin(a * 23); return std::fabs(r - rr) - 2.2f; }; v.push_back(L(z, neonMat(0xd0ffff, 0x60f0ff, 1.8f))); return v; }
        case 6: { std::vector<Layer> v; v.push_back(L(fold(10, polygon({{92, 0}, {108, -10}, {124, -6}, {112, 2}}, 2)), ornM(0xe07010, c, 4))); return v; }
        case 7: return ornDiamonds(c, 10, 112, 13);
        case 8: return ornRing(c, 10, 108, 112, .22f, false);
        case 9: { std::vector<Layer> v; v.push_back(L(fold(5, segment({90, 0}, {118, 14}, 5)), ornM(0x20a060, c, 4))); v.push_back(L(fold(5, circle(120, 16, 6)), glowMat(0xd0ffe0, c, 5))); return v; }
        case 10: return ornDiamonds(c, 8, 112, 15);
        case 11: { std::vector<Layer> v; v.push_back(L(fold(5, ngon(5, 8, 1.5f)), [] { return M(0x000000); }())); v.clear(); v.push_back(L(fold(5, [=](float x, float y) { return ngon(5, 15, 2.f)(x - 110, y); }), ornM(0x6a4020, c, 5))); return v; }
        case 12: { auto v = ornRing(c, 3, 104, 108, .8f, false); v.push_back(L(fold(3, circle(106, 0, 6)), glowMat(0xffffff, 0x80c0ff, 5))); return v; }
        case 13: return ornSpikes(c, 8, 98, 124, 7);
        case 14: { std::vector<Layer> v; v.push_back(L(fold(10, [=](float x, float y) { return starN(4, 8, 3, 1, 0)(x - 112, y); }), glowMat(0xffd0f8, c, 4))); return v; }
        case 15: { std::vector<Layer> v; v.push_back(L(fold(9, polygon({{96, -10}, {124, 0}, {98, 4}}, 2)), ornM(0x901828, c, 4))); return v; }
        case 16: { std::vector<Layer> v; SDF gear = [=](float x, float y) { float r = std::hypot(x, y), a = std::atan2(y, x); float tooth = std::sin(a * 16) > 0 ? 7.f : 0.f; return std::fabs(r - 104) - 4 - tooth * .5f + (tooth > 0 ? 0 : 0); }; v.push_back(L(gear, ornM(0xb89830, c, 4))); return v; }
        case 17: { auto v = ornSpikes(c, 24, 104, 122, 2.2f); return v; }
        case 18: { std::vector<Layer> v; for (float k : {0.f, 1.2f}) v.push_back(L(rot([](float x, float y) { return std::fabs(std::hypot(x / 118.f, y / 44.f) - 1.f) * 44.f - 1.8f; }, k), neonMat(0xffe0a0, 0xffa030, 1.6f))); return v; }
        default: return ornDiamonds(c, 12, 114, 10);
    }
}
