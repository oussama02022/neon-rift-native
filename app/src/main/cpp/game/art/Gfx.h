// Port of window.NEON_GFX (core/skinRenderers.js): shared drawing helpers for the ship / enemy / boss / companion art.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "Canvas2D.h"

namespace art {
using Pts = std::vector<std::array<float, 2>>;
constexpr float TAU = 6.28318530717959f;

namespace gfx {
inline std::array<float, 3> h2r(const std::string& hex) {
    Color c = parseColor(hex); return {c.r * 255.f, c.g * 255.f, c.b * 255.f};
}
inline std::string r2h(float r, float g, float b) {
    auto cv = [](float v) { return (int)std::max(0.f, std::min(255.f, std::round(v))); };
    char buf[16]; std::snprintf(buf, sizeof buf, "#%02x%02x%02x", cv(r), cv(g), cv(b)); return buf;
}
inline std::string rgba(const std::string& hex, float a) {
    auto c = h2r(hex); char buf[64]; std::snprintf(buf, sizeof buf, "rgba(%d,%d,%d,%.4f)", (int)c[0], (int)c[1], (int)c[2], a); return buf;
}
inline std::string mix(const std::string& a, const std::string& b, float t) {
    auto x = h2r(a), y = h2r(b); return r2h(x[0] + (y[0] - x[0]) * t, x[1] + (y[1] - x[1]) * t, x[2] + (y[2] - x[2]) * t);
}
inline std::string lit(const std::string& hex, float f) { return f >= 0 ? mix(hex, "#ffffff", f) : mix(hex, "#000000", -f); }

inline void path(Canvas2D& cx, const Pts& pts) {
    cx.beginPath();
    for (size_t i = 0; i < pts.size(); i++) { if (i == 0) cx.moveTo(pts[i][0], pts[i][1]); else cx.lineTo(pts[i][0], pts[i][1]); }
    cx.closePath();
}
inline Pts mirror(const Pts& pts) { Pts o; for (auto it = pts.rbegin(); it != pts.rend(); ++it) o.push_back({(*it)[0], -(*it)[1]}); return o; }
inline void ellipsePath(Canvas2D& cx, float x, float y, float rx, float ry, float rot = 0) { cx.beginPath(); cx.ellipse(x, y, rx, ry, rot, 0, TAU); }

inline GradientP ridge(Canvas2D& cx, float y0, float y1, const std::string& edge, const std::string& mid, const std::string& edge2 = "") {
    auto g = cx.createLinearGradient(0, y0, 0, y1); g->addColorStop(0, edge); g->addColorStop(.5f, mid); g->addColorStop(1, edge2.empty() ? edge : edge2); return g;
}
inline GradientP axial(Canvas2D& cx, float x0, float x1, const std::string& c0, const std::string& c1, const std::string& c2 = "") {
    auto g = cx.createLinearGradient(x0, 0, x1, 0); g->addColorStop(0, c0); g->addColorStop(c2.empty() ? 1.f : .55f, c1); if (!c2.empty()) g->addColorStop(1, c2); return g;
}
inline GradientP diag(Canvas2D& cx, float x0, float y0, float x1, float y1, const std::string& c0, const std::string& c1, const std::string& c2 = "") {
    auto g = cx.createLinearGradient(x0, y0, x1, y1); g->addColorStop(0, c0); g->addColorStop(c2.empty() ? 1.f : .5f, c1); if (!c2.empty()) g->addColorStop(1, c2); return g;
}

inline void part(Canvas2D& cx, const Pts& pts, const Style& fill, const std::string& rim = "", float lw = 1.6f) {
    path(cx, pts);
    cx.lineJoin = Join::Round;
    cx.fillStyle = fill; cx.fill();
    cx.strokeStyle = "rgba(2,5,12,0.85)"; cx.lineWidth = lw + 1.2f; cx.stroke();
    if (!rim.empty()) { cx.strokeStyle = rim; cx.lineWidth = lw; cx.stroke(); }
}
inline void line(Canvas2D& cx, const Pts& pts, const std::string& col, float w, float alpha = 1) {
    cx.save(); cx.globalAlpha = alpha; cx.strokeStyle = col; cx.lineWidth = w; cx.lineCap = Cap::Round; cx.lineJoin = Join::Round;
    cx.beginPath();
    for (size_t i = 0; i < pts.size(); i++) { if (i == 0) cx.moveTo(pts[i][0], pts[i][1]); else cx.lineTo(pts[i][0], pts[i][1]); }
    cx.stroke(); cx.restore();
}
inline void seam(Canvas2D& cx, const Pts& pts) {
    Pts sh = pts; for (auto& p : sh) p[1] += .7f;
    line(cx, sh, "rgba(255,255,255,0.18)", .7f); line(cx, pts, "rgba(0,0,0,0.5)", .8f);
}
inline void dot(Canvas2D& cx, float x, float y, float r, const Style& col) { cx.fillStyle = col; cx.beginPath(); cx.arc(x, y, r, 0, TAU); cx.fill(); }
inline void rivets(Canvas2D& cx, const Pts& list, const std::string& col = "rgba(0,0,0,0.55)") {
    for (auto& p : list) { dot(cx, p[0], p[1], .9f, col); dot(cx, p[0] - .3f, p[1] - .3f, .4f, "rgba(255,255,255,0.5)"); }
}
inline void neon(Canvas2D& cx, const Pts& pts, const std::string& col, float w, float blur = 5) {
    cx.save(); cx.shadowColor = parseColor(col); cx.shadowBlur = blur; cx.strokeStyle = col; cx.lineWidth = w; cx.lineCap = Cap::Round; cx.lineJoin = Join::Round;
    cx.beginPath();
    for (size_t i = 0; i < pts.size(); i++) { if (i == 0) cx.moveTo(pts[i][0], pts[i][1]); else cx.lineTo(pts[i][0], pts[i][1]); }
    cx.stroke(); cx.restore();
}
inline void halo(Canvas2D& cx, float x, float y, float r, const std::string& col, float a) {
    auto g = cx.createRadialGradient(x, y, 0, x, y, r);
    g->addColorStop(0, rgba(col, a)); g->addColorStop(.5f, rgba(col, a * .4f)); g->addColorStop(1, rgba(col, 0));
    cx.fillStyle = g; cx.beginPath(); cx.arc(x, y, r, 0, TAU); cx.fill();
}
inline void spec(Canvas2D& cx, const Pts& pts, float a = .22f) {
    path(cx, pts); char b[48]; std::snprintf(b, sizeof b, "rgba(255,255,255,%.3f)", a); cx.fillStyle = b; cx.fill();
}
inline void canopy(Canvas2D& cx, float x, float y, float rx, float ry, const std::string& c1, const std::string& c2, float rot = 0) {
    ellipsePath(cx, x, y, rx + 1, ry + 1, rot); cx.fillStyle = "rgba(2,5,12,0.9)"; cx.fill();
    auto g = cx.createLinearGradient(x - rx, y - ry, x + rx * .6f, y + ry);
    g->addColorStop(0, c2); g->addColorStop(.55f, c1); g->addColorStop(1, lit(c1, -.6f));
    ellipsePath(cx, x, y, rx, ry, rot); cx.fillStyle = g; cx.fill();
    cx.save(); ellipsePath(cx, x, y, rx, ry, rot); cx.clip();
    cx.fillStyle = "rgba(255,255,255,0.5)";
    cx.beginPath(); cx.ellipse(x - rx * .25f, y - ry * .45f, rx * .62f, ry * .28f, rot - .15f, 0, TAU); cx.fill();
    cx.fillStyle = "rgba(255,255,255,0.18)";
    cx.beginPath(); cx.ellipse(x + rx * .3f, y + ry * .5f, rx * .35f, ry * .15f, rot, 0, TAU); cx.fill();
    cx.restore();
}
inline void nozzle(Canvas2D& cx, float x, float y, float w, float h, const std::string& hot, const std::string& col) {
    halo(cx, x - w, y, h * 1.6f, col, .5f);
    auto fl = cx.createLinearGradient(x - w, 0, x - w - h * 1.7f, 0);
    fl->addColorStop(0, rgba(hot, .95f)); fl->addColorStop(.35f, rgba(col, .7f)); fl->addColorStop(1, rgba(col, 0));
    cx.fillStyle = fl;
    cx.beginPath(); cx.moveTo(x - w, y - h * .42f); cx.lineTo(x - w - h * 1.7f, y); cx.lineTo(x - w, y + h * .42f); cx.closePath(); cx.fill();
    auto body = cx.createLinearGradient(0, y - h / 2, 0, y + h / 2);
    body->addColorStop(0, "#0d121c"); body->addColorStop(.3f, "#6b788d"); body->addColorStop(.55f, "#2b3445"); body->addColorStop(1, "#090c14");
    cx.fillStyle = body; cx.strokeStyle = "rgba(2,5,12,0.9)"; cx.lineWidth = 1;
    cx.beginPath(); cx.rect(x - w, y - h / 2, w, h); cx.fill(); cx.stroke();
    cx.fillStyle = "rgba(255,255,255,0.25)"; cx.fillRect(x - w * .45f, y - h / 2 + .4f, .9f, h - .8f);
    auto core = cx.createRadialGradient(x - w, y, 0, x - w, y, h * .55f);
    core->addColorStop(0, "#ffffff"); core->addColorStop(.45f, hot); core->addColorStop(1, rgba(col, .2f));
    cx.fillStyle = core; cx.beginPath(); cx.ellipse(x - w, y, h * .2f, h * .46f, 0, 0, TAU); cx.fill();
}
inline void navLight(Canvas2D& cx, float x, float y, const std::string& col) { halo(cx, x, y, 5, col, .9f); dot(cx, x, y, 1.3f, "#ffffff"); }
}  // namespace gfx
}  // namespace art
