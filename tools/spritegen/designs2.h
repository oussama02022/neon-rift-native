// More enemy designs (included by spritegen.cpp after designs.h).

static std::vector<Layer> designSpeeder() {
    std::vector<Layer> v;
    v.push_back(G(ellipse(-40, 0, 14, 10), 0x2dffb0, 16, .7f));
    Mat body = M(0x1a6a52, 10); body.spec = 1.0f; body.shine = 38; body.rim = hex(0x4dffb8); body.rimPow = 2.2f; body.scratch = .5f;
    v.push_back(L(mirrorY(polygon({{70, 0}, {-6, 16}, {-52, 40}, {-34, 8}, {-48, 0}}, 3)), body));
    Mat spine = M(0x0e3a2e, 7); spine.spec = 1.1f; spine.rim = hex(0x4dffb8);
    SDF core = smoothUni(ellipse(10, 0, 44, 11), circle(-30, 0, 10), 8);
    v.push_back(Sh(core, 2, 3, 4, .6f));
    v.push_back(L(core, spine));
    Mat stripe = M(0x2dffb0, 2); stripe.emit = hex(0x4dffb8); stripe.noise = 0;
    v.push_back(L(mirrorY(segment({50, 4}, {-10, 14}, 1.3f)), stripe));
    Mat eye = M(0xeafff6, 5); eye.emit = hex(0x4dffb8); eye.spec = 1.4f; eye.noise = 0;
    v.push_back(L(ellipse(30, 0, 12, 4.6f), eye));
    return v;
}

static std::vector<Layer> designSniper() {
    std::vector<Layer> v;
    v.push_back(G(circle(0, 0, 34), 0xff3d5f, 16, .45f));
    Mat hull = M(0x5a1a2e, 11); hull.spec = .9f; hull.shine = 34; hull.rim = hex(0xff4d6d); hull.rimPow = 2.3f; hull.scratch = .6f;
    v.push_back(L(mirrorY(polygon({{20, 0}, {-8, 30}, {-46, 36}, {-52, 12}, {-40, 0}}, 5)), hull));
    Mat rifle = M(0x24242e, 4); rifle.spec = 1.4f; rifle.shine = 44; rifle.rim = hex(0xff8aa0);
    SDF barrel = segment({10, 0}, {92, 0}, 5);
    v.push_back(Sh(barrel, 2, 4, 3.5f, .6f));
    v.push_back(L(barrel, rifle));
    Mat scope = M(0x16161e, 5); scope.spec = 1.3f; scope.rim = hex(0xff8aa0);
    v.push_back(L(segment({38, -9}, {64, -9}, 4.5f), scope));
    Mat lens = M(0xffd0d8, 3); lens.emit = hex(0xff4d6d); lens.noise = 0;
    v.push_back(L(circle(65, -9, 3), lens));
    Mat dot = M(0xffffff, 3); dot.emit = hex(0xff2a4a); dot.noise = 0;
    v.push_back(G(circle(94, 0, 3), 0xff2a4a, 10, .9f));
    v.push_back(L(circle(93, 0, 2.6f), dot));
    Mat dome = M(0x7a2a40, 9); dome.spec = 1.2f; dome.rim = hex(0xff8aa0);
    v.push_back(Sh(circle(-8, 0, 16), 1, 3, 3, .6f));
    v.push_back(L(circle(-8, 0, 16), dome));
    v.push_back(L(ellipse(-6, 0, 3.5f, 8), lens));
    return v;
}

static std::vector<Layer> designOrbiter() {
    std::vector<Layer> v;
    v.push_back(G(circle(0, 0, 40), 0x8a5cff, 18, .5f));
    Mat ringM = M(0x3a2a78, 5); ringM.spec = 1.0f; ringM.shine = 34; ringM.rim = hex(0xb48cff); ringM.scratch = .5f;
    SDF ring = [](float x, float y) { float r = std::hypot(x, y); return std::max(std::fabs(r - 56) - 7, (std::sin(4 * theta(x, y) + .6f) - .55f) * 28.f); };
    v.push_back(L(ring, ringM));
    Mat orb = M(0x5a3aa8, 18); orb.spec = 1.3f; orb.shine = 46; orb.rim = hex(0xb48cff); orb.rimPow = 2; orb.noise = .06f;
    v.push_back(Sh(circle(0, 0, 32), 2, 4, 5, .6f));
    v.push_back(L(circle(0, 0, 32), orb));
    Mat band = M(0x1a1050, 2); band.emit = hex(0x8a5cff); band.emitFromEdge = 1; band.noise = 0;
    v.push_back(L(sub(circle(0, 0, 32), circle(0, 0, 29)), band));
    Mat eye = M(0xf0e6ff, 8); eye.emit = hex(0x9b6cff); eye.spec = 1.4f; eye.noise = 0; eye.grad = 0;
    v.push_back(L(circle(6, 0, 13), eye));
    Mat pupil = M(0x14083a, 3); pupil.noise = 0;
    v.push_back(L(circle(9, 0, 6), pupil));
    return v;
}

static std::vector<Layer> designHealer() {
    std::vector<Layer> v;
    v.push_back(G(circle(0, 0, 44), 0x4dffa0, 20, .55f));
    Mat shell = M(0x1d6a4a, 14); shell.spec = 1.0f; shell.shine = 36; shell.rim = hex(0x7dffb0); shell.rimPow = 2.2f; shell.scratch = .4f;
    v.push_back(Sh(circle(0, 0, 44), 2, 4, 6, .6f));
    v.push_back(L(circle(0, 0, 44), shell));
    Mat petal = M(0x2c9a6c, 8); petal.spec = 1.1f; petal.rim = hex(0x9dffc8);
    for (int i = 0; i < 4; i++) v.push_back(L(rot(ellipse(30, 0, 17, 8), i * 3.14159265f / 2), petal));
    Mat cross = M(0xeafff2, 6); cross.emit = hex(0x7dffb0); cross.spec = 1.3f; cross.noise = 0; cross.grad = 0;
    SDF plus = uni(polygon({{-6, -20}, {6, -20}, {6, 20}, {-6, 20}}, 2), polygon({{-20, -6}, {20, -6}, {20, 6}, {-20, 6}}, 2));
    v.push_back(Sh(plus, 1, 2, 3, .55f));
    v.push_back(L(plus, cross));
    Mat dot = M(0xffffff, 4); dot.emit = hex(0xbfffe0); dot.noise = 0;
    for (int i = 0; i < 4; i++) { float a = i * 3.14159265f / 2 + .785f; v.push_back(L(circle(std::cos(a) * 36, std::sin(a) * 36, 3), dot)); }
    return v;
}

static std::vector<Layer> designGhost() {
    std::vector<Layer> v;
    v.push_back(G(circle(0, -6, 44), 0xbfd0ff, 22, .5f));
    SDF tail = [](float x, float y) {
        float w = 40 - 0.22f * std::max(0.f, y + 10) + 4.0f * std::sin(y * .22f + 1.5f * x * .05f);
        float dx = std::fabs(x) - w, dy = std::max(-46.f - y, y - 56.f);
        return std::max(dx, dy) * .8f;
    };
    SDF headS = circle(0, -10, 40);
    SDF shape = smoothUni(headS, isect(tail, polygon({{-60, -10}, {60, -10}, {60, 70}, {-60, 70}}, 0)), 18);
    Mat veil = M(0xe6ecff, 20); veil.alpha = .72f; veil.spec = .9f; veil.shine = 18; veil.rim = hex(0xffffff); veil.rimPow = 1.8f; veil.noise = .10f; veil.grad = .5f;
    v.push_back(L(shape, veil));
    Mat inner = M(0xaebcf0, 14); inner.alpha = .45f; inner.noise = .15f; inner.spec = .2f;
    v.push_back(L(smoothUni(circle(0, -6, 26), ellipse(0, 20, 18, 24), 12), inner));
    Mat eye = M(0x0a0a22, 4); eye.noise = 0; eye.spec = .6f;
    v.push_back(L(ellipse(-13, -10, 6, 10), eye)); v.push_back(L(ellipse(13, -10, 6, 10), eye));
    Mat glint = M(0xffffff, 2); glint.emit = hex(0xffffff); glint.noise = 0;
    v.push_back(L(circle(-14, -14, 2), glint)); v.push_back(L(circle(12, -14, 2), glint));
    v.push_back(L(ellipse(0, 12, 8, 4), eye));
    return v;
}

static std::vector<Layer> designElite() {
    std::vector<Layer> v;
    v.push_back(G(circle(0, 0, 48), 0xff30e8, 20, .6f));
    Mat blade = M(0x5a1052, 7); blade.spec = 1.1f; blade.shine = 40; blade.rim = hex(0xff6af0); blade.rimPow = 2.2f; blade.scratch = .6f;
    v.push_back(L(mirrorY(polygon({{58, 8}, {-10, 74}, {-30, 62}, {-8, 22}}, 3)), blade));
    v.push_back(L(mirrorY(polygon({{-6, 14}, {-60, 58}, {-72, 44}, {-34, 8}}, 3)), blade));
    Mat hull = M(0x8a2a7e, 14); hull.spec = 1.0f; hull.shine = 36; hull.rim = hex(0xff6af0); hull.rimPow = 2.2f; hull.scratch = .5f;
    SDF body = smoothUni(ellipse(2, 0, 60, 18), circle(-38, 0, 17), 10);
    v.push_back(Sh(body, 2, 4, 5, .6f));
    v.push_back(L(body, hull));
    Mat edge = M(0x2a0a28, 2); edge.emit = hex(0xff30e8); edge.emitFromEdge = 1; edge.noise = 0;
    v.push_back(L(mirrorY(segment({50, 9}, {-8, 66}, 1.4f)), edge));
    v.push_back(L(mirrorY(segment({-10, 18}, {-62, 52}, 1.2f)), edge));
    Mat crest = M(0xd8a0f8, 8); crest.spec = 1.2f; crest.rim = hex(0xffffff);
    v.push_back(L(polygon({{32, 0}, {8, -11}, {-20, -6}, {-20, 6}, {8, 11}}, 4), crest));
    Mat eye = M(0xfff0fd, 5); eye.emit = hex(0xff30e8); eye.spec = 1.4f; eye.noise = 0;
    v.push_back(L(ellipse(20, 0, 9, 3.6f), eye));
    Mat cap = M(0xffffff, 3); cap.emit = hex(0xffffff); cap.noise = 0;
    v.push_back(G(circle(58, 0, 3), 0xff60f0, 10, .9f));
    v.push_back(L(circle(57, 0, 2.4f), cap));
    return v;
}
