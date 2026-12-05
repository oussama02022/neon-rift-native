// Enemy designs (included by spritegen.cpp after designs.h). Same conventions: pixels from centre, +x = facing, y down.
// Index = sprite cell enemy_N (CHASER..DASHER). Sizes are auto-fitted by fitLayers() so collision radius r stays as in Data.h.
static const float PI_ = 3.14159265f;
static SDF rect_(float x0, float y0, float w, float h) { return polygon({{x0, y0}, {x0 + w, y0}, {x0 + w, y0 + h}, {x0, y0 + h}}, 1.5f); }
static Mat hullMat(uint32_t base, uint32_t rim, float bevel = 8, float scratch = .5f) {
    Mat m = M(base, bevel); m.spec = .9f; m.shine = 34; m.rim = hex(rim); m.rimPow = 2.3f; m.scratch = scratch; return m;
}
static Mat neonMat(uint32_t base, uint32_t emit, float bevel = 2) { Mat m = M(base, bevel); m.emit = hex(emit); m.noise = 0; m.spec = .3f; return m; }
static Mat glowMat(uint32_t base, uint32_t emit, float bevel = 6) { Mat m = M(base, bevel); m.emit = hex(emit); m.spec = 1.4f; m.shine = 50; m.noise = 0; m.grad = 0; return m; }
static void panel(std::vector<Layer>& v, SDF s) {
    Mat line = M(0x10141f, 1.4f); line.noise = 0; line.spec = 0;
    Mat hi = M(0xd0e0f0, 1.1f); hi.noise = 0; hi.alpha = .5f; hi.spec = 0;
    v.push_back(L(s, line)); v.push_back(L(move(s, 1.1f, 1.1f), hi));
}

static std::vector<Layer> eSpeeder() {  // green dart interceptor
    std::vector<Layer> v; v.push_back(G(ellipse(-40, 0, 16, 9), 0x4dffb8, 14, .9f));
    Mat wingM = hullMat(0x1d6b52, 0x4dffb8, 6); Mat bodyM = hullMat(0x3fae8c, 0x9affd8, 12);
    SDF wing = mirrorY(polygon({{10, 6}, {-30, 52}, {-46, 52}, {-30, 8}}, 2));
    v.push_back(L(wing, wingM));
    v.push_back(L(mirrorY(segment({6, 10}, {-34, 48}, 1.3f)), neonMat(0x9affd8, 0x4dffb8)));
    SDF body = polygon({{72, 0}, {20, 9}, {-44, 10}, {-50, 0}, {-44, -10}, {20, -9}}, 6);
    v.push_back(Sh(body, 2, 4, 4, .6f)); v.push_back(L(body, bodyM));
    panel(v, isect(mirrorY(segment({-10, 0}, {-14, 10}, .9f)), body));
    v.push_back(L(ellipse(22, 0, 16, 5), [] { Mat g = glowMat(0x06302a, 0x0a5040, 8); g.rim = hex(0x9affd8); return g; }()));
    v.push_back(L(mirrorY(circle(-48, 5, 3.2f)), glowMat(0xeafff6, 0x9affe0, 3)));
    return v;
}
static std::vector<Layer> eSwarm() {  // cyan beetle
    std::vector<Layer> v; v.push_back(G(ellipse(0, 0, 40, 28), 0x52f2ff, 14, .5f));
    Mat leg = hullMat(0x0e5f6e, 0x52f2ff, 3, .2f);
    for (float lx : {20.f, 2.f, -16.f}) { v.push_back(L(mirrorY(segment({lx, 14}, {lx + 8, 42}, 2.2f)), leg)); v.push_back(L(mirrorY(segment({lx + 8, 42}, {lx - 4, 54}, 1.8f)), leg)); }
    Mat shell = hullMat(0x1fa3b8, 0x9afaff, 14); shell.scratch = .7f;
    SDF abd = ellipse(-8, 0, 40, 28), head = circle(34, 0, 16);
    v.push_back(Sh(abd, 2, 4, 4, .6f)); v.push_back(L(head, hullMat(0x178598, 0x9afaff, 8)));
    v.push_back(L(abd, shell));
    panel(v, segment({-46, 0}, {28, 0}, 1.0f));
    v.push_back(L(mirrorY(segment({-10, 0}, {-14, 26}, .9f)), [] { Mat m = M(0x0b3a44, 1.2f); m.noise = 0; return m; }()));
    for (float s : {-1.f, 1.f}) { v.push_back(L(circle(40, s * 8.f, 5), glowMat(0xeaffff, 0x6af0ff, 5))); v.push_back(L(circle(41.5f, s * 8.f, 2), [] { Mat m = M(0x001820, 1); m.noise = 0; return m; }())); }
    for (float s : {-1.f, 1.f}) v.push_back(L(segment({46, s * 4.f}, {62, s * 12.f}, 1.6f), leg));
    return v;
}
static std::vector<Layer> eSplitter() {  // gold dividing cell
    std::vector<Layer> v; v.push_back(G(circle(0, 0, 54), 0xffd166, 16, .5f));
    SDF lobes = smoothUni(circle(0, -26, 34), circle(0, 26, 34), 14);
    Mat memb = hullMat(0xa8731c, 0xffe6a0, 18, .2f); memb.noise = .2f; memb.spec = 1.2f; memb.shine = 22;
    v.push_back(Sh(lobes, 2, 4, 6, .6f)); v.push_back(L(lobes, memb));
    Mat seam = M(0x2a1a06, 2); seam.noise = 0; seam.emit = hex(0xffb030); seam.emitFromEdge = .7f;
    v.push_back(L(isect(segment({0, -60}, {0, 60}, 1.8f), lobes), seam));
    for (float s : {-1.f, 1.f}) { v.push_back(L(circle(8, s * 26.f, 15), hullMat(0xe8b84a, 0xfff0c0, 10, .1f))); v.push_back(L(circle(10, s * 26.f, 8), glowMat(0xfff8e0, 0xffd166, 8))); v.push_back(L(circle(12, s * 26.f, 3), [] { Mat m = M(0x2a1800, 1); m.noise = 0; return m; }())); }
    Mat spike = hullMat(0x6a4510, 0xffd166, 3);
    for (float a : {0.f, PI_}) v.push_back(L(rot(polygon({{34, -5}, {52, 0}, {34, 5}}, 1.5f), a), spike));
    return v;
}
static std::vector<Layer> eBerserker() {  // orange blade-fighter
    std::vector<Layer> v; v.push_back(G(circle(0, 0, 46), 0xff7a0d, 16, .5f));
    Mat blade = hullMat(0xb8c0cc, 0xffd0a0, 4); blade.spec = 1.4f; blade.shine = 50; blade.scratch = .3f;
    v.push_back(L(mirrorY(polygon({{66, 24}, {20, 30}, {30, 40}, {70, 36}}, 1.5f)), blade));
    v.push_back(L(mirrorY(polygon({{44, 0}, {80, 8}, {40, 14}}, 1.5f)), blade));
    SDF body = polygon({{52, 0}, {20, 28}, {-30, 34}, {-46, 14}, {-46, -14}, {-30, -34}, {20, -28}}, 8);
    v.push_back(Sh(body, 2, 4, 5, .6f)); v.push_back(L(body, hullMat(0x8a3a08, 0xffa050, 12, .8f)));
    panel(v, isect(mirrorY(segment({-14, 0}, {-18, 32}, .9f)), body)); panel(v, isect(mirrorY(segment({14, 0}, {12, 28}, .9f)), body));
    Mat slit = neonMat(0xffe0a0, 0xff3010, 2);
    v.push_back(L(mirrorY(segment({24, 6}, {38, 2}, 2.2f)), slit));
    v.push_back(L(mirrorY(segment({-20, 22}, {-36, 12}, 1.4f)), slit));
    v.push_back(L(mirrorY(circle(-48, 9, 4)), glowMat(0xfff0d0, 0xff8a30, 4)));
    return v;
}
static std::vector<Layer> eSniper() {  // red-pink long-barrel marksman
    std::vector<Layer> v; v.push_back(G(circle(-10, 0, 34), 0xff4d6e, 16, .45f));
    SDF barrel = segment({10, 0}, {96, 0}, 6);
    Mat bm = hullMat(0x3a3a46, 0xff9ab0, 4, .2f); bm.spec = 1.4f; bm.shine = 44;
    v.push_back(Sh(barrel, 2, 3, 3, .55f)); v.push_back(L(barrel, bm));
    v.push_back(L(segment({84, 0}, {98, 0}, 9), hullMat(0x22222a, 0xff9ab0, 4)));
    SDF body = smoothUni(ellipse(-8, 0, 36, 22), circle(14, 0, 16), 8);
    v.push_back(L(mirrorY(polygon({{-24, 14}, {-52, 40}, {-60, 34}, {-40, 8}}, 2)), hullMat(0x7a1a2e, 0xff4d6e, 5)));
    v.push_back(Sh(body, 2, 4, 5, .6f)); v.push_back(L(body, hullMat(0xb02848, 0xffa0b8, 11, .6f)));
    panel(v, isect(mirrorY(segment({-20, 0}, {-24, 22}, .9f)), body));
    v.push_back(L(sub(circle(-4, 0, 14), circle(-4, 0, 10.5f)), neonMat(0x2a0a12, 0xff4d6e, 2)));
    v.push_back(L(circle(-4, 0, 10), glowMat(0xffe8ee, 0xff4d6e, 8)));
    v.push_back(L(circle(-3, 0, 4), [] { Mat m = M(0x200008, 2); m.noise = 0; return m; }()));
    v.push_back(L(rect_(34, -11, 16, 5), hullMat(0x2a2a34, 0xff9ab0, 3)));  // scope
    return v;
}
static std::vector<Layer> eOrbiter() {  // violet core with a tilted ring + orbs
    std::vector<Layer> v; v.push_back(G(circle(0, 0, 52), 0x996bff, 18, .55f));
    SDF ring = rot([](float x, float y) { return std::max(std::fabs(std::hypot(x / 62.f, y / 22.f) - 1.f) * 22.f - 3.5f, -1000.f); }, .0f);
    Mat rm = hullMat(0x4a2e9a, 0xc8b0ff, 4, .5f); rm.emit = hex(0x6a40ff); rm.emitFromEdge = .5f;
    SDF back = isect(ring, [](float, float y) { return y; }); SDF front = isect(ring, [](float, float y) { return -y; });
    v.push_back(L(back, rm));
    Mat core = hullMat(0x6a48d8, 0xd8c8ff, 20, .2f); core.spec = 1.3f; core.shine = 30;
    v.push_back(Sh(circle(0, 0, 30), 2, 5, 6, .6f)); v.push_back(L(circle(0, 0, 30), core));
    v.push_back(L(circle(6, 0, 13), glowMat(0xf2eaff, 0xa080ff, 9)));
    v.push_back(L(ellipse(10, 0, 4, 9), [] { Mat m = M(0x120628, 2); m.noise = 0; return m; }()));
    v.push_back(L(front, rm));
    for (float a : {0.5f, 2.6f, 4.5f}) v.push_back(L(circle(std::cos(a) * 62.f, std::sin(a) * 22.f, 6), glowMat(0xe8e0ff, 0xa080ff, 5)));
    return v;
}
static std::vector<Layer> eHealer() {  // mint medic drone
    std::vector<Layer> v; v.push_back(G(circle(0, 0, 50), 0x7dffb0, 16, .5f));
    Mat pod = hullMat(0x2a8a58, 0xb0ffd0, 6, .3f);
    for (int i = 0; i < 4; i++) { float a = i * PI_ / 2 + PI_ / 4; v.push_back(L(segment({std::cos(a) * 30.f, std::sin(a) * 30.f}, {std::cos(a) * 50.f, std::sin(a) * 50.f}, 3.5f), pod)); v.push_back(L(circle(std::cos(a) * 54.f, std::sin(a) * 54.f, 8), pod)); v.push_back(L(circle(std::cos(a) * 54.f, std::sin(a) * 54.f, 3.5f), glowMat(0xeafff2, 0x7dffb0, 3))); }
    Mat shell = hullMat(0xd8f0e4, 0x7dffb0, 16, .2f); shell.spec = 1.1f;
    v.push_back(Sh(circle(0, 0, 40), 2, 4, 6, .6f)); v.push_back(L(circle(0, 0, 40), shell));
    v.push_back(L(sub(circle(0, 0, 40), circle(0, 0, 36)), neonMat(0x2a6a4a, 0x7dffb0, 2)));
    Mat cross = glowMat(0x2ad878, 0x20e070, 4); cross.alpha = 1;
    v.push_back(L(polygon({{-6, -24}, {6, -24}, {6, -6}, {24, -6}, {24, 6}, {6, 6}, {6, 24}, {-6, 24}, {-6, 6}, {-24, 6}, {-24, -6}, {-6, -6}}, 2), cross));
    return v;
}
static std::vector<Layer> eGhost() {  // pale translucent wraith
    std::vector<Layer> v; v.push_back(G(circle(0, 0, 50), 0xdfe8ff, 20, .5f));
    SDF tail = [](float x, float y) { float w = 30.f * (1 - smooth(-30.f, -76.f, x) * .85f) + std::sin(x * .22f) * 3.f; float d = std::fabs(y) - w; return std::max(std::max(d, x - 10.f), -84.f - x); };
    Mat mist = hullMat(0x9aa8d0, 0xf0f4ff, 16, 0); mist.alpha = .75f; mist.noise = .3f; mist.rimPow = 1.6f; mist.rim = hex(0xdfe8ff);
    SDF head = smoothUni(circle(8, 0, 32), tail, 18);
    v.push_back(L(head, mist));
    Mat core = hullMat(0xf4f6ff, 0xffffff, 18, 0); core.alpha = .9f; core.noise = .1f;
    v.push_back(L(circle(10, 0, 26), core));
    Mat hole = M(0x05060f, 3); hole.noise = 0; hole.spec = 0;
    for (float s : {-1.f, 1.f}) { v.push_back(L(ellipse(20, s * 11.f, 6, 9), hole)); v.push_back(L(circle(21, s * 11.f, 2.2f), glowMat(0xffffff, 0xa0c0ff, 2))); }
    v.push_back(L(ellipse(30, 0, 3, 5), hole));
    return v;
}
static std::vector<Layer> eElite() {  // magenta ornate guardian
    std::vector<Layer> v; v.push_back(G(circle(0, 0, 56), 0xff00ff, 18, .55f));
    Mat blade = hullMat(0xc0a8d0, 0xffb0ff, 4); blade.spec = 1.4f;
    for (int i = 0; i < 6; i++) { float a = i * PI_ / 3; v.push_back(L(rot(polygon({{38, -7}, {74, 0}, {38, 7}}, 1.5f), a), blade)); }
    std::vector<V2> pts; for (int i = 0; i < 10; i++) { float a = i * PI_ / 5, r = (i % 2) ? 36.f : 48.f; pts.push_back({std::cos(a) * r, std::sin(a) * r}); }
    Mat armor = hullMat(0x7a1a8a, 0xff80ff, 14, .7f);
    v.push_back(Sh(polygon(pts, 4), 2, 5, 6, .6f)); v.push_back(L(polygon(pts, 4), armor));
    v.push_back(L(sub(circle(0, 0, 33), circle(0, 0, 30)), neonMat(0x2a0a30, 0xff40ff, 2)));
    v.push_back(L(circle(0, 0, 30), hullMat(0x4a0e58, 0xff80ff, 12, .4f)));
    Mat gem = glowMat(0xffd0ff, 0xff20ff, 11); gem.spec = 1.6f;
    v.push_back(L(circle(4, 0, 15), gem));
    v.push_back(L(ellipse(8, 0, 4, 9), [] { Mat m = M(0x1a0020, 2); m.noise = 0; return m; }()));
    return v;
}
static std::vector<Layer> eDasher() {  // pink arrowhead
    std::vector<Layer> v; v.push_back(G(ellipse(-36, 0, 28, 12), 0xff6ec7, 14, .8f));
    for (float k : {1.f, 2.f}) v.push_back(L(mirrorY(polygon({{-30 - k * 10, 6}, {-50 - k * 10, 30}, {-56 - k * 10, 28}, {-44 - k * 10, 4}}, 1.5f)), [&] { Mat m = hullMat(0x8a2a68, 0xff9ee0, 4); m.alpha = 1.f - .25f * k; return m; }()));
    SDF body = polygon({{70, 0}, {-8, 34}, {-40, 22}, {-30, 0}, {-40, -22}, {-8, -34}}, 5);
    v.push_back(Sh(body, 2, 4, 5, .6f)); v.push_back(L(body, hullMat(0xc23a96, 0xffa0e0, 12, .6f)));
    panel(v, isect(mirrorY(segment({0, 0}, {-10, 30}, .9f)), body));
    v.push_back(L(mirrorY(segment({60, 3}, {-6, 28}, 1.4f)), neonMat(0xffc0ee, 0xff6ec7)));
    v.push_back(L(ellipse(10, 0, 20, 7), [] { Mat g = glowMat(0x3a0a2c, 0x701050, 7); g.rim = hex(0xffa0e0); g.grad = .5f; return g; }()));
    v.push_back(L(mirrorY(circle(-40, 9, 4)), glowMat(0xffe8f8, 0xff80d0, 4)));
    return v;
}
