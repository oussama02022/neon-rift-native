// C++ port of entities/enemyRealistic.js (+ the K.secondary colour helper of enemyVisuals.js).
#include "EnemyArt.h"

#include <functional>

#include "Gfx.h"

namespace art {
using namespace gfx;
namespace {

float lumOf(const std::string& h) { auto c = h2r(h); return .3f * c[0] + .59f * c[1] + .11f * c[2]; }

std::string hueRot(const std::string& h, float deg) {
    auto c = h2r(h); const float r = c[0] / 255, g = c[1] / 255, b = c[2] / 255;
    const float mx = std::max({r, g, b}), mn = std::min({r, g, b}); float hh = 0, s = 0; const float l = (mx + mn) / 2;
    if (mx != mn) {
        const float d = mx - mn; s = l > .5f ? d / (2 - mx - mn) : d / (mx + mn);
        if (mx == r) hh = (g - b) / d + (g < b ? 6 : 0); else if (mx == g) hh = (b - r) / d + 2; else hh = (r - g) / d + 4;
        hh *= 60;
    }
    hh = std::fmod(hh + deg + 360, 360.f);
    auto f = [&](float n) { const float k = std::fmod(n + hh / 30, 12.f); const float a = s * std::min(l, 1 - l); return l - a * std::max(-1.f, std::min({k - 3, 9 - k, 1.f})); };
    return r2h(f(0) * 255, f(8) * 255, f(4) * 255);
}
std::string secondary(const std::string& h) { return mix(hueRot(h, lumOf(h) > 150 ? -42.f : 48.f), "#ffffff", .25f); }

struct Pal { std::string base, ac, lt, md, dk, sec, glass; };
Pal pal(const std::string& col) {
    Pal p; p.base = lumOf(col) < 70 ? "#7a5cc0" : col; p.ac = p.base;
    p.lt = mix(p.base, "#e6edf7", .62f); p.md = mix(p.base, "#46506a", .42f); p.dk = mix(p.base, "#05070e", .82f);
    p.sec = secondary(p.base); p.glass = mix(p.base, "#0a1224", .55f);
    return p;
}

void yr(const Pts& pts, float& a, float& b) { a = 1e9f; b = -1e9f; for (auto& q : pts) { a = std::min(a, q[1]); b = std::max(b, q[1]); } }
struct HullOpt { std::string edge, hi, rim; bool hasRim = false; float lw = 1.4f; };
void hull(Canvas2D& cx, const Pts& pts, const Pal& p, const HullOpt& o = {}) {
    float a, b; yr(pts, a, b);
    const std::string edge = o.edge.empty() ? p.dk : o.edge, hi = o.hi.empty() ? p.lt : o.hi;
    part(cx, pts, ridge(cx, a, b, edge, hi, edge), o.hasRim ? o.rim : p.base, o.lw);
}
struct WingOpt { std::string hi, rim; bool hasRim = false; float lw = 1.3f; };
void wing(Canvas2D& cx, const Pts& pts, const Pal& p, int s, const WingOpt& o = {}) {
    float a, b; yr(pts, a, b);
    auto g = cx.createLinearGradient(0, s < 0 ? b : a, 0, s < 0 ? a : b);
    g->addColorStop(0, o.hi.empty() ? p.lt : o.hi); g->addColorStop(.55f, p.md); g->addColorStop(1, p.dk);
    part(cx, pts, g, o.hasRim ? o.rim : p.base, o.lw);
}
void eye(Canvas2D& cx, float x, float y, float rad, const std::string& col) {
    halo(cx, x, y, rad * 2.6f, col, .85f);
    dot(cx, x, y, rad * 1.25f, "#06060c"); dot(cx, x, y, rad, col); dot(cx, x - rad * .25f, y - rad * .25f, rad * .4f, "#ffffff");
}
using Rows = std::vector<std::array<float, 4>>;
void engines(Canvas2D& cx, const Rows& list, const Pal& p, const std::string& hot = "#fff4cf") { for (auto& e : list) nozzle(cx, e[0], e[1], e[2], e[3], hot, p.ac); }
void barrel(Canvas2D& cx, float x, float y, float len, float w, const Pal& p) {
    part(cx, {{x, y - w / 2}, {x + len, y - w / 2}, {x + len, y + w / 2}, {x, y + w / 2}}, ridge(cx, y - w / 2, y + w / 2, "#10151f", "#a9b4c8", "#10151f"), "", .7f);
    dot(cx, x + len, y, w * .35f, p.sec);
}
void vent(Canvas2D& cx, float x, float y, float w, float h, const Pal& p) {
    cx.fillStyle = "rgba(2,4,10,0.85)"; cx.fillRect(x - w / 2, y - h / 2, w, h);
    for (int i = 1; i < 4; i++) line(cx, {{x - w / 2 + .4f, y - h / 2 + h * i / 4}, {x + w / 2 - .4f, y - h / 2 + h * i / 4}}, rgba(p.ac, .9f), .55f);
}
void glowLine(Canvas2D& cx, const Pts& pts, const std::string& col, float w = 1.2f) { neon(cx, pts, col, w, 5); }

struct Fighter {
    float hw = 8, nose = 34, tail = -20;
    Pts wing_, stripe, wingNeon; Rows pods, engines_, vents;
    bool spine = false; float gun = 0;
    bool hasCanopy = false; float canopy[3] = {0, 0, 0};
    bool hasEye = false; float eye_[2] = {0, 0};
};
Pts flipY(const Pts& q, int s) { Pts o; for (auto& p : q) o.push_back({p[0], p[1] * s}); return o; }
void fighter(Canvas2D& cx, const Pal& p, const Fighter& o) {
    const float hw = o.hw, nose = o.nose, tail = o.tail;
    for (int s : {-1, 1}) {
        if (!o.wing_.empty()) {
            wing(cx, s < 0 ? o.wing_ : mirror(o.wing_), p, s);
            if (!o.stripe.empty()) line(cx, flipY(o.stripe, s), p.sec, 1.6f, .95f);
            if (!o.wingNeon.empty()) glowLine(cx, flipY(o.wingNeon, s), p.ac, 1.2f);
        }
        for (auto& q : o.pods) barrel(cx, q[0], q[1] * s, q[2], q[3], p);
    }
    if (!o.engines_.empty()) engines(cx, o.engines_, p);
    const Pts fus = {{nose, 0}, {nose * .66f, -hw * .45f}, {nose * .2f, -hw}, {tail * .55f, -hw}, {tail, -hw * .6f}, {tail, hw * .6f}, {tail * .55f, hw}, {nose * .2f, hw}, {nose * .66f, hw * .45f}};
    HullOpt ho; ho.lw = 1.6f; hull(cx, fus, p, ho);
    seam(cx, {{nose * .2f, -hw}, {nose * .2f, hw}}); seam(cx, {{tail * .5f, -hw}, {tail * .5f, hw}});
    if (o.spine) glowLine(cx, {{nose * .7f, 0}, {tail * .7f, 0}}, p.ac, 1.6f);
    if (o.gun > 0) barrel(cx, nose - 2, 0, o.gun, 3, p);
    if (o.hasCanopy) canopy(cx, o.canopy[0], 0, o.canopy[1], o.canopy[2], p.glass, mix(p.sec, "#ffffff", .5f));
    if (o.hasEye) eye(cx, o.eye_[0], 0, o.eye_[1], p.sec);
    for (auto& v : o.vents) vent(cx, v[0], v[1], v[2], v[3], p);
    rivets(cx, {{nose * .1f, -hw * .75f}, {nose * .1f, hw * .75f}, {tail * .3f, -hw * .75f}, {tail * .3f, hw * .75f}});
}
Pts ngonPts(int n, float R, float rot = 0, float cx0 = 0) { Pts o; for (int k = 0; k < n; k++) { const float a = (float)k / n * TAU + rot; o.push_back({cx0 + std::cos(a) * R, std::sin(a) * R}); } return o; }
Pts scaled(const Pts& q, float k) { Pts o; for (auto& p : q) o.push_back({p[0] * k, p[1] * k}); return o; }
const float PI_ = 3.14159265f;

// ===================================================================== bodies
void chaser(Canvas2D& cx, const Pal& p) {
    Fighter f; f.hw = 7; f.nose = 34; f.tail = -18;
    f.wing_ = {{14, -5}, {0, -16}, {-14, -32}, {-22, -31}, {-15, -9}}; f.stripe = {{9, -8}, {-12, -27}}; f.wingNeon = {{14, -5.5f}, {0, -16.5f}, {-14, -32}};
    f.pods = {{2, -16, 12, 2.6f}}; f.engines_ = {{-15, -4.2f, 7, 5}, {-15, 4.2f, 7, 5}}; f.hasEye = true; f.eye_[0] = 14; f.eye_[1] = 3.2f; f.spine = true;
    fighter(cx, p, f);
}
void speeder(Canvas2D& cx, const Pal& p) {
    Fighter f; f.hw = 5.5f; f.nose = 38; f.tail = -22;
    f.wing_ = {{10, -4}, {-8, -19}, {-24, -25}, {-18, -6}}; f.stripe = {{4, -7}, {-16, -20}}; f.wingNeon = {{10, -4.5f}, {-8, -19.5f}, {-24, -25}};
    f.engines_ = {{-19, 0, 10, 8}}; f.hasEye = true; f.eye_[0] = 18; f.eye_[1] = 2.6f; f.spine = true; f.vents = {{-6, -4.4f, 8, 2.4f}, {-6, 4.4f, 8, 2.4f}};
    fighter(cx, p, f);
    for (int s : {-1, 1}) part(cx, {{26, s * 2.f}, {18, s * 10.f}, {14, s * 9.f}, {20, s * 2.f}}, axial(cx, 14, 26, p.md, p.lt), p.base, 1);
}
void swarm(Canvas2D& cx, const Pal& p) {
    for (int s : {-1, 1}) {
        line(cx, {{14, s * 6.f}, {24, s * 14.f}, {32, s * 10.f}}, p.md, 2.6f); line(cx, {{14, s * 6.f}, {24, s * 14.f}, {32, s * 10.f}}, p.lt, 1);
        line(cx, {{-4, s * 9.f}, {-12, s * 20.f}, {-22, s * 17.f}}, p.md, 2.4f); line(cx, {{-4, s * 9.f}, {-12, s * 20.f}, {-22, s * 17.f}}, p.lt, .9f);
        dot(cx, 32, s * 10.f, 1.8f, p.sec);
    }
    hull(cx, {{-4, -7}, {-14, -9}, {-26, -4}, {-28, 0}, {-26, 4}, {-14, 9}, {-4, 7}}, p); seam(cx, {{-12, -8.5f}, {-12, 8.5f}}); seam(cx, {{-20, -6}, {-20, 6}});
    HullOpt ho; ho.lw = 1.6f; hull(cx, {{26, 0}, {18, -9}, {4, -11}, {-6, -8}, {-6, 8}, {4, 11}, {18, 9}}, p, ho);
    eye(cx, 17, -4, 3.4f, p.sec); eye(cx, 17, 4, 3.4f, p.sec);
    line(cx, {{10, 0}, {-4, 0}}, rgba(p.ac, .9f), 1.2f);
    glowLine(cx, {{-14, 0}, {-26, 0}}, p.ac, 1.3f);
}
void shooter(Canvas2D& cx, const Pal& p) {
    for (int s : {-1, 1}) barrel(cx, 22, s * 6.f, 18, 4.4f, p);
    for (int s : {-1, 1}) {
        part(cx, {{-22, s * 15.f}, {-22, s * 27.f}, {-6, s * 27.f}, {4, s * 21.f}, {4, s * 15.f}}, ridge(cx, s * 15.f, s * 27.f, p.dk, p.md, p.dk), p.base, 1.2f);
        line(cx, {{-18, s * 21.f}, {0, s * 21.f}}, p.sec, 1.4f, .9f);
    }
    HullOpt ho; ho.lw = 1.8f; hull(cx, {{22, -12}, {26, -6}, {26, 6}, {22, 12}, {-6, 17}, {-26, 14}, {-26, -14}, {-6, -17}}, p, ho);
    seam(cx, {{8, -15}, {8, 15}}); seam(cx, {{-14, -15}, {-14, 15}});
    vent(cx, -18, 0, 9, 8, p);
    part(cx, {{8, -9}, {18, -9}, {18, 9}, {8, 9}}, ridge(cx, -9, 9, p.dk, p.md, p.dk), p.sec, 1);
    canopy(cx, 2, 0, 7, 6, p.glass, mix(p.sec, "#ffffff", .5f));
    line(cx, {{-6, -11}, {-6, -19}}, p.lt, 1.2f); dot(cx, -6, -20, 2.2f, p.sec);
    rivets(cx, {{18, -15}, {18, 15}, {-20, -12}, {-20, 12}});
}
void tank(Canvas2D& cx, const Pal& p) {
    for (int s : {-1, 1}) {
        part(cx, {{-26, s * 12.f}, {-26, s * 30.f}, {24, s * 30.f}, {28, s * 26.f}, {28, s * 16.f}, {24, s * 12.f}}, ridge(cx, s * 12.f, s * 30.f, "#0b0e14", "#3a4252", "#0b0e14"), p.base, 1.2f);
        for (float x = -22; x <= 22; x += 6) line(cx, {{x, s * 13.f}, {x, s * 29.f}}, "rgba(0,0,0,0.65)", 1.5f);
        for (float x = -20; x <= 24; x += 8) dot(cx, x, s * 21.f, 2.6f, "#8a95aa");
    }
    HullOpt ho; ho.lw = 1.8f; hull(cx, {{26, -14}, {30, -8}, {30, 8}, {26, 14}, {-24, 14}, {-28, 8}, {-28, -8}, {-24, -14}}, p, ho);
    seam(cx, {{-10, -14}, {-10, 14}});
    for (int s : {-1, 1}) vent(cx, -20, s * 7.f, 7, 6, p);
    part(cx, {{18, -3}, {18, 3}, {44, 3}, {44, -3}}, ridge(cx, -3, 3, "#0a0d14", "#b3bdd0", "#0a0d14"), "", .8f);
    part(cx, {{40, -4.2f}, {46, -4.2f}, {46, 4.2f}, {40, 4.2f}}, "#2a3243", "", .8f); dot(cx, 46, 0, 1.6f, p.sec);
    const Pts tur = ngonPts(8, 15, .39f);
    HullOpt h2; h2.hi = p.lt; h2.lw = 1.5f; hull(cx, tur, p, h2);
    line(cx, {{-10, 0}, {10, 0}}, p.sec, 1.4f, .7f);
    canopy(cx, -2, 0, 6, 5, p.glass, mix(p.sec, "#ffffff", .5f));
    rivets(cx, scaled(tur, .8f));
}
void bomber(Canvas2D& cx, const Pal& p) {
    for (int k = 0; k < 8; k++) {
        const float a = k / 8.f * TAU, c = std::cos(a), s = std::sin(a);
        part(cx, {{c * 26 - s * 3, s * 26 + c * 3}, {c * 36, s * 36}, {c * 26 + s * 3, s * 26 - c * 3}}, axial(cx, 26, 36, p.md, p.lt), p.sec, 1);
        halo(cx, c * 36, s * 36, 5, "#ff3a1f", .9f); dot(cx, c * 36, s * 36, 1.7f, "#ffd6a0");
    }
    cx.beginPath(); cx.arc(0, 0, 27, 0, TAU);
    auto g = cx.createRadialGradient(-8, -9, 2, 0, 0, 28); g->addColorStop(0, p.lt); g->addColorStop(.5f, p.md); g->addColorStop(1, p.dk);
    cx.fillStyle = g; cx.fill(); cx.strokeStyle = "rgba(2,5,12,.9)"; cx.lineWidth = 2.6f; cx.stroke(); cx.strokeStyle = p.base; cx.lineWidth = 1.4f; cx.stroke();
    cx.save(); cx.beginPath(); cx.arc(0, 0, 27, 0, TAU); cx.clip();
    for (int k = -3; k < 6; k++) { cx.fillStyle = (k & 1) ? "#ffcc00" : "#14100a"; cx.save(); cx.rotate(-.6f); cx.fillRect(-40, k * 7.f - 3.5f, 80, 7); cx.restore(); }
    cx.restore();
    cx.beginPath(); cx.arc(0, 0, 27, 0, TAU); cx.strokeStyle = "rgba(2,5,12,.9)"; cx.lineWidth = 2; cx.stroke();
    seam(cx, {{-27, 0}, {27, 0}}); seam(cx, {{0, -27}, {0, 27}});
    cx.beginPath(); cx.arc(0, 0, 11, 0, TAU); cx.fillStyle = "#120806"; cx.fill(); cx.strokeStyle = "#9aa4b8"; cx.lineWidth = 2.2f; cx.stroke();
    halo(cx, 0, 0, 14, "#ff3a1f", .9f); dot(cx, 0, 0, 6.5f, "#ff4a2a"); dot(cx, -1.6f, -1.8f, 2.2f, "#ffe0c0");
}
void splitter(Canvas2D& cx, const Pal& p) {
    for (int k = 0; k < 3; k++) {
        const float a = k / 3.f * TAU, c = std::cos(a), s = std::sin(a);
        cx.save(); cx.translate(c * 14, s * 14);
        cx.beginPath(); cx.arc(0, 0, 15, 0, TAU);
        auto g = cx.createRadialGradient(-4, -4, 1, 0, 0, 16); g->addColorStop(0, p.lt); g->addColorStop(.55f, p.md); g->addColorStop(1, p.dk);
        cx.fillStyle = g; cx.fill(); cx.strokeStyle = "rgba(2,5,12,.9)"; cx.lineWidth = 2.6f; cx.stroke(); cx.strokeStyle = p.base; cx.lineWidth = 1.3f; cx.stroke();
        canopy(cx, 2, 0, 6, 5, p.glass, mix(p.sec, "#ffffff", .5f));
        line(cx, {{-12, 0}, {-8, 0}}, p.sec, 1.6f);
        cx.restore();
    }
    for (int k = 0; k < 3; k++) {
        const float a = k / 3.f * TAU + TAU / 6, c = std::cos(a), s = std::sin(a);
        part(cx, {{c * 5 - s * 4, s * 5 + c * 4}, {c * 24, s * 24}, {c * 5 + s * 4, s * 5 - c * 4}}, p.dk, p.sec, .9f);
    }
    cx.beginPath(); cx.arc(0, 0, 8, 0, TAU); cx.fillStyle = p.dk; cx.fill(); cx.strokeStyle = p.sec; cx.lineWidth = 1.6f; cx.stroke();
    halo(cx, 0, 0, 9, p.sec, .9f); dot(cx, 0, 0, 3.2f, "#ffffff");
}
void sniper(Canvas2D& cx, const Pal& p) {
    for (int s : {-1, 1}) {
        const Pts w = {{8, -6}, {-6, -22}, {-20, -22}, {-16, -7}};
        wing(cx, s < 0 ? w : mirror(w), p, s);
        line(cx, {{2, s * 8.f}, {-14, s * 19.f}}, p.sec, 1.5f, .95f);
    }
    engines(cx, {{-16, -4, 7, 5}, {-16, 4, 7, 5}}, p);
    part(cx, {{10, -3.4f}, {48, -2.4f}, {48, 2.4f}, {10, 3.4f}}, ridge(cx, -3.4f, 3.4f, "#0a0d14", "#c4cde0", "#0a0d14"), p.base, 1);
    for (float x = 16; x < 44; x += 8) { part(cx, {{x, -5}, {x + 3, -5}, {x + 3, 5}, {x, 5}}, ridge(cx, -5, 5, p.dk, p.md, p.dk), p.sec, .8f); line(cx, {{x + 1.5f, -4.5f}, {x + 1.5f, 4.5f}}, rgba(p.sec, .9f), .7f); }
    dot(cx, 48, 0, 1.8f, p.sec); halo(cx, 48, 0, 6, p.sec, .6f);
    HullOpt ho; ho.lw = 1.7f; hull(cx, {{14, 0}, {8, -8}, {-8, -10}, {-18, -6}, {-18, 6}, {-8, 10}, {8, 8}}, p, ho);
    seam(cx, {{-4, -10}, {-4, 10}});
    part(cx, {{-2, -13}, {10, -13}, {10, -9}, {-2, -9}}, ridge(cx, -13, -9, "#0a0d14", "#8b96ac", "#0a0d14"), "", .8f);
    eye(cx, 10.5f, -11, 2, "#ff2a3a");
    canopy(cx, 0, 0, 6.5f, 4.6f, p.glass, mix(p.sec, "#ffffff", .5f));
}
void orbiter(Canvas2D& cx, const Pal& p) {
    for (int s : {-1, 1}) {
        line(cx, {{0, s * 10.f}, {0, s * 18.f}}, p.lt, 2);
        part(cx, {{-8, s * 18.f}, {8, s * 18.f}, {8, s * 34.f}, {-8, s * 34.f}}, axial(cx, -8, 8, "#0a1228", "#2a4a9a", "#0a1228"), p.base, 1.1f);
        for (int i = 1; i < 3; i++) line(cx, {{-8, s * (18 + i * 5.3f)}, {8, s * (18 + i * 5.3f)}}, "rgba(160,200,255,.5)", .6f);
        line(cx, {{0, s * 18.f}, {0, s * 34.f}}, "rgba(160,200,255,.5)", .6f);
    }
    cx.beginPath(); cx.arc(0, 0, 17, 0, TAU);
    auto g = cx.createRadialGradient(-5, -6, 1, 0, 0, 18); g->addColorStop(0, p.lt); g->addColorStop(.55f, p.md); g->addColorStop(1, p.dk);
    cx.fillStyle = g; cx.fill(); cx.strokeStyle = "rgba(2,5,12,.9)"; cx.lineWidth = 2.6f; cx.stroke(); cx.strokeStyle = p.base; cx.lineWidth = 1.4f; cx.stroke();
    cx.beginPath(); cx.arc(0, 0, 11, 0, TAU); cx.strokeStyle = rgba(p.sec, .9f); cx.lineWidth = 1.3f; cx.stroke();
    eye(cx, 0, 0, 5, p.sec);
    line(cx, {{14, 0}, {24, 0}}, p.lt, 1.2f); dot(cx, 25, 0, 2, p.sec);
    rivets(cx, {{11, -11}, {-11, -11}, {11, 11}, {-11, 11}});
}
void healer(Canvas2D& cx, const Pal& p) {
    const std::string white = "#eef5f1";
    for (int k = 0; k < 4; k++) {
        const float a = k / 4.f * TAU + PI_ / 4, c = std::cos(a), s = std::sin(a);
        part(cx, {{c * 14 - s * 4, s * 14 + c * 4}, {c * 32 - s * 3, s * 32 + c * 3}, {c * 32 + s * 3, s * 32 - c * 3}, {c * 14 + s * 4, s * 14 - c * 4}}, axial(cx, 14, 32, p.md, p.lt), p.base, 1.1f);
        halo(cx, c * 32, s * 32, 6, p.sec, .8f); dot(cx, c * 32, s * 32, 2.4f, "#ffffff");
    }
    cx.beginPath(); cx.arc(0, 0, 21, 0, TAU);
    auto g = cx.createRadialGradient(-7, -8, 1, 0, 0, 22); g->addColorStop(0, "#ffffff"); g->addColorStop(.6f, white); g->addColorStop(1, p.md);
    cx.fillStyle = g; cx.fill(); cx.strokeStyle = "rgba(2,5,12,.9)"; cx.lineWidth = 2.6f; cx.stroke(); cx.strokeStyle = p.base; cx.lineWidth = 1.5f; cx.stroke();
    cx.beginPath(); cx.arc(0, 0, 17, 0, TAU); cx.strokeStyle = "rgba(0,0,0,.25)"; cx.lineWidth = .8f; cx.stroke();
    part(cx, {{-3.6f, -12}, {3.6f, -12}, {3.6f, -3.6f}, {12, -3.6f}, {12, 3.6f}, {3.6f, 3.6f}, {3.6f, 12}, {-3.6f, 12}, {-3.6f, 3.6f}, {-12, 3.6f}, {-12, -3.6f}, {-3.6f, -3.6f}}, diag(cx, -12, -12, 12, 12, "#7dffb0", p.base, "#1a8a52"), "#0c3a22", 1);
    halo(cx, 0, 0, 10, p.sec, .5f);
    line(cx, {{18, -3}, {18, 3}}, p.sec, 1.6f);
}
void ghost(Canvas2D& cx, const Pal&, bool v) {
    const float ph = v ? 1.3f : 0; const int n = 6; Pts tail;
    for (int i = 0; i <= n; i++) tail.push_back({-22 - std::sin(i * 1.7f + ph) * 3.5f - (float)(i % 2) * 5, -20 + i * (40.f / n)});
    cx.save(); cx.globalAlpha = .92f;
    cx.beginPath(); cx.moveTo(30, 0); cx.bezierCurveTo(26, -16, 12, -26, -4, -24);
    cx.bezierCurveTo(-14, -22, -20, -18, tail[0][0], tail[0][1]);
    for (int i = 1; i <= n; i++) cx.lineTo(tail[i][0], tail[i][1]);
    cx.bezierCurveTo(-20, 18, -14, 22, -4, 24); cx.bezierCurveTo(12, 26, 26, 16, 30, 0); cx.closePath();
    auto g = cx.createLinearGradient(-26, 0, 30, 0); g->addColorStop(0, "rgba(70,70,150,0.8)"); g->addColorStop(.5f, "#b9baf0"); g->addColorStop(1, "#ffffff");
    cx.fillStyle = g; cx.fill(); cx.strokeStyle = "rgba(10,10,40,.85)"; cx.lineWidth = 2.6f; cx.stroke(); cx.strokeStyle = "#e8e8ff"; cx.lineWidth = 1.3f; cx.stroke();
    cx.restore();
    cx.beginPath(); cx.moveTo(22, 0); cx.bezierCurveTo(18, -12, 6, -16, -4, -14); cx.bezierCurveTo(-8, -8, -8, 8, -4, 14); cx.bezierCurveTo(6, 16, 18, 12, 22, 0);
    cx.fillStyle = "rgba(14,12,44,0.92)"; cx.fill(); cx.strokeStyle = "rgba(190,190,255,.7)"; cx.lineWidth = 1; cx.stroke();
    for (int s : {-1, 1}) { halo(cx, 10, s * 6.f, 8, "#7ffff0", .9f); dot(cx, 10, s * 6.f, 2.8f, "#eafffd"); dot(cx, 10.8f, s * 6.f, 1.1f, "#0c2a30"); }
    line(cx, {{-14, -10}, {-24, -14}}, "rgba(255,255,255,.5)", .9f); line(cx, {{-14, 10}, {-24, 14}}, "rgba(255,255,255,.5)", .9f);
}
void elite(Canvas2D& cx, const Pal& p) {
    const std::string gold = "#ffd166";
    for (int s : {-1, 1}) { const Pts w = {{10, -8}, {0, -22}, {-12, -33}, {-22, -26}, {-16, -10}}; WingOpt wo; wo.hasRim = true; wo.rim = gold; wing(cx, s < 0 ? w : mirror(w), p, s, wo); }
    engines(cx, {{-18, -5, 8, 6}, {-18, 5, 8, 6}}, p, "#ffe9a8");
    Pts oct; for (int k = 0; k < 8; k++) { const float a = k / 8.f * TAU + PI_ / 8; const float r = (k & 1) ? 22.f : 27.f; oct.push_back({std::cos(a) * r, std::sin(a) * r}); }
    part(cx, oct, diag(cx, -24, -24, 24, 24, p.lt, p.md, p.dk), gold, 1.8f);
    part(cx, scaled(oct, .66f), diag(cx, -16, -16, 16, 16, p.dk, p.md, p.dk), gold, 1.2f);
    for (auto& q : oct) dot(cx, q[0] * .86f, q[1] * .86f, 1.2f, "#ffe9a8");
    part(cx, {{0, -9}, {9, 0}, {0, 9}, {-9, 0}}, diag(cx, -9, -9, 9, 9, "#fff3b8", gold, "#8a5a08"), "#fff3b8", 1);
    halo(cx, 0, 0, 10, gold, .9f); dot(cx, 0, 0, 3.2f, "#ffffff");
    part(cx, {{28, 0}, {20, -4}, {20, 4}}, axial(cx, 20, 28, gold, "#fff3b8"), "", .8f);
}
void dasher(Canvas2D& cx, const Pal& p) {
    Fighter f; f.hw = 6.5f; f.nose = 40; f.tail = -22;
    f.wing_ = {{6, -5}, {-6, -22}, {-30, -28}, {-20, -8}}; f.stripe = {{0, -8}, {-18, -22}}; f.wingNeon = {{6, -5.5f}, {-6, -22.5f}, {-30, -28}};
    f.engines_ = {{-19, -4, 10, 6}, {-19, 4, 10, 6}}; f.hasEye = true; f.eye_[0] = 10; f.eye_[1] = 2.6f; f.spine = true;
    fighter(cx, p, f);
    part(cx, {{44, 0}, {34, -3.4f}, {34, 3.4f}}, axial(cx, 34, 44, "#6b7488", "#ffffff"), p.sec, 1);
    for (int s : {-1, 1}) { part(cx, {{-2, s * 18.f}, {-14, s * 18.f}, {-14, s * 23.f}, {-2, s * 23.f}}, ridge(cx, s * 18.f, s * 23.f, "#10151f", "#8b96ac", "#10151f"), p.sec, .8f); dot(cx, -14, s * 20.5f, 1.6f, "#ffffff"); }
}
void berserker(Canvas2D& cx, const Pal& p) {
    Pts o; for (int k = 0; k < 10; k++) { const float a = k / 10.f * TAU, rr = (k & 1) ? 22.f : 26.f; o.push_back({std::cos(a) * rr, std::sin(a) * rr}); }
    part(cx, o, diag(cx, -26, -26, 26, 26, p.lt, p.md, p.dk), p.base, 1.8f);
    cx.save(); cx.beginPath(); cx.arc(0, 0, 18, 0, TAU); cx.fillStyle = p.dk; cx.fill(); cx.strokeStyle = p.sec; cx.lineWidth = 1.4f; cx.stroke(); cx.restore();
    const Pts cracks[3] = {{{-4, -16}, {-8, -8}, {-2, -2}}, {{-6, 16}, {-10, 8}, {-4, 3}}, {{-16, -4}, {-9, 0}, {-16, 6}}};
    for (auto& q : cracks) glowLine(cx, q, "#ff3a1a", 1.4f);
    part(cx, {{20, 0}, {8, -10}, {-6, -8}, {-2, 0}, {-6, 8}, {8, 10}}, diag(cx, -6, -10, 20, 10, "#2a0a06", "#120403", "#2a0a06"), p.sec, 1.2f);
    part(cx, {{16, 0}, {6, -6}, {-2, -2}}, "#ff4a1a", "", .6f); part(cx, {{16, 0}, {6, 6}, {-2, 2}}, "#ff4a1a", "", .6f);
    halo(cx, 7, 0, 10, "#ff3a1a", .7f);
    for (int s : {-1, 1}) vent(cx, -16, s * 12.f, 8, 5, p);
    rivets(cx, scaled(o, .86f));
}
}  // namespace

void drawEnemy(Canvas2D& cx, int type, const char* colorHex, float unitScale, bool variant) {
    const Pal p = pal(colorHex);
    cx.save(); cx.scale(unitScale, unitScale);
    switch (type) {
        case 0: chaser(cx, p); break;   case 1: speeder(cx, p); break;  case 2: swarm(cx, p); break;   case 3: shooter(cx, p); break;
        case 4: tank(cx, p); break;     case 5: bomber(cx, p); break;   case 6: splitter(cx, p); break; case 7: berserker(cx, p); break;
        case 8: sniper(cx, p); break;   case 9: orbiter(cx, p); break;  case 10: healer(cx, p); break;  case 11: ghost(cx, p, variant); break;
        case 12: elite(cx, p); break;   case 13: dasher(cx, p); break;  default: break;
    }
    cx.restore();
}
}  // namespace art
