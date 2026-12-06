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
    const std::string red = "#d3243f", redHi = "#ff6a7e", redLo = "#4a0818", blk = "#14090d";
    halo(cx, 0, 0, 40, color, .24f);
    nozzle(cx, -15, 0, 9, 9, "#fff0b0", color); nozzle(cx, -12, -7, 6, 4.6f, "#fff0b0", color2); nozzle(cx, -12, 7, 6, 4.6f, "#fff0b0", color2);
    const Pts canard = {{22, -4}, {15, -15}, {10, -15}, {13, -5}};
    part(cx, canard, diag(cx, 20, -4, 10, -15, redHi, red, redLo), color2, 1.1f); part(cx, mirror(canard), diag(cx, 20, 4, 10, 15, redHi, red, redLo), color2, 1.1f);
    const Pts blade = {{16, -7}, {2, -18}, {-6, -36}, {-12, -36}, {-9, -21}, {-14, -9}};
    auto bg = [&](int s) { auto g = cx.createLinearGradient(12, s * 6.f, -10, s * 34.f); g->addColorStop(0, redHi); g->addColorStop(.45f, red); g->addColorStop(1, redLo); return g; };
    part(cx, blade, bg(-1), color2, 1.3f); part(cx, mirror(blade), bg(1), color2, 1.3f);
    for (int s : {-1, 1}) {
        part(cx, {{8, s * 8.f}, {-3, s * 15.f}, {-9, s * 28.f}, {-11, s * 22.f}, {-12, s * 10.f}}, blk, "", .5f);
        neon(cx, {{14, s * 7.5f}, {3, s * 17.f}, {-5, s * 35.f}}, color2, 1.6f, 4);
        for (int k = 0; k < 3; k++) { const float t = k * .28f + .12f, bx = 6 - t * 18, by = s * (12 + t * 24); line(cx, {{bx - 1.6f, by - s * .6f}, {bx + 1.8f, by + s * 2.f}}, color2, 1.2f, .9f); }
        navLight(cx, -9, s * 35.f, s < 0 ? "#ff4d4d" : "#4dff88");
        // HD: blade armour + serrated leading edge + fasteners
        { Pts pl = {{12, s * 9.f}, {2, s * 17.f}, {-5, s * 31.f}, {-8, s * 27.f}, {-10, s * 12.f}}; path(cx, pl); auto pg = cx.createLinearGradient(10, 0, -8, 0); pg->addColorStop(0, "rgba(255,200,210,.35)"); pg->addColorStop(1, "rgba(255,255,255,0)"); cx.fillStyle = pg; cx.fill(); }
        for (int k = 0; k < 5; k++) { const float t = k / 5.f; const float x = 12 - t * 18, y = s * (8 + t * 27.f); part(cx, {{x, y}, {x - 2.2f, y + s * 1.2f}, {x + .6f, y + s * 2.4f}}, "#ffe7a0", "", .3f); }
        seam(cx, {{4, s * 12.f}, {-6, s * 28.f}}); for (int k = 0; k < 4; k++) bolt(cx, 4 - k * 3.f, s * (14.f + k * 5.f), .5f);
        part(cx, {{18, s * 6.f}, {27, s * 7.4f}, {27, s * 8.8f}, {18, s * 8.f}}, ridge(cx, s * 6.f, s * 8.8f, "#0a0d14", "#c4cde0", "#0a0d14"), "", .4f);
    }
    const Pts fus = {{36, 0}, {24, -3.2f}, {8, -8}, {-8, -10}, {-19, -6}, {-19, 6}, {-8, 10}, {8, 8}, {24, 3.2f}};
    part(cx, fus, ridge(cx, -10, 10, redLo, redHi, redLo), color2, 1.6f);
    part(cx, {{30, 0}, {14, -3.5f}, {-16, -4}, {-16, 4}, {14, 3.5f}}, ridge(cx, -4, 4, "#07040a", "#3a2a32", "#07040a"), "", .4f);
    seam(cx, {{8, -7.5f}, {6, 7.5f}}); seam(cx, {{-8, -9.8f}, {-8, 9.8f}});
    for (int k = 0; k < 4; k++) line(cx, {{24 - k * 7.f, -3.f}, {24 - k * 7.f, 3.f}}, "rgba(255,255,255,.1)", .4f);
    neon(cx, {{33, -.9f}, {22, -2.6f}}, color2, 1.3f, 3); neon(cx, {{33, .9f}, {22, 2.6f}}, color2, 1.3f, 3);
    canopy(cx, 11, 0, 8, 2.8f, "#b3402a", "#ffd9a0");
    line(cx, {{-3, -6}, {-12, -3.5f}}, rgba(color2, .9f), 1.1f); line(cx, {{-3, 6}, {-12, 3.5f}}, rgba(color2, .9f), 1.1f);
    spec(cx, {{30, -.5f}, {18, -2.5f}, {4, -6}, {16, -2}}, .18f);
    vents(cx, -12, -2.2f, 5, 4.4f, color2, 3);
}

void shipFrost(Canvas2D& cx, const std::string& color, const std::string& color2) {
    const std::string ice0 = "#f4fbff", ice1 = "#a9dcf7", ice2 = "#4b92c4", ice3 = "#12395e";
    halo(cx, 0, 0, 40, color, .3f);
    auto shard = [&](float a, float r0, float r1, float w, const Style& fill) {
        const float c = std::cos(a), s = std::sin(a);
        part(cx, {{c * r0 - s * w, s * r0 + c * w}, {c * r1, s * r1}, {c * r0 + s * w, s * r0 - c * w}}, fill, rgba("#ffffff", .7f), .8f);
        line(cx, {{c * r0, s * r0}, {c * r1 * .94f, s * r1 * .94f}}, "rgba(255,255,255,.5)", .35f);
    };
    auto sg = diag(cx, -20, -20, 20, 20, ice0, ice1, ice2);
    for (float a : {.85f, -.85f, 2.3f, -2.3f, 1.55f, -1.55f}) shard(a, 17, 30, 3.4f, sg);
    for (float a : {.4f, -.4f, 2.75f, -2.75f}) shard(a, 20, 28, 2, rgba(ice1, .85f));
    for (float a : {1.2f, -1.2f, 2.05f, -2.05f}) shard(a, 22, 33, 1.6f, rgba(ice0, .8f));
    const Pts P = {{34, 0}, {14, -9}, {-2, -17}, {-16, -12}, {-23, 0}, {-16, 12}, {-2, 17}, {14, 9}};
    path(cx, P); cx.fillStyle = "#07243d"; cx.fill();
    const float ctr[2] = {4, 0};
    const std::string tone[8] = {ice0, ice1, ice2, ice3, ice2, ice1, ice0, ice1}; const float alpha[8] = {.95f, .85f, .9f, .9f, .9f, .85f, .9f, .95f};
    for (size_t i = 0; i < P.size(); i++) {
        const auto &a = P[i], &b = P[(i + 1) % P.size()]; const float mid[2] = {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2};
        auto g = cx.createLinearGradient(ctr[0], ctr[1], mid[0], mid[1]); g->addColorStop(0, rgba(tone[(i + 3) % 8], alpha[i])); g->addColorStop(1, rgba(tone[i], alpha[i]));
        cx.fillStyle = g; path(cx, {{ctr[0], ctr[1]}, {a[0], a[1]}, {b[0], b[1]}}); cx.fill(); cx.strokeStyle = "rgba(255,255,255,.55)"; cx.lineWidth = .7f; cx.stroke();
        // HD: facet subdivision
        line(cx, {{(ctr[0] + mid[0]) / 2, (ctr[1] + mid[1]) / 2}, {a[0] * .6f + ctr[0] * .4f, a[1] * .6f + ctr[1] * .4f}}, "rgba(255,255,255,.22)", .3f);
    }
    cx.lineJoin = Join::Round; path(cx, P); cx.strokeStyle = "rgba(2,10,22,.9)"; cx.lineWidth = 2.6f; cx.stroke();
    { Pts c2 = P; c2.push_back(P[0]); neon(cx, c2, "#dff6ff", 1.3f, 6); }
    spec(cx, {{30, -1}, {14, -8}, {4, -9}, {14, -3}}, .4f); spec(cx, {{-4, 15}, {-14, 11}, {-18, 5}, {-8, 8}}, .18f);
    line(cx, {{24, 0}, {4, 0}}, "rgba(255,255,255,.7)", .9f); line(cx, {{-2, -14}, {4, 0}, {-2, 14}}, "rgba(255,255,255,.35)", .8f);
    for (float x : {-10.f, -4.f, 20.f}) line(cx, {{x, -6}, {x + 3, 0}, {x, 6}}, "rgba(255,255,255,.18)", .4f);
    halo(cx, 2, 0, 14, color2, .7f); canopy(cx, 3, 0, 7, 4.4f, "#2a7fb8", "#e8fbff", 0); dot(cx, 3, 0, 1.8f, "#ffffff");
    halo(cx, -23, 0, 9, "#8ad8ff", .8f); dot(cx, -22, 0, 2, "#ffffff");
    for (float yy : {-3.f, 3.f}) halo(cx, -24, yy, 4, "#bfeaff", .6f);
}

void shipEmerald(Canvas2D& cx, const std::string& color, const std::string& color2) {
    const std::string g0 = "#0b2a1d", g1 = "#1a6a49", g2 = "#3fd49a", gold = "#d9b455", goldHi = "#fff0a8";
    halo(cx, 0, 0, 42, color, .26f);
    nozzle(cx, -17, 0, 8, 8, "#e6ffd6", color); nozzle(cx, -15, -10, 6, 5, "#e6ffd6", color); nozzle(cx, -15, 10, 6, 5, "#e6ffd6", color);
    for (int s : {-1, 1}) {
        part(cx, {{24, s * 14.f}, {24, s * 24.f}, {-8, s * 25.f}, {-12, s * 20.f}, {-12, s * 14.f}}, ridge(cx, s * 14.f, s * 25.f, g0, g1, g0), gold, 1.2f);
        part(cx, {{36, s * 17.2f}, {24, s * 17.2f}, {24, s * 19.6f}, {36, s * 19.6f}}, ridge(cx, s * 17.f, s * 20.f, "#0a0f0d", "#8a9a92", "#0a0f0d"), "", .8f);
        dot(cx, 36, s * 18.4f, 1.1f, color2); line(cx, {{22, s * 15.5f}, {-8, s * 15.5f}}, rgba(color, .85f), 1);
        seam(cx, {{10, s * 14.5f}, {10, s * 24.5f}});
        rivets(cx, {{18, s * 22.5f}, {2, s * 23.f}, {-6, s * 22.5f}}, "rgba(255,240,170,.8)");
        // HD: pod plating + coolant vents + muzzle ring
        { Pts pl = {{20, s * 15.f}, {20, s * 23.f}, {-4, s * 24.f}, {-8, s * 19.f}, {-8, s * 15.f}}; path(cx, pl); auto pg = cx.createLinearGradient(0, s * 15.f, 0, s * 24.f); pg->addColorStop(0, "rgba(120,255,200,.25)"); pg->addColorStop(1, "rgba(0,0,0,.2)"); cx.fillStyle = pg; cx.fill(); }
        vents(cx, -9, s * 21.f - (s < 0 ? 0 : 0), 6, 2, color, 2); for (int k = 0; k < 3; k++) line(cx, {{30 + k * 2.f, s * 16.6f}, {30 + k * 2.f, s * 20.2f}}, "rgba(0,0,0,.5)", .35f);
        halo(cx, 36.5f, s * 18.4f, 3.5f, color, .6f);
    }
    const Pts hull = {{28, -5}, {20, -14}, {2, -17}, {-14, -14}, {-20, -6}, {-20, 6}, {-14, 14}, {2, 17}, {20, 14}, {28, 5}};
    part(cx, hull, ridge(cx, -17, 17, g0, g2, g0), gold, 1.9f);
    const Pts plateL = {{26, -4}, {18, -12}, {4, -14}, {4, -3}};
    part(cx, plateL, diag(cx, 24, -12, 4, -3, g2, g1, g0), "rgba(255,240,170,.55)", .9f); part(cx, mirror(plateL), diag(cx, 24, 12, 4, 3, g2, g1, g0), "rgba(255,240,170,.55)", .9f);
    const Pts plateR = {{-2, -14}, {-14, -12}, {-18, -5}, {-2, -4}};
    part(cx, plateR, diag(cx, -2, -14, -18, -4, g1, g0, "#04140d"), "rgba(255,240,170,.4)", .8f); part(cx, mirror(plateR), diag(cx, -2, 14, -18, 4, g1, g0, "#04140d"), "rgba(255,240,170,.4)", .8f);
    seam(cx, {{4, -14.5f}, {4, 14.5f}}); seam(cx, {{-2, -3.5f}, {-2, 3.5f}});
    rivets(cx, {{22, -9}, {22, 9}, {8, -14}, {8, 14}, {-10, -11}, {-10, 11}, {14, -12.5f}, {14, 12.5f}, {-16, -8}, {-16, 8}}, "rgba(255,240,170,.85)");
    for (int s : {-1, 1}) for (int k = 0; k < 4; k++) line(cx, {{16 - k * 2.4f, s * (6.f + k * .4f)}, {14 - k * 2.4f, s * (11.f + k * .8f)}}, "rgba(255,240,170,.25)", .35f);
    cx.save(); cx.shadowColor = parseColor(color); cx.shadowBlur = 8; cx.strokeStyle = rgba(color2, .85f); cx.lineWidth = 2; cx.lineCap = Cap::Round; cx.beginPath(); cx.arc(0, 0, 32, -.72f, .72f); cx.stroke(); cx.restore();
    cx.strokeStyle = rgba(color, .45f); cx.lineWidth = 4; cx.lineCap = Cap::Round; cx.beginPath(); cx.arc(0, 0, 32, -.6f, .6f); cx.stroke(); cx.lineCap = Cap::Butt;
    Pts hex; for (int k = 0; k < 6; k++) { const float a = k / 6.f * TAU; hex.push_back({5 + std::cos(a) * 9.5f, std::sin(a) * 9.5f}); }
    part(cx, hex, diag(cx, -4, -9, 14, 9, goldHi, gold, "#6b5217"), "", 1);
    Pts hex2; for (auto& p : hex) hex2.push_back({5 + (p[0] - 5) * .68f, p[1] * .68f});
    path(cx, hex2); cx.fillStyle = "#06251a"; cx.fill();
    canopy(cx, 5, 0, 5, 4.4f, "#1fa36f", "#d9ffe9");
    part(cx, {{31, 0}, {26, -2.6f}, {26, 2.6f}}, ridge(cx, -2.6f, 2.6f, "#6b5217", goldHi, "#6b5217"), "", .6f);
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
    halo(cx, 0, 0, 44, "#b8b8ff", .35f);
    cx.lineCap = Cap::Round;
    for (int k = -2; k <= 2; k++) {
        auto g = cx.createLinearGradient(-12, 0, -42, 0); g->addColorStop(0, rgba(teal, .8f)); g->addColorStop(1, rgba(gh1, 0));
        cx.strokeStyle = g; cx.lineWidth = 2.4f - std::fabs((float)k) * .45f; cx.beginPath(); cx.moveTo(-14, k * 3.2f); cx.bezierCurveTo(-22, k * 3.2f + 7, -28, k * 3.2f - 7, -41, k * 8.f); cx.stroke();
    }
    cx.lineCap = Cap::Butt;
    for (int s : {-1, 1}) {
        cx.save(); cx.globalAlpha = .62f;
        auto g = cx.createLinearGradient(8, s * 4.f, -18, s * 32.f); g->addColorStop(0, gh2); g->addColorStop(.6f, gh1); g->addColorStop(1, rgba(gh0, .4f));
        cx.fillStyle = g; cx.strokeStyle = gh2; cx.lineWidth = 1.2f;
        cx.beginPath(); cx.moveTo(14, s * 4.f); cx.bezierCurveTo(4, s * 16.f, -4, s * 28.f, -10, s * 34.f); cx.quadraticCurveTo(-12, s * 28.f, -15, s * 29.f); cx.quadraticCurveTo(-16, s * 22.f, -20, s * 22.f);
        cx.quadraticCurveTo(-20, s * 15.f, -24, s * 13.f); cx.quadraticCurveTo(-18, s * 9.f, -14, s * 6.f); cx.closePath(); cx.fill(); cx.stroke(); cx.restore();
        line(cx, {{10, s * 6.f}, {-2, s * 18.f}, {-9, s * 31.f}}, rgba("#ffffff", .8f), .9f); line(cx, {{6, s * 6.f}, {-8, s * 14.f}, {-20, s * 15.f}}, rgba("#ffffff", .55f), .8f); line(cx, {{2, s * 7.f}, {-10, s * 11.f}, {-22, s * 12.f}}, rgba(teal, .5f), .8f);
        dot(cx, -9, s * 33.f, 1.5f, teal);
        // HD: fine membrane veins + glints
        for (int k = 0; k < 5; k++) { const float t = k / 5.f; line(cx, {{8 - t * 16, s * (8 + t * 20.f)}, {-6 - t * 12, s * (12 + t * 18.f)}}, rgba("#ffffff", .22f), .3f); dot(cx, 6 - t * 18, s * (9 + t * 22.f), .5f, rgba(teal, .9f)); }
    }
    cx.save(); cx.globalAlpha = .9f;
    auto body = cx.createLinearGradient(-22, 0, 30, 0); body->addColorStop(0, rgba(gh0, .85f)); body->addColorStop(.5f, "#4a4aa8"); body->addColorStop(1, gh2);
    cx.fillStyle = body; cx.beginPath(); cx.moveTo(32, 0);
    cx.bezierCurveTo(22, -9, 10, -13, -3, -13); cx.bezierCurveTo(-12, -11, -18, -9, -22, -6); cx.bezierCurveTo(-17, -3, -17, 3, -22, 6); cx.bezierCurveTo(-18, 9, -12, 11, -3, 13); cx.bezierCurveTo(10, 13, 22, 9, 32, 0);
    cx.closePath(); cx.fill(); cx.strokeStyle = "rgba(8,8,30,.8)"; cx.lineWidth = 2.6f; cx.stroke(); cx.strokeStyle = gh2; cx.lineWidth = 1.2f; cx.stroke(); cx.restore();
    line(cx, {{28, 0}, {-10, 0}}, rgba("#ffffff", .55f), .9f);
    for (int i = 0; i < 4; i++) { const float x = 16 - i * 8; line(cx, {{x, -6 + i * .8f}, {x - 3, 0}, {x, 6 - i * .8f}}, rgba("#ffffff", .4f), .8f); }
    for (int i = 0; i < 6; i++) { const float x = 22 - i * 5.5f; line(cx, {{x, -9.f + i * .6f}, {x - 2, -6.f}}, rgba("#ffffff", .25f), .35f); line(cx, {{x, 9.f - i * .6f}, {x - 2, 6.f}}, rgba("#ffffff", .25f), .35f); }
    spec(cx, {{28, -.6f}, {14, -7}, {2, -10}, {12, -4}}, .3f);
    for (int s : {-1, 1}) { halo(cx, 14, s * 4.2f, 7, teal, .9f); ellipsePath(cx, 14, s * 4.2f, 3.4f, 1.8f, s * .35f); cx.fillStyle = "#eafffd"; cx.fill(); dot(cx, 14.8f, s * 4.2f, 1, "#0c2a30"); }
    halo(cx, -8, 0, 7, color2, .6f); dot(cx, -8, 0, 1.8f, "#ffffff");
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
