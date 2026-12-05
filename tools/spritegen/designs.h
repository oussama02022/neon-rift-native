// Sprite designs (included by spritegen.cpp). Coordinates are pixels from the sprite centre, +x = facing direction, y down.
static Mat M(uint32_t base, float bevel = 8) { Mat m; m.base = hex(base); m.bevel = bevel; return m; }
static Layer L(SDF s, Mat m) { return Layer{s, m, false, 12, 1}; }
static Layer G(SDF s, uint32_t col, float r, float k) { Mat m; m.emit = hex(col); return Layer{s, m, true, r, k}; }
static Layer Sh(SDF s, float dx, float dy, float r, float k) { return Layer{move(s, dx, dy), Mat{}, false, r, k, true}; }  // contact shadow: darkens what is already drawn
static float theta(float x, float y) { return std::atan2(y, x); }

static std::vector<Layer> designPlayer() {
    std::vector<Layer> v;
    v.push_back(G(ellipse(-60, 0, 10, 14), 0x35e0ff, 14, .9f));
    Mat steel = M(0x5b6f8c, 7); steel.spec = .7f; steel.shine = 34; steel.rim = hex(0x2a6e8a); steel.rimPow = 2.5f; steel.scratch = .5f;
    Mat dark = M(0x2a3550, 6); dark.spec = .5f; dark.rim = hex(0x1f4f66);
    SDF wing = mirrorY(polygon({{26, 9}, {-14, 64}, {-46, 70}, {-40, 14}}, 3));
    v.push_back(L(wing, steel));
    SDF fin = mirrorY(polygon({{-40, 11}, {-58, 38}, {-70, 36}, {-60, 10}}, 2));
    v.push_back(L(fin, dark));
    Mat hull = M(0x8196b4, 15); hull.spec = .9f; hull.shine = 40; hull.rim = hex(0x4ad8ff); hull.rimPow = 2.2f; hull.scratch = .4f;
    SDF body = smoothUni(ellipse(-2, 0, 66, 17), circle(-42, 0, 16), 10);
    v.push_back(Sh(body, 2, 4, 5, .6f));
    v.push_back(L(body, hull));
    // panel lines (inset dark + light edge), clipped to the surfaces
    Mat line = M(0x141c2c, 1.5f); line.noise = 0; line.spec = 0;
    Mat hi = M(0xc8d8ee, 1.2f); hi.noise = 0; hi.alpha = .55f; hi.spec = 0;
    for (float px : {-28.f, -8.f, 18.f}) {
        SDF s = isect(mirrorY(segment({px, 0}, {px - 4, 17}, .9f)), body);
        v.push_back(L(s, line)); v.push_back(L(move(s, 1.2f, 1.2f), hi));
    }
    SDF wl = isect(mirrorY(segment({6, 12}, {-34, 50}, .9f)), wing);
    v.push_back(L(wl, line)); v.push_back(L(move(wl, 1.2f, 1.2f), hi));
    // neon trim on wings
    Mat neon = M(0x1dd3ff, 2); neon.emit = hex(0x35e8ff); neon.noise = 0; neon.spec = .3f;
    v.push_back(L(mirrorY(segment({22, 12}, {-14, 58}, 1.5f)), neon));
    v.push_back(L(mirrorY(segment({-42, 62}, {-46, 14}, 1.1f)), neon));
    // engines
    Mat eng = M(0x1a2236, 5); eng.spec = .6f;
    v.push_back(L(mirrorY(segment({-52, 10}, {-64, 10}, 6)), eng));
    Mat core = M(0xbff6ff, 4); core.emit = hex(0xa0f4ff); core.noise = 0; core.spec = 0;
    v.push_back(L(mirrorY(circle(-65, 10, 3.4f)), core));
    // cockpit glass
    Mat glass = M(0x0a2c4e, 9); glass.spec = 1.5f; glass.shine = 60; glass.rim = hex(0x4ad8ff); glass.rimPow = 2; glass.emit = hex(0x0a3550); glass.noise = .03f; glass.grad = .5f; glass.spec2 = {.8f, 1, 1};
    v.push_back(Sh(ellipse(14, 0, 24, 8.6f), 1, 3, 3.5f, .7f));
    v.push_back(L(ellipse(14, 0, 24, 8.6f), glass));
    Mat tip = M(0xffffff, 3); tip.emit = hex(0xffffff); tip.noise = 0;
    v.push_back(L(circle(62, 0, 2.2f), tip));
    return v;
}

static std::vector<Layer> designChaser() {
    std::vector<Layer> v;
    v.push_back(G(circle(0, 0, 40), 0x2ad8ff, 18, .55f));
    std::vector<V2> pts; const int n = 8;
    for (int i = 0; i < n * 2; i++) { float a = i * 3.14159265f / n, r = (i % 2 == 0) ? (i == 0 ? 70.f : 54.f) : 28.f; pts.push_back({std::cos(a) * r, std::sin(a) * r}); }
    Mat shell = M(0x16515f, 10); shell.spec = .9f; shell.shine = 36; shell.rim = hex(0x52f7ff); shell.rimPow = 2.2f; shell.scratch = .6f;
    shell.emit = hex(0x1fb6d0); shell.emitFromEdge = .55f;
    v.push_back(L(polygon(pts, 3), shell));
    Mat plate = M(0x0e3441, 8); plate.spec = 1.0f; plate.rim = hex(0x52f7ff); plate.rimPow = 3;
    v.push_back(Sh(circle(0, 0, 25), 2, 4, 6, .65f));
    v.push_back(L(circle(0, 0, 25), plate));
    Mat ring = M(0x0a1f28, 2); ring.emit = hex(0x35e8ff); ring.noise = 0; ring.emitFromEdge = 1.0f;
    v.push_back(L(sub(circle(0, 0, 25), circle(0, 0, 22)), ring));
    Mat eye = M(0xeaffff, 9); eye.emit = hex(0x6af0ff); eye.spec = 1.4f; eye.shine = 50; eye.noise = 0; eye.grad = 0;
    v.push_back(Sh(circle(7, 0, 12), 1, 2, 3, .6f));
    v.push_back(L(circle(7, 0, 12), eye));
    Mat pupil = M(0x001820, 3); pupil.noise = 0; pupil.spec = .6f;
    v.push_back(L(ellipse(11, 0, 4.2f, 8.5f), pupil));
    return v;
}

static std::vector<Layer> designShooter() {
    std::vector<Layer> v;
    v.push_back(G(circle(0, 0, 38), 0xb45cff, 18, .5f));
    Mat armor = M(0x4a2a78, 10); armor.spec = .9f; armor.shine = 32; armor.rim = hex(0xc77dff); armor.rimPow = 2.4f; armor.scratch = .6f;
    std::vector<V2> hexa, inner;
    for (int i = 0; i < 6; i++) { float a = i * 3.14159265f / 3 + .5236f; hexa.push_back({std::cos(a) * 46, std::sin(a) * 46}); inner.push_back({std::cos(a) * 46 * .86f, std::sin(a) * 46 * .86f}); }
    v.push_back(Sh(mirrorY(smoothUni(circle(-6, 50, 15), circle(-26, 44, 10), 8)), 2, 3, 4, .5f));
    v.push_back(L(polygon(hexa, 6), armor));
    Mat pod = M(0x331c58, 7); pod.spec = .8f; pod.rim = hex(0xa855f7);
    v.push_back(L(mirrorY(smoothUni(circle(-6, 50, 15), circle(-26, 44, 10), 8)), pod));
    Mat barrelM = M(0x2a2a3c, 5); barrelM.spec = 1.2f; barrelM.shine = 40; barrelM.rim = hex(0xc77dff);
    SDF barrel = segment({20, 0}, {84, 0}, 9);
    v.push_back(Sh(barrel, 2, 4, 4, .6f));
    v.push_back(L(barrel, barrelM));
    Mat band = M(0x1a1a28, 3); band.noise = 0;
    for (float bx : {38.f, 56.f}) v.push_back(L(isect(segment({bx, -9}, {bx, 9}, 1.6f), barrel), band));
    Mat muzzle = M(0xf1dbff, 4); muzzle.emit = hex(0xd8a0ff); muzzle.noise = 0;
    v.push_back(G(circle(86, 0, 4), 0xd08cff, 10, .9f));
    v.push_back(L(circle(85, 0, 3.4f), muzzle));
    Mat trim = M(0x2a1747, 2); trim.emit = hex(0xb45cff); trim.emitFromEdge = 1; trim.noise = 0;
    v.push_back(L(sub(polygon(hexa, 6), polygon(inner, 4)), trim));
    Mat core = M(0xf3e4ff, 9); core.emit = hex(0xc77dff); core.spec = 1.3f; core.noise = 0; core.grad = 0;
    v.push_back(Sh(circle(-4, 0, 14), 1, 3, 3, .6f));
    v.push_back(L(circle(-4, 0, 14), core));
    Mat pupil = M(0x16062a, 3); pupil.noise = 0;
    v.push_back(L(ellipse(-1, 0, 4, 9), pupil));
    return v;
}

static std::vector<Layer> designTank() {
    std::vector<Layer> v;
    Mat tread = M(0x3a2a18, 9); tread.spec = .35f; tread.noise = .25f; tread.rim = hex(0x6b4a24);
    SDF treads = mirrorY(polygon({{-64, 30}, {64, 30}, {70, 40}, {70, 60}, {64, 70}, {-64, 70}, {-70, 60}, {-70, 40}}, 8));
    v.push_back(L(treads, tread));
    Mat tmark = M(0x14100a, 1.2f); tmark.noise = 0; tmark.spec = 0;
    for (int i = -6; i <= 6; i++) v.push_back(L(isect(mirrorY(segment({i * 10.f, 33}, {i * 10.f, 67}, 1.3f)), treads), tmark));
    Mat hull = M(0xc27a2a, 11); hull.spec = .8f; hull.shine = 26; hull.rim = hex(0xffc27a); hull.rimPow = 2.4f; hull.scratch = .9f; hull.noise = .16f;
    SDF body = polygon({{-62, -34}, {56, -34}, {70, -16}, {70, 16}, {56, 34}, {-62, 34}, {-72, 20}, {-72, -20}}, 9);
    v.push_back(Sh(body, 2, 5, 6, .6f));
    v.push_back(L(body, hull));
    Mat plate = M(0x9a5c1c, 6); plate.spec = .9f; plate.rim = hex(0xffb25a); plate.scratch = .8f;
    v.push_back(L(mirrorY(polygon({{-52, 12}, {-20, 12}, {-16, 28}, {-56, 28}}, 4)), plate));
    v.push_back(L(mirrorY(polygon({{20, 12}, {52, 12}, {56, 26}, {24, 28}}, 4)), plate));
    Mat rivet = M(0x4a2a0c, 3); rivet.spec = 1.0f; rivet.noise = 0;
    for (float rx : {-60.f, -40.f, 38.f, 58.f}) for (float ry : {-26.f, 26.f}) v.push_back(L(circle(rx, ry, 2.4f), rivet));
    Mat barrelM = M(0x5a5a64, 6); barrelM.spec = 1.3f; barrelM.shine = 40; barrelM.rim = hex(0xffd0a0);
    SDF barrel = segment({20, 0}, {96, 0}, 9);
    v.push_back(Sh(barrel, 2, 4, 4, .55f));
    v.push_back(L(barrel, barrelM));
    Mat brake = M(0x2e2e36, 5); brake.spec = 1;
    v.push_back(L(segment({84, 0}, {96, 0}, 12), brake));
    Mat turret = M(0xd98a34, 13); turret.spec = 1.0f; turret.shine = 34; turret.rim = hex(0xffd29a); turret.rimPow = 2.2f; turret.scratch = .7f;
    v.push_back(Sh(smoothUni(circle(-2, 0, 28), ellipse(8, 0, 30, 22), 10), 3, 6, 7, .7f));
    v.push_back(L(smoothUni(circle(-2, 0, 28), ellipse(8, 0, 30, 22), 10), turret));
    Mat hatch = M(0x7a4a14, 5); hatch.spec = 1.1f;
    v.push_back(L(circle(-8, 0, 10), hatch));
    Mat lens = M(0xffe2b0, 4); lens.emit = hex(0xffa040); lens.noise = 0;
    v.push_back(L(circle(-8, 0, 4), lens));
    return v;
}

static std::vector<Layer> designBomber() {
    std::vector<Layer> v;
    v.push_back(G(circle(0, 0, 48), 0xff5a1a, 20, .6f));
    Mat spike = M(0x4a1a10, 6); spike.spec = .8f; spike.rim = hex(0xff7a3a);
    for (int i = 0; i < 8; i++) { float a = i * 3.14159265f / 4 + .2f; SDF s = rot(polygon({{40, -9}, {70, 0}, {40, 9}}, 2), a); v.push_back(L(s, spike)); }
    Mat shell = M(0x7c2410, 22); shell.spec = 1.0f; shell.shine = 30; shell.rim = hex(0xff7a3a); shell.rimPow = 2.2f; shell.scratch = .8f; shell.noise = .22f;
    v.push_back(Sh(circle(0, 0, 50), 2, 4, 6, .6f));
    v.push_back(L(circle(0, 0, 50), shell));
    Mat crack = M(0xffd27a, 2); crack.emit = hex(0xff7a18); crack.noise = 0; crack.spec = 0;
    SDF c1 = segment({-14, -40}, {-6, -12}, 1.4f), c2 = segment({-6, -12}, {10, 2}, 1.2f), c3 = segment({10, 2}, {8, 30}, 1.4f), c4 = segment({-6, -12}, {-30, 4}, 1.0f), c5 = segment({-30, 4}, {-34, 26}, 1.2f), c6 = segment({10, 2}, {34, -10}, 1.0f);
    SDF cracks = uni(uni(uni(c1, c2), uni(c3, c4)), uni(c5, c6));
    v.push_back(L(isect(cracks, circle(0, 0, 47)), crack));
    Mat cap = M(0x2a2a30, 8); cap.spec = 1.2f; cap.rim = hex(0xffb070);
    v.push_back(L(circle(46, 0, 11), cap));
    Mat bulb = M(0xff9060, 7); bulb.emit = hex(0xff4a1a); bulb.spec = 1.6f; bulb.noise = 0;
    v.push_back(G(circle(46, 0, 6), 0xff5a1a, 12, .9f));
    v.push_back(L(circle(46, 0, 6.5f), bulb));
    return v;
}

static std::vector<Layer> designBoss() {
    std::vector<Layer> v;
    v.push_back(G(circle(0, 0, 70), 0xff2a50, 22, .55f));
    Mat spikeM = M(0x4a1220, 7); spikeM.spec = .9f; spikeM.rim = hex(0xff6a88);
    for (int i = 0; i < 10; i++) { float a = i * 3.14159265f / 5; v.push_back(L(rot(polygon({{70, -11}, {96, 0}, {70, 11}}, 2), a), spikeM)); }
    Mat ring = M(0x7a1e34, 9); ring.spec = 1.0f; ring.shine = 32; ring.rim = hex(0xff6a88); ring.rimPow = 2.2f; ring.scratch = .8f;
    SDF ringS = [](float x, float y) { float r = std::hypot(x, y); return std::max(std::fabs(r - 66) - 11, (std::sin(6 * theta(x, y)) - .45f) * 30.f); };
    v.push_back(L(ringS, ring));
    Mat core = M(0x3a0e1c, 16); core.spec = 1.0f; core.shine = 30; core.rim = hex(0xff4d6d); core.rimPow = 2.4f; core.scratch = .6f; core.noise = .18f;
    v.push_back(Sh(circle(0, 0, 54), 2, 5, 7, .6f));
    v.push_back(L(circle(0, 0, 54), core));
    Mat trim = M(0x1a0610, 2); trim.emit = hex(0xff3a5a); trim.emitFromEdge = 1; trim.noise = 0;
    v.push_back(L(sub(circle(0, 0, 54), circle(0, 0, 50)), trim));
    Mat cannon = M(0x6a2a3a, 6); cannon.spec = 1.2f; cannon.rim = hex(0xff8aa0);
    for (float s : {-1.f, 1.f}) { v.push_back(Sh(segment({-6, s * 60.f}, {52, s * 60.f}, 8), 2, 4, 4, .6f)); v.push_back(L(segment({-6, s * 60.f}, {52, s * 60.f}, 8), cannon)); }
    Mat eyeM = M(0xfff0f3, 10); eyeM.emit = hex(0xff3a5a); eyeM.spec = 1.5f; eyeM.noise = 0; eyeM.grad = 0;
    Mat pup = M(0x1a0008, 3); pup.noise = 0;
    v.push_back(G(circle(8, 0, 20), 0xff3a5a, 12, .8f));
    v.push_back(Sh(circle(8, 0, 20), 1, 3, 4, .6f));
    v.push_back(L(circle(8, 0, 20), eyeM));
    v.push_back(L(ellipse(14, 0, 6.5f, 14), pup));
    for (float s : {-1.f, 1.f}) { v.push_back(L(circle(-14, s * 26.f, 7), eyeM)); v.push_back(L(ellipse(-12, s * 26.f, 2.6f, 5.5f), pup)); }
    return v;
}
