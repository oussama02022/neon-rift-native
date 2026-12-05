#include "Canvas2D.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace art {
namespace {
constexpr float kPi = 3.14159265358979f;
constexpr int kSub = 5;  // vertical sub-scanlines per pixel (horizontal coverage is exact)

float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
}  // namespace

Color parseColor(const std::string& s) {
    Color c{0, 0, 0, 1};
    if (s.empty()) return c;
    if (s[0] == '#') {
        auto hx = [](char ch) { return ch >= '0' && ch <= '9' ? ch - '0' : (ch | 32) - 'a' + 10; };
        if (s.size() >= 7) { c.r = (hx(s[1]) * 16 + hx(s[2])) / 255.f; c.g = (hx(s[3]) * 16 + hx(s[4])) / 255.f; c.b = (hx(s[5]) * 16 + hx(s[6])) / 255.f; }
        else if (s.size() >= 4) { c.r = hx(s[1]) / 15.f; c.g = hx(s[2]) / 15.f; c.b = hx(s[3]) / 15.f; }
        return c;
    }
    if (s.compare(0, 3, "rgb") == 0) {
        float v[4] = {0, 0, 0, 1}; int n = 0;
        const char* p = s.c_str() + s.find('(') + 1;
        while (*p && n < 4) { char* e; v[n++] = std::strtof(p, &e); p = e; while (*p == ',' || *p == ' ' || *p == '/') p++; if (*p == ')') break; }
        c.r = v[0] / 255.f; c.g = v[1] / 255.f; c.b = v[2] / 255.f; c.a = v[3];
        return c;
    }
    if (s == "white") return {1, 1, 1, 1};
    if (s == "transparent") return {0, 0, 0, 0};
    return c;  // black
}

void Gradient::addColorStop(float t, const std::string& c) {
    Color col = parseColor(c);
    auto it = stops.begin();
    while (it != stops.end() && it->first <= t) ++it;
    stops.insert(it, {t, col});
}

Color Gradient::at(float t) const {
    if (stops.empty()) return {0, 0, 0, 0};
    if (t <= stops.front().first) return stops.front().second;
    if (t >= stops.back().first) return stops.back().second;
    for (size_t i = 1; i < stops.size(); i++) {
        if (t <= stops[i].first) {
            const auto &a = stops[i - 1], &b = stops[i];
            const float k = b.first > a.first ? (t - a.first) / (b.first - a.first) : 1;
            return {a.second.r + (b.second.r - a.second.r) * k, a.second.g + (b.second.g - a.second.g) * k, a.second.b + (b.second.b - a.second.b) * k, a.second.a + (b.second.a - a.second.a) * k};
        }
    }
    return stops.back().second;
}

Canvas2D::Canvas2D(int w, int h) : w_(w), h_(h), px_((size_t)w * h * 4, 0.f) {}

void Canvas2D::toRGBA8(uint8_t* out, bool premultiplied) const {
    for (int i = 0; i < w_ * h_; i++) {
        const float* s = &px_[(size_t)i * 4];
        const float a = clamp01(s[3]);
        for (int c = 0; c < 3; c++) {
            float v = premultiplied ? s[c] : (a > 1e-5f ? s[c] / a : 0);
            out[i * 4 + c] = (uint8_t)(clamp01(v) * 255.f + .5f);
        }
        out[i * 4 + 3] = (uint8_t)(a * 255.f + .5f);
    }
}

void Canvas2D::rotate(float ang) {
    const float c = std::cos(ang), s = std::sin(ang);
    const float a = m.a * c + m.c * s, b = m.b * c + m.d * s, cc = m.c * c - m.a * s, d = m.d * c - m.b * s;
    m.a = a; m.b = b; m.c = cc; m.d = d;
}

GradientP Canvas2D::createLinearGradient(float x0, float y0, float x1, float y1) const {
    auto g = std::make_shared<Gradient>(); g->x0 = x0; g->y0 = y0; g->x1 = x1; g->y1 = y1; return g;
}
GradientP Canvas2D::createRadialGradient(float x0, float y0, float r0, float x1, float y1, float r1) const {
    auto g = std::make_shared<Gradient>(); g->radial = true; g->x0 = x0; g->y0 = y0; g->r0 = r0; g->x1 = x1; g->y1 = y1; g->r1 = r1; return g;
}

// ------------------------------------------------------------------ path building (points stored in device space)
void Canvas2D::addPt(float x, float y) {
    float dx, dy; devPt(x, y, dx, dy);
    if (sub_.empty() || sub_.back().closed) sub_.push_back({});
    sub_.back().p.push_back({dx, dy});
}
void Canvas2D::moveTo(float x, float y) { sub_.push_back({}); float dx, dy; devPt(x, y, dx, dy); sub_.back().p.push_back({dx, dy}); }
void Canvas2D::lineTo(float x, float y) { if (sub_.empty()) { moveTo(x, y); return; } if (sub_.back().closed) { auto p0 = sub_.back().p.front(); sub_.push_back({}); sub_.back().p.push_back(p0); } addPt(x, y); }
void Canvas2D::closePath() { if (!sub_.empty()) sub_.back().closed = true; }

void Canvas2D::ellipse(float x, float y, float rx, float ry, float rot, float a0, float a1, bool ccw) {
    float da = a1 - a0;
    if (!ccw) { if (da >= 2 * kPi) da = 2 * kPi; else while (da < 0) da += 2 * kPi; }
    else { if (da <= -2 * kPi) da = -2 * kPi; else while (da > 0) da -= 2 * kPi; }
    const float sc = std::sqrt(std::fabs(m.a * m.d - m.b * m.c));
    const int n = std::clamp((int)(std::fabs(da) / (2 * kPi) * std::max(rx, ry) * sc * 1.6f) + 6, 8, 160);
    const float cr = std::cos(rot), sr = std::sin(rot);
    for (int i = 0; i <= n; i++) {
        const float a = a0 + da * i / n, ex = std::cos(a) * rx, ey = std::sin(a) * ry;
        const float px = x + ex * cr - ey * sr, py = y + ex * sr + ey * cr;
        if (i == 0) { if (!sub_.empty() && !sub_.back().closed && !sub_.back().p.empty()) lineTo(px, py); else moveTo(px, py); }
        else addPt(px, py);
    }
}
void Canvas2D::arc(float x, float y, float r, float a0, float a1, bool ccw) { ellipse(x, y, r, r, 0, a0, a1, ccw); }
void Canvas2D::rect(float x, float y, float w, float h) {
    moveTo(x, y); addPt(x + w, y); addPt(x + w, y + h); addPt(x, y + h); closePath();
}
void Canvas2D::quadraticCurveTo(float cx, float cy, float x, float y) {
    if (sub_.empty()) moveTo(cx, cy);
    const auto p0 = sub_.back().p.back();
    Mat inv; { const float det = m.a * m.d - m.b * m.c; inv.a = m.d / det; inv.b = -m.b / det; inv.c = -m.c / det; inv.d = m.a / det; inv.e = -(inv.a * m.e + inv.c * m.f); inv.f = -(inv.b * m.e + inv.d * m.f); }
    const float ux = inv.a * p0[0] + inv.c * p0[1] + inv.e, uy = inv.b * p0[0] + inv.d * p0[1] + inv.f;
    const float sc = std::sqrt(std::fabs(m.a * m.d - m.b * m.c));
    const int n = std::clamp((int)((std::fabs(cx - ux) + std::fabs(cy - uy) + std::fabs(x - cx) + std::fabs(y - cy)) * sc * .6f) + 6, 8, 64);
    for (int i = 1; i <= n; i++) { const float t = (float)i / n, u = 1 - t; addPt(u * u * ux + 2 * u * t * cx + t * t * x, u * u * uy + 2 * u * t * cy + t * t * y); }
}
void Canvas2D::bezierCurveTo(float c1x, float c1y, float c2x, float c2y, float x, float y) {
    if (sub_.empty()) moveTo(c1x, c1y);
    const auto p0 = sub_.back().p.back();
    const float det = m.a * m.d - m.b * m.c;
    const float ia = m.d / det, ib = -m.b / det, ic = -m.c / det, id = m.a / det, ie = -(ia * m.e + ic * m.f), iff = -(ib * m.e + id * m.f);
    const float ux = ia * p0[0] + ic * p0[1] + ie, uy = ib * p0[0] + id * p0[1] + iff;
    const float sc = std::sqrt(std::fabs(det));
    const int n = std::clamp((int)((std::fabs(c1x - ux) + std::fabs(c1y - uy) + std::fabs(c2x - c1x) + std::fabs(c2y - c1y) + std::fabs(x - c2x) + std::fabs(y - c2y)) * sc * .5f) + 8, 10, 80);
    for (int i = 1; i <= n; i++) {
        const float t = (float)i / n, u = 1 - t;
        addPt(u * u * u * ux + 3 * u * u * t * c1x + 3 * u * t * t * c2x + t * t * t * x, u * u * u * uy + 3 * u * u * t * c1y + 3 * u * t * t * c2y + t * t * t * y);
    }
}

// ------------------------------------------------------------------ rasterizer (non-zero winding, exact horizontal / 5x vertical coverage)
Canvas2D::Mask Canvas2D::rasterize(const std::vector<Poly>& polys, int W, int H) {
    Mask mk;
    float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
    for (const Poly& p : polys) for (auto& q : p.p) { minx = std::min(minx, q[0]); maxx = std::max(maxx, q[0]); miny = std::min(miny, q[1]); maxy = std::max(maxy, q[1]); }
    if (minx > maxx) return mk;
    const int x0 = std::max(0, (int)std::floor(minx)), x1 = std::min(W, (int)std::ceil(maxx) + 1), y0 = std::max(0, (int)std::floor(miny)), y1 = std::min(H, (int)std::ceil(maxy) + 1);
    if (x1 <= x0 || y1 <= y0) return mk;
    mk.x0 = x0; mk.y0 = y0; mk.w = x1 - x0; mk.h = y1 - y0; mk.a.assign((size_t)mk.w * mk.h, 0.f);
    const int rows = mk.h * kSub;
    std::vector<std::vector<std::pair<float, int>>> cross(rows);
    for (const Poly& p : polys) {
        const size_t n = p.p.size();
        if (n < 2) continue;
        for (size_t i = 0; i < n; i++) {
            const auto &a = p.p[i], &b = p.p[(i + 1) % n];
            float ax = a[0], ay = a[1], bx = b[0], by = b[1];
            if (ay == by) continue;
            int dir = 1;
            if (ay > by) { std::swap(ax, bx); std::swap(ay, by); dir = -1; }
            const int s0 = std::max(0, (int)std::ceil((ay - y0) * kSub - .5f)), s1 = std::min(rows - 1, (int)std::ceil((by - y0) * kSub - .5f) - 1);
            for (int s = s0; s <= s1; s++) {
                const float y = y0 + (s + .5f) / kSub;
                cross[s].push_back({ax + (bx - ax) * (y - ay) / (by - ay), dir});
            }
        }
    }
    const float wgt = 1.0f / kSub;
    for (int s = 0; s < rows; s++) {
        auto& cr = cross[s];
        if (cr.size() < 2) continue;
        std::sort(cr.begin(), cr.end());
        float* row = &mk.a[(size_t)(s / kSub) * mk.w];
        int wind = 0;
        for (size_t i = 0; i + 1 < cr.size(); i++) {
            wind += cr[i].second;
            if (wind == 0) continue;
            float xa = std::max(cr[i].first - x0, 0.f), xb = std::min(cr[i + 1].first - x0, (float)mk.w);
            if (xb <= xa) continue;
            const int ia = (int)xa, ib = std::min((int)xb, mk.w - 1);
            if (ia == ib) row[ia] += (xb - xa) * wgt;
            else {
                row[ia] += (ia + 1 - xa) * wgt;
                for (int k = ia + 1; k < ib; k++) row[k] += wgt;
                row[ib] += (xb - ib) * wgt;
            }
        }
    }
    for (float& v : mk.a) v = clamp01(v);
    return mk;
}

// ------------------------------------------------------------------ stroker (pieces are unioned by the non-zero rule)
static void circlePoly(std::vector<std::array<float, 2>>& out, float cx, float cy, float r) {
    const int n = std::clamp((int)(r * 4), 8, 40);
    for (int i = 0; i < n; i++) { const float a = 2 * kPi * i / n; out.push_back({cx + std::cos(a) * r, cy + std::sin(a) * r}); }
}
static void orient(std::vector<std::array<float, 2>>& p) {
    float area = 0;
    for (size_t i = 0; i < p.size(); i++) { const auto &a = p[i], &b = p[(i + 1) % p.size()]; area += a[0] * b[1] - b[0] * a[1]; }
    if (area < 0) std::reverse(p.begin(), p.end());
}

std::vector<Canvas2D::Poly> Canvas2D::strokePolys() const {
    std::vector<Poly> out;
    const float sc = std::sqrt(std::fabs(m.a * m.d - m.b * m.c));
    const float hw = std::max(lineWidth * sc * .5f, .05f);
    std::vector<SubPath> src = sub_;
    if (!dash.empty()) {  // dash on the flattened device path (lengths in user units * scale)
        std::vector<SubPath> d;
        float total = 0; for (float v : dash) total += v;
        if (total > 0) {
            for (const SubPath& sp : src) {
                std::vector<std::array<float, 2>> pts = sp.p;
                if (sp.closed && pts.size() > 1) pts.push_back(pts.front());
                size_t di = 0; float rem = dash[0] * sc; bool on = true;
                SubPath cur;
                if (!pts.empty()) cur.p.push_back(pts[0]);
                for (size_t i = 1; i < pts.size(); i++) {
                    float ax = pts[i - 1][0], ay = pts[i - 1][1]; const float bx = pts[i][0], by = pts[i][1];
                    float len = std::hypot(bx - ax, by - ay);
                    while (len > rem) {
                        const float t = rem / len; ax += (bx - ax) * t; ay += (by - ay) * t; len -= rem;
                        if (on) { cur.p.push_back({ax, ay}); d.push_back(cur); cur = {}; } else cur.p = {{ax, ay}};
                        on = !on; di = (di + 1) % dash.size(); rem = std::max(dash[di] * sc, .01f);
                    }
                    rem -= len;
                    if (on) cur.p.push_back({bx, by});
                }
                if (on && cur.p.size() > 1) d.push_back(cur);
            }
            src = d;
        }
    }
    for (const SubPath& sp : src) {
        std::vector<std::array<float, 2>> pts;
        for (auto& q : sp.p) if (pts.empty() || std::hypot(q[0] - pts.back()[0], q[1] - pts.back()[1]) > 1e-3f) pts.push_back(q);
        bool closed = sp.closed;
        if (closed && pts.size() > 1 && std::hypot(pts.front()[0] - pts.back()[0], pts.front()[1] - pts.back()[1]) < 1e-3f) pts.pop_back();
        if (pts.empty()) continue;
        if (pts.size() == 1) { if (lineCap == Cap::Round) { Poly p; circlePoly(p.p, pts[0][0], pts[0][1], hw); out.push_back(p); } continue; }
        const size_t n = pts.size(), segs = closed ? n : n - 1;
        auto nrm = [&](size_t i, float& nx, float& ny, float& dx, float& dy) {
            const auto &a = pts[i], &b = pts[(i + 1) % n]; dx = b[0] - a[0]; dy = b[1] - a[1];
            const float l = std::hypot(dx, dy); dx /= l; dy /= l; nx = -dy; ny = dx;
        };
        for (size_t i = 0; i < segs; i++) {
            float nx, ny, dx, dy; nrm(i, nx, ny, dx, dy);
            auto a = pts[i], b = pts[(i + 1) % n];
            if (!closed && lineCap == Cap::Square) { if (i == 0) { a[0] -= dx * hw; a[1] -= dy * hw; } if (i == segs - 1) { b[0] += dx * hw; b[1] += dy * hw; } }
            Poly p; p.p = {{a[0] + nx * hw, a[1] + ny * hw}, {b[0] + nx * hw, b[1] + ny * hw}, {b[0] - nx * hw, b[1] - ny * hw}, {a[0] - nx * hw, a[1] - ny * hw}};
            orient(p.p); out.push_back(p);
        }
        // joins
        const size_t j0 = closed ? 0 : 1, j1 = closed ? n : n - 1;
        for (size_t j = j0; j < j1; j++) {
            float n1x, n1y, d1x, d1y, n2x, n2y, d2x, d2y;
            nrm((j + n - 1) % n, n1x, n1y, d1x, d1y); nrm(j, n2x, n2y, d2x, d2y);
            const float cross = d1x * d2y - d1y * d2x;
            if (std::fabs(cross) < 1e-4f && d1x * d2x + d1y * d2y > 0) continue;
            if (lineJoin == Join::Round) { Poly p; circlePoly(p.p, pts[j][0], pts[j][1], hw); out.push_back(p); continue; }
            const float sgn = cross > 0 ? -1.f : 1.f;  // outer side
            const float ax = pts[j][0] + n1x * hw * sgn, ay = pts[j][1] + n1y * hw * sgn, bx = pts[j][0] + n2x * hw * sgn, by = pts[j][1] + n2y * hw * sgn;
            Poly p; p.p = {{pts[j][0], pts[j][1]}, {ax, ay}};
            if (lineJoin == Join::Miter) {
                const float cosHalf = std::sqrt(std::max(0.f, (1 + (d1x * d2x + d1y * d2y)) * .5f));  // cos of half the turning angle
                if (cosHalf > 1e-3f && 1.f / cosHalf <= miterLimit) {
                    const float mx = (n1x + n2x) * sgn, my = (n1y + n2y) * sgn, ml = std::hypot(mx, my);
                    if (ml > 1e-4f) { const float k = hw / cosHalf / ml; p.p.push_back({pts[j][0] + mx * k, pts[j][1] + my * k}); }
                }
            }
            p.p.push_back({bx, by}); orient(p.p); out.push_back(p);
        }
        if (!closed && lineCap == Cap::Round) for (size_t e : {(size_t)0, n - 1}) { Poly p; circlePoly(p.p, pts[e][0], pts[e][1], hw); out.push_back(p); }
    }
    return out;
}

// ------------------------------------------------------------------ painting
Color Canvas2D::paintAt(const Style& st, float px, float py, const Mat& inv) const {
    if (!st.grad) return st.c;
    const float ux = inv.a * px + inv.c * py + inv.e, uy = inv.b * px + inv.d * py + inv.f;
    const Gradient& g = *st.g;
    if (!g.radial) {
        const float dx = g.x1 - g.x0, dy = g.y1 - g.y0, l2 = dx * dx + dy * dy;
        return l2 > 0 ? g.at(((ux - g.x0) * dx + (uy - g.y0) * dy) / l2) : g.at(0);
    }
    const float cdx = g.x1 - g.x0, cdy = g.y1 - g.y0, dr = g.r1 - g.r0, pdx = ux - g.x0, pdy = uy - g.y0;
    const float a = cdx * cdx + cdy * cdy - dr * dr, b = pdx * cdx + pdy * cdy + g.r0 * dr, c = pdx * pdx + pdy * pdy - g.r0 * g.r0;
    float s;
    if (std::fabs(a) < 1e-6f) { if (std::fabs(b) < 1e-9f) return {0, 0, 0, 0}; s = c / (2 * b); if (g.r0 + s * dr < 0) return {0, 0, 0, 0}; }
    else {
        const float disc = b * b - a * c;
        if (disc < 0) return {0, 0, 0, 0};
        const float sq = std::sqrt(disc), s1 = (b + sq) / a, s2 = (b - sq) / a;
        const float hi = std::max(s1, s2), lo = std::min(s1, s2);
        if (g.r0 + hi * dr >= 0) s = hi; else if (g.r0 + lo * dr >= 0) s = lo; else return {0, 0, 0, 0};
    }
    return g.at(s);
}

void Canvas2D::applyShadow(const Mask& mk, const Style& st) {
    if (shadowBlur <= 0 || shadowColor.a <= 0.001f || mk.a.empty()) return;
    const float sigma = shadowBlur * .5f;
    const int pad = (int)std::ceil(sigma * 3) + 1;
    const int x0 = std::max(0, mk.x0 - pad), y0 = std::max(0, mk.y0 - pad), x1 = std::min(w_, mk.x0 + mk.w + pad), y1 = std::min(h_, mk.y0 + mk.h + pad);
    const int W = x1 - x0, H = y1 - y0;
    if (W <= 0 || H <= 0) return;
    std::vector<float> a((size_t)W * H, 0.f), tmp((size_t)W * H, 0.f);
    Mat inv; { const float det = m.a * m.d - m.b * m.c; inv.a = m.d / det; inv.b = -m.b / det; inv.c = -m.c / det; inv.d = m.a / det; inv.e = -(inv.a * m.e + inv.c * m.f); inv.f = -(inv.b * m.e + inv.d * m.f); }
    for (int y = 0; y < mk.h; y++) for (int x = 0; x < mk.w; x++) {
        const float cv = mk.a[(size_t)y * mk.w + x]; if (cv <= 0) continue;
        const float pa = paintAt(st, mk.x0 + x + .5f, mk.y0 + y + .5f, inv).a;
        a[(size_t)(mk.y0 + y - y0) * W + (mk.x0 + x - x0)] = cv * pa;
    }
    // three box blurs ~ gaussian
    const int r = std::max(1, (int)std::round(sigma * 1.1f));
    auto boxH = [&](std::vector<float>& s, std::vector<float>& d) {
        for (int y = 0; y < H; y++) {
            float acc = 0; const float* row = &s[(size_t)y * W]; float* o = &d[(size_t)y * W];
            for (int x = -r; x <= r; x++) if (x >= 0 && x < W) acc += row[x];
            for (int x = 0; x < W; x++) { o[x] = acc / (2 * r + 1); const int add = x + r + 1, rem = x - r; if (add < W) acc += row[add]; if (rem >= 0) acc -= row[rem]; }
        }
    };
    auto boxV = [&](std::vector<float>& s, std::vector<float>& d) {
        for (int x = 0; x < W; x++) {
            float acc = 0;
            for (int y = -r; y <= r; y++) if (y >= 0 && y < H) acc += s[(size_t)y * W + x];
            for (int y = 0; y < H; y++) { d[(size_t)y * W + x] = acc / (2 * r + 1); const int add = y + r + 1, rem = y - r; if (add < H) acc += s[(size_t)add * W + x]; if (rem >= 0) acc -= s[(size_t)rem * W + x]; }
        }
    };
    for (int pass = 0; pass < 3; pass++) { boxH(a, tmp); boxV(tmp, a); }
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        float al = a[(size_t)y * W + x] * shadowColor.a * globalAlpha; if (al <= 0.0005f) continue;
        if (clipMask) al *= (*clipMask)[(size_t)(y0 + y) * w_ + x0 + x];
        float* d = &px_[((size_t)(y0 + y) * w_ + x0 + x) * 4];
        if (lighter) { d[0] += shadowColor.r * al; d[1] += shadowColor.g * al; d[2] += shadowColor.b * al; d[3] = std::min(1.f, d[3] + al); }
        else { const float k = 1 - al; d[0] = shadowColor.r * al + d[0] * k; d[1] = shadowColor.g * al + d[1] * k; d[2] = shadowColor.b * al + d[2] * k; d[3] = al + d[3] * k; }
    }
}

void Canvas2D::paintMask(const Mask& mk, const Style& st) {
    if (mk.a.empty()) return;
    applyShadow(mk, st);
    Mat inv; { const float det = m.a * m.d - m.b * m.c; inv.a = m.d / det; inv.b = -m.b / det; inv.c = -m.c / det; inv.d = m.a / det; inv.e = -(inv.a * m.e + inv.c * m.f); inv.f = -(inv.b * m.e + inv.d * m.f); }
    for (int y = 0; y < mk.h; y++) for (int x = 0; x < mk.w; x++) {
        float cv = mk.a[(size_t)y * mk.w + x]; if (cv <= 0.0005f) continue;
        const int X = mk.x0 + x, Y = mk.y0 + y;
        if (clipMask) cv *= (*clipMask)[(size_t)Y * w_ + X];
        const Color c = st.grad ? paintAt(st, X + .5f, Y + .5f, inv) : st.c;
        const float al = c.a * cv * globalAlpha; if (al <= 0.0005f) continue;
        float* d = &px_[((size_t)Y * w_ + X) * 4];
        if (lighter) { d[0] += c.r * al; d[1] += c.g * al; d[2] += c.b * al; d[3] = std::min(1.f, d[3] + al); }
        else { const float k = 1 - al; d[0] = c.r * al + d[0] * k; d[1] = c.g * al + d[1] * k; d[2] = c.b * al + d[2] * k; d[3] = al + d[3] * k; }
    }
}

void Canvas2D::fill() {
    std::vector<Poly> polys;
    for (const SubPath& s : sub_) if (s.p.size() >= 3) polys.push_back({s.p});
    paintMask(rasterize(polys, w_, h_), fillStyle);
}
void Canvas2D::stroke() { paintMask(rasterize(strokePolys(), w_, h_), strokeStyle); }

void Canvas2D::clip() {
    std::vector<Poly> polys;
    for (const SubPath& s : sub_) if (s.p.size() >= 3) polys.push_back({s.p});
    Mask mk = rasterize(polys, w_, h_);
    auto nc = std::make_shared<std::vector<float>>((size_t)w_ * h_, 0.f);
    for (int y = 0; y < mk.h; y++) for (int x = 0; x < mk.w; x++) {
        const size_t i = (size_t)(mk.y0 + y) * w_ + mk.x0 + x;
        (*nc)[i] = mk.a[(size_t)y * mk.w + x] * (clipMask ? (*clipMask)[i] : 1.f);
    }
    clipMask = nc;
}

void Canvas2D::clearRect(float x, float y, float w, float h) {
    for (int j = std::max(0, (int)y); j < std::min(h_, (int)std::ceil(y + h)); j++) for (int i = std::max(0, (int)x); i < std::min(w_, (int)std::ceil(x + w)); i++) std::memset(&px_[((size_t)j * w_ + i) * 4], 0, 16);
}

}  // namespace art
