// C++ port of core/skinRenderers.js (the 8 player ships) with additional HD detail layered on the original designs.
#include "ShipArt.h"

#include <functional>
#include "Gfx.h"

namespace art {
using namespace gfx;
namespace {
const float PI_ = 3.14159265f;
Pts inset(const Pts& p, float k) {
    float cx = 0, cy = 0; for (auto& q : p) { cx += q[0]; cy += q[1]; } cx /= p.size(); cy /= p.size();
    Pts o; for (auto& q : p) o.push_back({cx + (q[0] - cx) * k, cy + (q[1] - cy) * k}); return o;
}
// raised armour plate: lighter inset panel + dark groove + bright upper edge
void plate(Canvas2D& cx, const Pts& pts, float k, const Style& fill, const std::string& edge = "rgba(255,255,255,.35)") {
    Pts in = inset(pts, k); path(cx, in); cx.fillStyle = fill; cx.fill();
    cx.lineJoin = Join::Round; cx.strokeStyle = "rgba(0,0,0,.55)"; cx.lineWidth = .7f; cx.stroke();
    cx.strokeStyle = edge; cx.lineWidth = .35f; cx.beginPath(); for (size_t i = 0; i + 1 < in.size() / 2 + 1; i++) { if (i == 0) cx.moveTo(in[i][0], in[i][1]); else cx.lineTo(in[i][0], in[i][1]); } cx.stroke();
}
void both(Canvas2D& cx, const Pts& p, const std::function<void(const Pts&, int)>& f) { f(p, -1); f(mirror(p), 1); }
void bolt(Canvas2D& cx, float x, float y, float r = .55f) {
    dot(cx, x, y, r * 1.3f, "rgba(0,0,0,.5)"); auto g = cx.createRadialGradient(x - r * .3f, y - r * .3f, 0, x, y, r); g->addColorStop(0, "#f2f6fc"); g->addColorStop(1, "#4a5568");
    cx.fillStyle = g; cx.beginPath(); cx.arc(x, y, r, 0, TAU); cx.fill();
}
void vents(Canvas2D& cx, float x, float y, float w, float h, const std::string& glow, int n = 3) {
    cx.fillStyle = "rgba(2,4,10,.9)"; cx.fillRect(x, y, w, h);
    for (int i = 0; i < n; i++) line(cx, {{x + .3f, y + h * (i + 1.f) / (n + 1)}, {x + w - .3f, y + h * (i + 1.f) / (n + 1)}}, rgba(glow, .75f), .3f);
}

void shipDefault(Canvas2D& cx, const std::string& color, const std::string& color2) {
    const std::string steel = "#aab7c9", steelHi = "#eef4fb", steelLo = "#2b3a50", dark = "#0b1422";
    halo(cx, 0, 0, 38, color, .22f);
    nozzle(cx, -12, -6.2f, 8, 6.4f, "#bff8ff", color); nozzle(cx, -12, 6.2f, 8, 6.4f, "#bff8ff", color);
    const Pts wing = {{12, -6}, {-2, -19}, {-9, -29}, {-18, -29}, {-15, -17}, {-14, -7}};
    { auto w1 = cx.createLinearGradient(8, -6, -14, -28); w1->addColorStop(0, steelHi); w1->addColorStop(.5f, steel); w1->addColorStop(1, steelLo); part(cx, wing, w1, color, 1.4f); }
    { auto w2 = cx.createLinearGradient(8, 6, -14, 28); w2->addColorStop(0, steelHi); w2->addColorStop(.5f, steel); w2->addColorStop(1, steelLo); part(cx, mirror(wing), w2, color, 1.4f); }
    for (int s : {-1, 1}) {
        neon(cx, {{11, s * 6.5f}, {-1, s * 18.5f}, {-8, s * 28.f}}, color, 1.5f, 4);
        part(cx, {{-3, s * 17.f}, {-9, s * 25.f}, {-16, s * 25.f}, {-13, s * 16.f}}, rgba(dark, .55f), "", .5f);
        seam(cx, {{2, s * 11.f}, {-13, s * 12.f}});
        // HD: inset armour plates, panel grid, fasteners on the wing
        { auto pg = cx.createLinearGradient(6, 0, -12, 0); pg->addColorStop(0, "rgba(255,255,255,.35)"); pg->addColorStop(1, "rgba(255,255,255,.04)"); Pts pl = {{7, s * 9.f}, {-1, s * 16.f}, {-12, s * 14.f}, {-11, s * 9.f}}; path(cx, pl); cx.fillStyle = pg; cx.fill(); }
        seam(cx, {{-1, s * 16.f}, {-7, s * 10.f}}); seam(cx, {{-5, s * 22.f}, {-12, s * 15.f}});
        for (int k = 0; k < 4; k++) bolt(cx, 2 - k * 3.6f, s * (12.5f + k * 2.6f), .5f);
        part(cx, {{-3, s * 28.f}, {-19, s * 28.f}, {-20, s * 30.2f}, {-19, s * 32.4f}, {-3, s * 32.4f}, {-1, s * 30.2f}}, ridge(cx, s * 28.f, s * 32.4f, "#141d2c", "#9aa8bd", "#141d2c"), color, .7f);
        line(cx, {{-6, s * 30.2f}, {-16, s * 30.2f}}, rgba(color, .9f), .8f); dot(cx, -1.5f, s * 30.2f, 1, color2);
        for (int k = 0; k < 3; k++) line(cx, {{-8 - k * 3.f, s * 28.4f}, {-8 - k * 3.f, s * 32.f}}, "rgba(0,0,0,.45)", .3f);
        navLight(cx, -17, s * 31.f, s < 0 ? "#ff4d4d" : "#4dff88");
        // twin cannon barrels under the nose
        part(cx, {{26, s * 4.2f}, {33, s * 4.4f}, {33, s * 5.6f}, {26, s * 5.8f}}, ridge(cx, s * 4.2f, s * 5.8f, "#0a0d14", "#c4cde0", "#0a0d14"), "", .4f); dot(cx, 33.2f, s * 5.0f, .6f, color);
    }
    const Pts fus = {{34, 0}, {26, -3}, {14, -7}, {-6, -9.5f}, {-17, -8}, {-19, -4}, {-19, 4}, {-17, 8}, {-6, 9.5f}, {14, 7}, {26, 3}};
    part(cx, fus, ridge(cx, -10, 10, steelLo, steelHi, steelLo), color, 1.8f);
    seam(cx, {{14, -7}, {12, 7}}); seam(cx, {{-6, -9.4f}, {-6, 9.4f}}); seam(cx, {{-14, -8.4f}, {-14, 8.4f}}); seam(cx, {{24, -3.4f}, {24, 3.4f}});
    // HD: dorsal plating
    { Pts d = {{12, -5.6f}, {-4, -7.2f}, {-4, 7.2f}, {12, 5.6f}}; auto dg = cx.createLinearGradient(0, -7, 0, 7); dg->addColorStop(0, "rgba(40,60,90,.6)"); dg->addColorStop(.5f, "rgba(255,255,255,.28)"); dg->addColorStop(1, "rgba(40,60,90,.6)"); path(cx, d); cx.fillStyle = dg; cx.fill(); }
    rivets(cx, {{-3, -7.6f}, {-3, 7.6f}, {-10, -7}, {-10, 7}, {17, -5.2f}, {17, 5.2f}, {20, -4.2f}, {20, 4.2f}, {-15, -6}, {-15, 6}});
    neon(cx, {{27, 0}, {14, 0}}, color, 2.2f, 5); neon(cx, {{-8, 0}, {-17, 0}}, color, 2.2f, 5);
    for (int s : {-1, 1}) { part(cx, {{2, s * 6.2f}, {-4, s * 8.f}, {-4, s * 6.f}, {1, s * 4.6f}}, "#06101c", "", .4f); line(cx, {{1, s * 5.4f}, {-3, s * 6.8f}}, rgba(color, .8f), .7f); }
    part(cx, {{34, 0}, {26, -3}, {26, 3}}, ridge(cx, -3, 3, "#0f1826", "#6b7b92", "#0f1826"), "", .8f);
    spec(cx, {{30, -.4f}, {20, -3.2f}, {10, -5.6f}, {20, -2.2f}}, .25f);
    canopy(cx, 6, 0, 8.5f, 4.2f, "#1d6fa8", "#9be7ff");
    line(cx, {{6, -4}, {6, 4}}, "rgba(0,0,0,.5)", .8f); line(cx, {{2, -3.4f}, {2, 3.4f}}, "rgba(0,0,0,.35)", .5f);
    dot(cx, -9, 0, 2, color2); dot(cx, -9, 0, 1, color);
    line(cx, {{-12, -5}, {-12, 5}}, "rgba(255,255,255,.25)", .4f);
}

void shipCrimson(Canvas2D& cx, const std::string& color, const std::string& color2) {
    const std::string red = "#c81e3a", redHi = "#ff7088", redLo = "#3a0612", gold = "#ffd166";
    halo(cx, 0, 0, 42, color, .3f);
    nozzle(cx, -19, -5, 9, 6.4f, "#fff0b0", color); nozzle(cx, -19, 5, 9, 6.4f, "#fff0b0", color);
    for (int s : {-1, 1}) {
        // rear stabiliser fins
        part(cx, {{-12, s * 8.f}, {-24, s * 15.f}, {-27, s * 13.f}, {-20, s * 7.f}}, diag(cx, -12, s * 8.f, -26, s * 14.f, redHi, red, redLo), gold, .8f);
        // main swept blade wing
        const Pts w = {{20, s * 5.f}, {8, s * 12.f}, {-2, s * 26.f}, {-14, s * 38.f}, {-13, s * 27.f}, {-22, s * 25.f}, {-20, s * 14.f}, {-24, s * 9.f}, {-14, s * 6.f}};
        auto g = cx.createLinearGradient(16, s * 6.f, -20, s * 36.f); g->addColorStop(0, redHi); g->addColorStop(.45f, red); g->addColorStop(1, redLo);
        part(cx, w, g, gold, 1.3f);
        part(cx, {{12, s * 8.f}, {2, s * 14.f}, {-6, s * 27.f}, {-10, s * 22.f}, {-10, s * 10.f}}, "rgba(20,4,10,.55)", "", .5f);
        neon(cx, {{19, s * 5.5f}, {8, s * 12.5f}, {-2, s * 26.f}, {-14, s * 37.f}}, gold, 1.4f, 5);
        for (int k = 0; k < 4; k++) { const float t = k / 4.f; const float x = 8 - t * 22, y = s * (13 + t * 24.f); part(cx, {{x, y}, {x - 2.6f, y + s * .8f}, {x - .4f, y + s * 2.8f}}, gold, "", .3f); }
        seam(cx, {{10, s * 9.f}, {-14, s * 12.f}}); seam(cx, {{2, s * 16.f}, {-12, s * 20.f}}); line(cx, {{-6, s * 30.f}, {-16, s * 28.f}}, rgba(color, .7f), .6f);
        for (int k = 0; k < 4; k++) bolt(cx, 6 - k * 5.f, s * (10.f + k * 1.4f), .5f);
        navLight(cx, -14, s * 38.f, s < 0 ? "#ff4d4d" : "#4dff88");
        // under-wing missile
        part(cx, {{22, s * 11.f}, {32, s * 11.4f}, {34, s * 12.4f}, {32, s * 13.4f}, {22, s * 13.8f}}, ridge(cx, s * 11.f, s * 13.8f, "#2a0a12", "#ff9aa8", "#2a0a12"), gold, .5f); dot(cx, 34, s * 12.4f, .8f, color);
    }
    const Pts fus = {{40, 0}, {30, -2.8f}, {18, -6.5f}, {2, -9.5f}, {-14, -9}, {-22, -5}, {-22, 5}, {-14, 9}, {2, 9.5f}, {18, 6.5f}, {30, 2.8f}};
    part(cx, fus, ridge(cx, -10, 10, redLo, redHi, redLo), gold, 1.7f);
    part(cx, {{34, 0}, {18, -3.4f}, {-16, -5}, {-16, 5}, {18, 3.4f}}, ridge(cx, -5, 5, "#14060a", "#5a2a36", "#14060a"), "", .4f);
    seam(cx, {{18, -6.4f}, {16, 6.4f}}); seam(cx, {{2, -9.4f}, {2, 9.4f}}); seam(cx, {{-12, -8.6f}, {-12, 8.6f}});
    neon(cx, {{36, 0}, {22, 0}}, gold, 1.8f, 4); neon(cx, {{-4, 0}, {-18, 0}}, color, 2, 5);
    for (int s : {-1, 1}) { part(cx, {{26, s * 2.f}, {18, s * 5.f}, {10, s * 5.2f}, {18, s * 3.2f}}, "#0a0306", "", .4f); line(cx, {{24, s * 2.6f}, {12, s * 4.6f}}, rgba(color, .8f), .6f); }
    rivets(cx, {{8, -7.6f}, {8, 7.6f}, {-6, -8.2f}, {-6, 8.2f}, {-17, -6}, {-17, 6}}, "rgba(255,230,160,.8)");
    canopy(cx, 12, 0, 9, 3.6f, "#7a1830", "#ffb0a0");
    line(cx, {{12, -3.4f}, {12, 3.4f}}, "rgba(0,0,0,.5)", .6f);
    spec(cx, {{34, -.5f}, {20, -3.2f}, {6, -7.5f}, {18, -2.5f}}, .2f);
    vents(cx, -11, -2.4f, 5, 4.8f, gold, 3);
}

void shipFrost(Canvas2D& cx, const std::string& color, const std::string& color2) {
    const std::string i0 = "#f4fbff", i1 = "#b4e2fa", i2 = "#5aa6d8", i3 = "#143f68";
    halo(cx, 0, 0, 44, color, .34f);
    nozzle(cx, -20, -4.5f, 8, 6, "#e8fbff", "#7fd0ff"); nozzle(cx, -20, 4.5f, 8, 6, "#e8fbff", "#7fd0ff");
    for (int s : {-1, 1}) {
        // three stacked crystal blades per side
        struct B { Pts p; const char* c0; const char* c1; };
        const B bl[3] = {
            {{{12, s * 5.f}, {0, s * 12.f}, {-10, s * 36.f}, {-16, s * 22.f}, {-16, s * 7.f}}, "#e8f8ff", "#3d86bd"},
            {{{16, s * 6.f}, {8, s * 10.f}, {2, s * 27.f}, {-6, s * 14.f}, {-6, s * 6.f}}, "#ffffff", "#7cc0ea"},
            {{{-8, s * 7.f}, {-20, s * 14.f}, {-30, s * 24.f}, {-24, s * 10.f}, {-20, s * 5.f}}, "#bfe6fa", "#2a6aa0"}};
        for (auto& b : bl) { auto g = cx.createLinearGradient(10, s * 6.f, -14, s * 30.f); g->addColorStop(0, b.c0); g->addColorStop(1, b.c1); part(cx, b.p, g, "rgba(255,255,255,.8)", .9f); }
        line(cx, {{10, s * 7.f}, {-6, s * 28.f}}, "rgba(255,255,255,.55)", .5f); line(cx, {{4, s * 9.f}, {-8, s * 22.f}}, "rgba(255,255,255,.35)", .4f); line(cx, {{-12, s * 9.f}, {-24, s * 18.f}}, "rgba(255,255,255,.4)", .4f);
        neon(cx, {{12, s * 5.5f}, {0, s * 12.5f}, {-10, s * 35.5f}}, "#e8fbff", 1.2f, 6);
        dot(cx, -10, s * 36.f, 1.5f, "#ffffff"); halo(cx, -10, s * 36.f, 4, "#9fe0ff", .6f);
    }
    const Pts P = {{38, 0}, {20, -6}, {4, -11}, {-12, -10}, {-22, -5}, {-24, 0}, {-22, 5}, {-12, 10}, {4, 11}, {20, 6}};
    path(cx, P); cx.fillStyle = "#07243d"; cx.fill();
    const std::string tone[10] = {i0, i1, i2, i3, i2, i1, i2, i1, i3, i1};
    for (size_t k = 0; k < P.size(); k++) {
        const auto &a = P[k], &b = P[(k + 1) % P.size()]; const float mx = (a[0] + b[0]) / 2, my = (a[1] + b[1]) / 2;
        auto g = cx.createLinearGradient(2, 0, mx, my); g->addColorStop(0, rgba(tone[(k + 4) % 10], .95f)); g->addColorStop(1, rgba(tone[k], .95f));
        cx.fillStyle = g; path(cx, {{2, 0}, {a[0], a[1]}, {b[0], b[1]}}); cx.fill(); cx.strokeStyle = "rgba(255,255,255,.5)"; cx.lineWidth = .6f; cx.stroke();
    }
    cx.lineJoin = Join::Round; path(cx, P); cx.strokeStyle = "rgba(2,10,24,.9)"; cx.lineWidth = 2.4f; cx.stroke();
    { Pts c2 = P; c2.push_back(P[0]); neon(cx, c2, "#dff6ff", 1.3f, 6); }
    // dorsal ice crest
    part(cx, {{18, 0}, {8, -3}, {-10, -2}, {-18, 0}, {-10, 2}, {8, 3}}, ridge(cx, -3, 3, "#bfe6fa", "#ffffff", "#7cc0ea"), "rgba(255,255,255,.7)", .5f);
    for (float x : {12.f, 2.f, -8.f}) line(cx, {{x, -4.5f}, {x - 2.5f, 0}, {x, 4.5f}}, "rgba(255,255,255,.25)", .4f);
    spec(cx, {{34, -.8f}, {18, -5.5f}, {4, -9.5f}, {16, -3.5f}}, .45f);
    halo(cx, 4, 0, 14, color2, .6f); canopy(cx, 6, 0, 8, 3.6f, "#2a7fb8", "#e8fbff"); dot(cx, 6, 0, 1.6f, "#ffffff");
    halo(cx, -24, 0, 9, "#8ad8ff", .8f); dot(cx, -23, 0, 1.8f, "#ffffff");
}

void shipEmerald(Canvas2D& cx, const std::string& color, const std::string& color2) {
    const std::string g0 = "#0a2a1c", g1 = "#1c7050", g2 = "#46dba0", gold = "#d9b455", goldHi = "#fff0a8";
    halo(cx, 0, 0, 44, color, .3f);
    nozzle(cx, -20, 0, 9, 7.5f, "#e6ffd6", color); nozzle(cx, -18, -9, 8, 5, "#e6ffd6", color); nozzle(cx, -18, 9, 8, 5, "#e6ffd6", color);
    for (int s : {-1, 1}) {
        const Pts w = {{18, s * 7.f}, {6, s * 14.f}, {-6, s * 31.f}, {-20, s * 33.f}, {-24, s * 24.f}, {-18, s * 10.f}};
        auto g = cx.createLinearGradient(14, s * 6.f, -18, s * 32.f); g->addColorStop(0, g2); g->addColorStop(.5f, g1); g->addColorStop(1, g0);
        part(cx, w, g, gold, 1.5f);
        part(cx, {{12, s * 9.f}, {2, s * 15.f}, {-8, s * 27.f}, {-14, s * 24.f}, {-14, s * 11.f}}, "rgba(0,0,0,.28)", "rgba(255,240,170,.45)", .6f);
        seam(cx, {{4, s * 12.f}, {-16, s * 18.f}}); seam(cx, {{-4, s * 22.f}, {-18, s * 28.f}});
        rivets(cx, {{10, s * 11.f}, {-2, s * 19.f}, {-10, s * 26.f}, {-18, s * 30.f}}, "rgba(255,240,170,.85)");
        // heavy gun pod
        part(cx, {{34, s * 15.f}, {-6, s * 15.f}, {-10, s * 17.5f}, {-10, s * 21.5f}, {-6, s * 24.f}, {34, s * 24.f}}, ridge(cx, s * 15.f, s * 24.f, "#06150e", "#6fe7b8", "#06150e"), gold, 1.1f);
        part(cx, {{44, s * 18.2f}, {34, s * 17.f}, {34, s * 22.f}, {44, s * 20.8f}}, ridge(cx, s * 17.f, s * 22.f, "#0a0f0d", "#9aaaa2", "#0a0f0d"), "", .8f);
        line(cx, {{30, s * 19.5f}, {-4, s * 19.5f}}, rgba(color, .9f), 1); for (int k = 0; k < 4; k++) line(cx, {{26 - k * 8.f, s * 15.5f}, {26 - k * 8.f, s * 23.5f}}, "rgba(0,0,0,.45)", .4f);
        rivets(cx, {{30, s * 16.5f}, {18, s * 16.5f}, {6, s * 16.5f}, {30, s * 22.5f}, {18, s * 22.5f}, {6, s * 22.5f}}, "rgba(255,240,170,.8)");
        halo(cx, 44, s * 19.5f, 4, color, .7f); dot(cx, 44, s * 19.5f, 1.1f, color2);
        navLight(cx, -22, s * 32.f, s < 0 ? "#ff4d4d" : "#4dff88");
    }
    const Pts hull = {{36, 0}, {24, -5}, {8, -10}, {-10, -12}, {-22, -8}, {-24, 0}, {-22, 8}, {-10, 12}, {8, 10}, {24, 5}};
    part(cx, hull, ridge(cx, -12, 12, g0, g2, g0), gold, 1.9f);
    const Pts pl = {{28, -3}, {18, -7}, {4, -9}, {4, -2}};
    part(cx, pl, diag(cx, 26, -8, 4, -2, g2, g1, g0), "rgba(255,240,170,.5)", .8f); part(cx, mirror(pl), diag(cx, 26, 8, 4, 2, g2, g1, g0), "rgba(255,240,170,.5)", .8f);
    seam(cx, {{4, -10}, {4, 10}}); seam(cx, {{-12, -11}, {-12, 11}});
    rivets(cx, {{16, -6.5f}, {16, 6.5f}, {-4, -10}, {-4, 10}, {-18, -7}, {-18, 7}}, "rgba(255,240,170,.85)");
    Pts hex; for (int k = 0; k < 6; k++) { const float a = k / 6.f * TAU; hex.push_back({-2 + std::cos(a) * 9.5f, std::sin(a) * 9.5f}); }
    part(cx, hex, diag(cx, -10, -9, 8, 9, goldHi, gold, "#6b5217"), "", 1);
    Pts hex2; for (auto& p : hex) hex2.push_back({-2 + (p[0] + 2) * .68f, p[1] * .68f});
    path(cx, hex2); cx.fillStyle = "#06251a"; cx.fill();
    canopy(cx, -2, 0, 5, 4.4f, "#1fa36f", "#d9ffe9"); dot(cx, -2, 0, 1.2f, "#ffffff");
    part(cx, {{40, 0}, {32, -2.4f}, {32, 2.4f}}, ridge(cx, -2.4f, 2.4f, "#6b5217", goldHi, "#6b5217"), "", .6f);
    spec(cx, {{34, -.4f}, {20, -4.5f}, {6, -9.5f}, {20, -3.2f}}, .22f);
}

void shipGolden(Canvas2D& cx, const std::string& color, const std::string&) {
    const std::string au0 = "#5b3c05", au1 = "#d9a21e", au2 = "#ffe58a", pearl = "#fffaf0", ruby = "#d1203a", sapph = "#2b6fd6";
    halo(cx, 0, 0, 44, color, .34f);
    nozzle(cx, -15, -4.5f, 8, 6, "#fff7d0", color); nozzle(cx, -15, 4.5f, 8, 6, "#fff7d0", color);
    const Pts feathers[3] = {{{10, -6}, {0, -17}, {-12, -33}, {-17, -31}, {-13, -12}}, {{12, -6}, {4, -15}, {-3, -26}, {-8, -24}, {-9, -9}}, {{12, -5}, {6, -11}, {1, -19}, {-3, -17}, {-5, -7}}};
    const std::string fillF[3] = {au0, "#a8730d", au1};
    for (int i = 0; i < 3; i++) for (int s : {-1, 1}) {
        const Pts f = s < 0 ? feathers[i] : mirror(feathers[i]);
        auto g = cx.createLinearGradient(8, s * 6.f, -12, s * 32.f); g->addColorStop(0, au2); g->addColorStop(.5f, i == 2 ? au1 : fillF[i]); g->addColorStop(1, au0);
        part(cx, f, g, i == 0 ? "#fff3b8" : "rgba(255,243,184,.7)", 1.1f);
        // HD: feather vanes
        for (int k = 1; k < 5; k++) { const float t = k / 5.f; line(cx, {{f[0][0] + (f[2][0] - f[0][0]) * t, f[0][1] + (f[2][1] - f[0][1]) * t}, {f[4][0] + (f[3][0] - f[4][0]) * t, f[4][1] + (f[3][1] - f[4][1]) * t}}, "rgba(255,243,184,.28)", .3f); }
    }
    for (int s : {-1, 1}) {
        neon(cx, {{10, s * 6.5f}, {0, s * 17.f}, {-11, s * 32.f}}, "#fff7c8", 1.2f, 5);
        dot(cx, -14, s * 30.f, 1.7f, ruby); dot(cx, -14.4f, s * 30.4f, .7f, "#ffd0d6"); seam(cx, {{2, s * 12.f}, {-8, s * 20.f}});
        halo(cx, -14, s * 30.f, 4, ruby, .5f);
    }
    const Pts fus = {{32, 0}, {24, -3.5f}, {12, -8}, {-8, -10}, {-18, -7}, {-20, 0}, {-18, 7}, {-8, 10}, {12, 8}, {24, 3.5f}};
    part(cx, fus, ridge(cx, -10, 10, au0, au2, au0), "#fff1a8", 1.8f);
    part(cx, {{26, 0}, {14, -4.2f}, {-12, -5.4f}, {-15, 0}, {-12, 5.4f}, {14, 4.2f}}, ridge(cx, -5.4f, 5.4f, "#c7b9a0", pearl, "#c7b9a0"), "rgba(120,80,10,.8)", .9f);
    seam(cx, {{12, -8}, {11, 8}}); seam(cx, {{-6, -10}, {-6, 10}});
    line(cx, {{22, 0}, {-10, 0}}, "rgba(160,110,20,.7)", .8f); line(cx, {{8, -3.4f}, {-2, -4.4f}}, "rgba(160,110,20,.7)", .7f); line(cx, {{8, 3.4f}, {-2, 4.4f}}, "rgba(160,110,20,.7)", .7f);
    // HD: filigree scrollwork on the pearl plate
    for (int s : {-1, 1}) { cx.strokeStyle = "rgba(160,110,20,.55)"; cx.lineWidth = .45f; cx.beginPath(); cx.moveTo(20, s * 1.f); cx.quadraticCurveTo(14, s * 4.f, 8, s * 2.f); cx.quadraticCurveTo(3, s * .2f, -2, s * 2.4f); cx.quadraticCurveTo(-8, s * 4.4f, -11, s * 2.f); cx.stroke(); dot(cx, 8, s * 2.f, .7f, "rgba(160,110,20,.7)"); }
    rivets(cx, {{18, -5.8f}, {18, 5.8f}, {-2, -8.2f}, {-2, 8.2f}, {-13, -5.2f}, {-13, 5.2f}}, "rgba(120,70,0,.7)");
    for (float gx : {-5.f, -10.f}) { halo(cx, gx, 0, 4, ruby, .8f); dot(cx, gx, 0, 1.7f, ruby); dot(cx, gx - .4f, -.4f, .6f, "#ffd0d6"); }
    for (int s : {-1, 1}) { line(cx, {{16, s * 5.4f}, {8, s * 6.6f}}, "#fff3b8", 1); line(cx, {{-3, s * 6.6f}, {-11, s * 6.f}}, "#fff3b8", 1); }
    canopy(cx, 5, 0, 7.5f, 4.6f, sapph, "#bfe0ff"); ellipsePath(cx, 5, 0, 7.5f, 4.6f); cx.strokeStyle = "#ffe58a"; cx.lineWidth = 1; cx.stroke();
    dot(cx, 26, 0, 1.6f, ruby); dot(cx, 25.6f, -.4f, .6f, "#ffd0d6");
    spec(cx, {{30, -.5f}, {18, -3.5f}, {8, -7}, {18, -2.5f}}, .28f);
}

void shipVoid(Canvas2D& cx, const std::string& color, const std::string& color2) {
    const std::string ob0 = "#05020c", ob1 = "#1c0d3a", ob2 = "#4a2a92";
    halo(cx, 0, 0, 46, color, .5f);
    cx.save(); cx.rotate(-.35f);
    auto ring = cx.createLinearGradient(-34, 0, 34, 0); ring->addColorStop(0, rgba(color, 0)); ring->addColorStop(.5f, rgba(color2, .9f)); ring->addColorStop(1, rgba(color, 0));
    cx.strokeStyle = ring; cx.lineWidth = 2.4f; cx.beginPath(); cx.ellipse(0, 0, 33, 10, 0, 0, TAU); cx.stroke();
    cx.strokeStyle = rgba(color, .4f); cx.lineWidth = 5; cx.beginPath(); cx.ellipse(0, 0, 33, 10, 0, .1f, PI_ - .1f); cx.stroke();
    cx.strokeStyle = rgba(color2, .35f); cx.lineWidth = .8f; cx.beginPath(); cx.ellipse(0, 0, 28, 8, 0, 0, TAU); cx.stroke();
    cx.restore();
    for (int s : {-1, 1}) {
        const Pts horn = {{16, s * 6.f}, {6, s * 18.f}, {-8, s * 31.f}, {-17, s * 33.f}, {-9, s * 23.f}, {-12, s * 14.f}, {-4, s * 8.f}};
        auto g = cx.createLinearGradient(10, s * 6.f, -14, s * 32.f); g->addColorStop(0, ob2); g->addColorStop(.5f, ob1); g->addColorStop(1, ob0);
        part(cx, horn, g, color, 1.3f);
        neon(cx, {{15, s * 6.5f}, {6, s * 17.5f}, {-8, s * 30.5f}}, color2, 1.2f, 6);
        line(cx, {{2, s * 12.f}, {-6, s * 20.f}, {-12, s * 27.f}}, rgba(color, .55f), .9f); dot(cx, -15, s * 31.f, 1.4f, color2);
        // HD: obsidian facets + rune glints
        line(cx, {{10, s * 8.f}, {-6, s * 22.f}}, "rgba(180,140,255,.25)", .4f); line(cx, {{4, s * 11.f}, {-10, s * 25.f}}, "rgba(180,140,255,.18)", .4f);
        for (int k = 0; k < 3; k++) { const float t = .25f + k * .22f; dot(cx, 10 - t * 22, s * (8 + t * 22.f), .6f, rgba(color2, .9f)); }
    }
    const Pts body = {{30, 0}, {20, -5}, {4, -10}, {-12, -9}, {-19, -4}, {-19, 4}, {-12, 9}, {4, 10}, {20, 5}};
    part(cx, body, ridge(cx, -10, 10, ob0, ob2, ob0), color, 1.7f);
    seam(cx, {{12, -7}, {12, 7}}); seam(cx, {{-6, -9.8f}, {-6, 9.8f}});
    for (int s : {-1, 1}) { neon(cx, {{-6, s * 5.5f}, {-14, s * 3.8f}}, color2, 1.2f, 4); neon(cx, {{18, s * 2.5f}, {10, s * 5.f}}, color, 1.2f, 4); }
    cx.save(); cx.shadowColor = parseColor(color2); cx.shadowBlur = 8; cx.strokeStyle = rgba(color2, .9f); cx.lineWidth = 1.4f; cx.beginPath(); cx.arc(4, 0, 12.5f, 0, TAU); cx.stroke(); cx.restore();
    auto core = cx.createRadialGradient(4, 0, 1, 4, 0, 11); core->addColorStop(0, "#000000"); core->addColorStop(.7f, "#050110"); core->addColorStop(1, "#1d0b40");
    cx.fillStyle = core; cx.beginPath(); cx.arc(4, 0, 11, 0, TAU); cx.fill();
    cx.lineCap = Cap::Round;
    for (int arm = 0; arm < 3; arm++) { cx.strokeStyle = rgba(color, .85f); cx.lineWidth = 1.5f; cx.beginPath(); for (float t = 0; t <= 1.001f; t += .06f) { const float a = arm * (TAU / 3) + t * 2.4f, r = 3 + t * 8; const float x = 4 + std::cos(a) * r, y = std::sin(a) * r; if (t == 0) cx.moveTo(x, y); else cx.lineTo(x, y); } cx.stroke(); }
    cx.lineCap = Cap::Butt;
    dot(cx, 4, 0, 2.4f, color2); dot(cx, 4, 0, 1, "#ffffff");
    for (int k = 0; k < 8; k++) { const float a = k * TAU / 8; line(cx, {{4 + std::cos(a) * 13.6f, std::sin(a) * 13.6f}, {4 + std::cos(a) * 15.4f, std::sin(a) * 15.4f}}, rgba(color2, .8f), .5f); }
    part(cx, {{34, 0}, {27, -2.6f}, {27, 2.6f}}, ridge(cx, -2.6f, 2.6f, ob0, ob2, ob0), color2, .9f);
    halo(cx, -19, 0, 9, color, .9f); dot(cx, -19, 0, 1.8f, "#ffffff");
    spec(cx, {{28, -.5f}, {16, -4.5f}, {4, -8.5f}, {14, -3.5f}}, .16f);
}

void shipInferno(Canvas2D& cx, const std::string& color, const std::string& color2) {
    const std::string ch0 = "#0e0604", ch1 = "#3a1608", ch2 = "#7a3412", lava = "#ff5a14";
    halo(cx, 0, 0, 44, color, .42f);
    auto fl = cx.createLinearGradient(-16, 0, -42, 0); fl->addColorStop(0, "#ffffff"); fl->addColorStop(.2f, color2); fl->addColorStop(.55f, rgba(color, .8f)); fl->addColorStop(1, rgba(lava, 0));
    cx.fillStyle = fl; cx.beginPath(); cx.moveTo(-15, -6); cx.bezierCurveTo(-26, -7, -32, -3, -42, 0); cx.bezierCurveTo(-32, 3, -26, 7, -15, 6); cx.closePath(); cx.fill();
    cx.fillStyle = rgba("#ffffff", .85f); cx.beginPath(); cx.moveTo(-15, -2.6f); cx.quadraticCurveTo(-24, -2.4f, -30, 0); cx.quadraticCurveTo(-24, 2.4f, -15, 2.6f); cx.closePath(); cx.fill();
    nozzle(cx, -12, -8, 5, 4.4f, "#fff2a0", lava); nozzle(cx, -12, 8, 5, 4.4f, "#fff2a0", lava);
    const Pts wing = {{14, -6}, {4, -15}, {6, -22}, {-2, -22}, {-4, -29}, {-11, -26}, {-15, -33}, {-19, -22}, {-16, -9}};
    for (int s : {-1, 1}) {
        const Pts w = s < 0 ? wing : mirror(wing);
        auto g = cx.createLinearGradient(12, s * 6.f, -16, s * 30.f); g->addColorStop(0, ch2); g->addColorStop(.55f, ch1); g->addColorStop(1, ch0);
        part(cx, w, g, color, 1.3f);
        neon(cx, {{13, s * 6.5f}, {4, s * 14.5f}, {5, s * 21.5f}, {-3, s * 21.5f}, {-5, s * 28.f}, {-11, s * 25.f}}, color2, 1.2f, 6);
        line(cx, {{8, s * 10.f}, {-2, s * 15.f}, {-8, s * 14.f}}, lava, 1.1f, .95f); line(cx, {{-2, s * 18.f}, {-9, s * 20.f}, {-13, s * 27.f}}, lava, 1, .9f); line(cx, {{2, s * 12.f}, {0, s * 19.f}}, color, .9f, .8f);
        halo(cx, -2, s * 16.f, 7, lava, .4f);
        // HD: heat-scarred armour plates + more lava veins + embers
        line(cx, {{10, s * 8.f}, {4, s * 12.f}, {6, s * 17.f}}, rgba(lava, .8f), .6f); line(cx, {{-6, s * 22.f}, {-10, s * 24.f}, {-8, s * 28.f}}, rgba(lava, .8f), .6f);
        for (int k = 0; k < 5; k++) { const float t = (k + .5f) / 5; dot(cx, 10 - t * 24, s * (8 + t * 20.f), .55f, rgba("#ffd27a", .9f)); }
        seam(cx, {{6, s * 10.f}, {-8, s * 18.f}});
    }
    const Pts fus = {{32, 0}, {22, -4}, {8, -9}, {-8, -10.5f}, {-18, -7}, {-18, 7}, {-8, 10.5f}, {8, 9}, {22, 4}};
    part(cx, fus, ridge(cx, -10.5f, 10.5f, ch0, ch2, ch0), color, 1.7f);
    seam(cx, {{12, -8}, {12, 8}}); seam(cx, {{-4, -10.4f}, {-4, 10.4f}});
    for (int s : {-1, 1}) { line(cx, {{26, s * 2.f}, {14, s * 4.6f}, {8, s * 3.f}}, lava, 1.1f, .95f); line(cx, {{-6, s * 8.f}, {-12, s * 6.2f}, {-15, s * 3.f}}, lava, 1, .95f); neon(cx, {{28, s * 1.5f}, {20, s * 4.2f}}, color2, 1.1f, 4); }
    for (int s : {-1, 1}) part(cx, {{20, s * 3.6f}, {27, s * 9.f}, {14, s * 7.2f}}, diag(cx, 14, s * 7.f, 27, s * 9.f, ch2, ch1, ch0), color, .8f);
    rivets(cx, {{16, -6.f}, {16, 6.f}, {-1, -9}, {-1, 9}, {-12, -6.5f}, {-12, 6.5f}}, "rgba(255,150,60,.55)");
    halo(cx, 2, 0, 13, lava, .8f); canopy(cx, 3, 0, 7.5f, 3.8f, "#a8300b", "#ffd27a"); dot(cx, 3, 0, 1.8f, "#ffffff");
    spec(cx, {{30, -.5f}, {18, -3.5f}, {8, -7.5f}, {18, -2.5f}}, .14f);
}

void shipSpectral(Canvas2D& cx, const std::string&, const std::string& color2) {
    const std::string gh0 = "#14143a", gh1 = "#6a6ad0", gh2 = "#e6e6ff", teal = "#6ffff0";
    halo(cx, 0, 0, 46, "#b8b8ff", .38f);
    cx.lineCap = Cap::Round;
    for (int k = -2; k <= 2; k++) {
        auto g = cx.createLinearGradient(-20, 0, -46, 0); g->addColorStop(0, rgba(teal, .75f)); g->addColorStop(1, rgba(gh1, 0));
        cx.strokeStyle = g; cx.lineWidth = 2.2f - std::fabs((float)k) * .4f; cx.beginPath(); cx.moveTo(-20, k * 2.8f); cx.bezierCurveTo(-28, k * 2.8f + 6, -34, k * 2.8f - 6, -45, k * 7.f); cx.stroke();
    }
    cx.lineCap = Cap::Butt;
    for (int s : {-1, 1}) {
        // wraith wing: sharp swept blade with ragged feathered trailing edge
        const Pts w = {{16, s * 4.f}, {6, s * 12.f}, {-6, s * 28.f}, {-14, s * 42.f}, {-16, s * 32.f}, {-22, s * 36.f}, {-22, s * 26.f}, {-28, s * 28.f}, {-26, s * 18.f}, {-32, s * 16.f}, {-22, s * 8.f}};
        cx.save(); cx.globalAlpha = .72f;
        auto g = cx.createLinearGradient(14, s * 4.f, -24, s * 36.f); g->addColorStop(0, gh2); g->addColorStop(.55f, gh1); g->addColorStop(1, rgba(gh0, .5f));
        part(cx, w, g, gh2, 1.2f); cx.restore();
        for (int k = 0; k < 5; k++) { const float t = k / 5.f; line(cx, {{12 - t * 12, s * (6 + t * 8.f)}, {-14 - t * 10, s * (30 + t * 8.f - k * 2.f)}}, rgba("#ffffff", .22f), .3f); }
        neon(cx, {{15, s * 4.5f}, {6, s * 12.5f}, {-6, s * 28.f}, {-14, s * 41.f}}, "#ffffff", 1, 5);
        line(cx, {{8, s * 8.f}, {-8, s * 16.f}, {-26, s * 18.f}}, rgba(teal, .5f), .6f);
        dot(cx, -14, s * 41.f, 1.5f, teal); halo(cx, -14, s * 41.f, 4, teal, .6f); dot(cx, -26, s * 18.f, 1, teal);
    }
    cx.save(); cx.globalAlpha = .93f;
    auto body = cx.createLinearGradient(-24, 0, 34, 0); body->addColorStop(0, rgba(gh0, .85f)); body->addColorStop(.5f, "#4a4aa8"); body->addColorStop(1, gh2);
    cx.fillStyle = body; cx.beginPath(); cx.moveTo(38, 0);
    cx.bezierCurveTo(28, -6, 14, -11, 0, -12); cx.bezierCurveTo(-10, -11, -18, -9, -24, -4); cx.lineTo(-26, 0); cx.lineTo(-24, 4); cx.bezierCurveTo(-18, 9, -10, 11, 0, 12); cx.bezierCurveTo(14, 11, 28, 6, 38, 0);
    cx.closePath(); cx.fill(); cx.strokeStyle = "rgba(8,8,30,.8)"; cx.lineWidth = 2.4f; cx.stroke(); cx.strokeStyle = gh2; cx.lineWidth = 1.2f; cx.stroke(); cx.restore();
    line(cx, {{34, 0}, {-18, 0}}, rgba("#ffffff", .5f), .8f);
    for (int i = 0; i < 5; i++) { const float x = 22 - i * 8; line(cx, {{x, -7.f + i * .9f}, {x - 3.5f, 0}, {x, 7.f - i * .9f}}, rgba("#ffffff", .38f), .7f); }
    spec(cx, {{34, -.6f}, {18, -6}, {4, -10}, {16, -4}}, .3f);
    // skull-like glowing eyes
    for (int s : {-1, 1}) { halo(cx, 18, s * 3.6f, 7, teal, .9f); part(cx, {{24, s * 1.f}, {16, s * 2.2f}, {13, s * 5.f}, {20, s * 5.2f}}, "#eafffd", "", .3f); dot(cx, 19, s * 3.8f, .9f, "#0c2a30"); }
    halo(cx, -12, 0, 8, color2, .6f); dot(cx, -12, 0, 1.8f, "#ffffff");
    for (int s : {-1, 1}) line(cx, {{-20, s * 3.f}, {-30, s * 6.f}, {-38, s * 5.f}}, rgba(teal, .6f), .7f);
}
}  // namespace

void drawShip(Canvas2D& cx, int skin, float unitScale) {
    static const char* kC[8][2] = {{"#52f7ff", "#ffffff"}, {"#ff4d6d", "#ffd166"}, {"#a0d8ff", "#ffffff"}, {"#4dffb8", "#e0ffcc"}, {"#ffd166", "#fff8e0"}, {"#9b6cff", "#e0c8ff"}, {"#ff9f43", "#ffe066"}, {"#e0e0ff", "#ffffff"}};
    if (skin < 0 || skin > 7) skin = 0;
    cx.save(); cx.scale(unitScale, unitScale);
    const std::string c = kC[skin][0], c2 = kC[skin][1];
    switch (skin) {
        case 0: shipDefault(cx, c, c2); break; case 1: shipCrimson(cx, c, c2); break; case 2: shipFrost(cx, c, c2); break; case 3: shipEmerald(cx, c, c2); break;
        case 4: shipGolden(cx, c, c2); break; case 5: shipVoid(cx, c, c2); break; case 6: shipInferno(cx, c, c2); break; default: shipSpectral(cx, c, c2); break;
    }
    cx.restore();
}
}  // namespace art
