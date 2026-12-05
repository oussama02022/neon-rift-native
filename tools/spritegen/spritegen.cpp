// Procedural sprite generator (host tool). Renders lit, bevelled sprites from signed-distance shapes and writes PNGs.
// No external libraries. Sprites face +x (right). Build: g++ -std=c++17 -O2 spritegen.cpp -o spritegen && ./spritegen out/
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

struct V2 { float x, y; };
struct Col { float r, g, b; };
static Col operator*(Col c, float k) { return {c.r * k, c.g * k, c.b * k}; }
static Col operator+(Col a, Col b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }
static Col hex(uint32_t h) { return {((h >> 16) & 255) / 255.0f, ((h >> 8) & 255) / 255.0f, (h & 255) / 255.0f}; }
static float clampf(float v, float a = 0, float b = 1) { return v < a ? a : (v > b ? b : v); }
static float smooth(float a, float b, float v) { float t = clampf((v - a) / (b - a)); return t * t * (3 - 2 * t); }

using SDF = std::function<float(float, float)>;
// ---- shape primitives (distance in pixels, negative inside) ----
static SDF circle(float cx, float cy, float r) { return [=](float x, float y) { return std::hypot(x - cx, y - cy) - r; }; }
static SDF ellipse(float cx, float cy, float rx, float ry) {
    return [=](float x, float y) { float k = std::min(rx, ry); return (std::hypot((x - cx) / rx, (y - cy) / ry) - 1.0f) * k; };
}
static SDF segment(V2 a, V2 b, float w) {
    return [=](float x, float y) {
        float px = x - a.x, py = y - a.y, bx = b.x - a.x, by = b.y - a.y;
        float h = clampf((px * bx + py * by) / (bx * bx + by * by));
        return std::hypot(px - bx * h, py - by * h) - w;
    };
}
static SDF polygon(std::vector<V2> v, float round = 0) {
    return [=](float x, float y) {
        float d = (x - v[0].x) * (x - v[0].x) + (y - v[0].y) * (y - v[0].y), s = 1;
        for (size_t i = 0, j = v.size() - 1; i < v.size(); j = i, i++) {
            float ex = v[j].x - v[i].x, ey = v[j].y - v[i].y, wx = x - v[i].x, wy = y - v[i].y;
            float h = clampf((wx * ex + wy * ey) / (ex * ex + ey * ey));
            float bx = wx - ex * h, by = wy - ey * h;
            d = std::min(d, bx * bx + by * by);
            bool c1 = y >= v[i].y, c2 = y < v[j].y, c3 = ex * wy > ey * wx;
            if ((c1 && c2 && c3) || (!c1 && !c2 && !c3)) s = -s;
        }
        return s * std::sqrt(d) - round;
    };
}
static SDF uni(SDF a, SDF b) { return [=](float x, float y) { return std::min(a(x, y), b(x, y)); }; }
static SDF sub(SDF a, SDF b) { return [=](float x, float y) { return std::max(a(x, y), -b(x, y)); }; }
static SDF isect(SDF a, SDF b) { return [=](float x, float y) { return std::max(a(x, y), b(x, y)); }; }
static SDF smoothUni(SDF a, SDF b, float k) {
    return [=](float x, float y) { float da = a(x, y), db = b(x, y), h = clampf(.5f + .5f * (db - da) / k); return db + (da - db) * h - k * h * (1 - h); };
}
static SDF mirrorY(SDF a) { return [=](float x, float y) { return a(x, std::fabs(y)); }; }
static SDF rot(SDF a, float ang) { float c = std::cos(ang), s = std::sin(ang); return [=](float x, float y) { return a(c * x + s * y, -s * x + c * y); }; }
static SDF move(SDF a, float dx, float dy) { return [=](float x, float y) { return a(x - dx, y - dy); }; }

// ---- noise ----
static float hash2(int x, int y) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xffff) / 65535.0f; }
static float vnoise(float x, float y) {
    int xi = (int)std::floor(x), yi = (int)std::floor(y); float fx = x - xi, fy = y - yi; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    return (hash2(xi, yi) * (1 - fx) + hash2(xi + 1, yi) * fx) * (1 - fy) + (hash2(xi, yi + 1) * (1 - fx) + hash2(xi + 1, yi + 1) * fx) * fy;
}
static float fbm(float x, float y) { return .5f * vnoise(x, y) + .25f * vnoise(x * 2.1f, y * 2.1f) + .125f * vnoise(x * 4.3f, y * 4.3f) + .0625f * vnoise(x * 8.7f, y * 8.7f); }

// ---- materials & layers ----
struct Mat {
    Col base{.5f, .5f, .5f};
    float bevel = 8, spec = .5f, shine = 28, rimPow = 3, noise = .10f, grad = .30f, alpha = 1, scratch = 0;
    Col rim{0, 0, 0}, emit{0, 0, 0};
    float emitFromEdge = 0;  // 0 = emit everywhere, 1 = only near the edge (neon trim)
    Col spec2{1, 1, 1};
};
struct Layer { SDF sdf; Mat m; bool glow = false; float glowR = 12, glowK = 1; bool shadow = false; };

struct Image { int w, h; std::vector<float> p; Image(int W, int H) : w(W), h(H), p(W * H * 4, 0.f) {} };

static float heightAt(const SDF& s, float bevel, float x, float y) {
    float t = clampf(-s(x, y) / bevel);
    return bevel * std::sqrt(std::max(0.f, 1 - (1 - t) * (1 - t)));
}

static void shade(const Layer& L, float x, float y, float d, Col& outc, float& outa, float W) {
    const Mat& m = L.m;
    float cov = clampf(.5f - d);
    if (cov <= 0) return;
    float gx = (heightAt(L.sdf, m.bevel, x + 1, y) - heightAt(L.sdf, m.bevel, x - 1, y)) * .5f;
    float gy = (heightAt(L.sdf, m.bevel, x, y + 1) - heightAt(L.sdf, m.bevel, x, y - 1)) * .5f;
    float nx = -gx, ny = -gy, nz = 1, nl = std::sqrt(nx * nx + ny * ny + nz * nz); nx /= nl; ny /= nl; nz /= nl;
    const float Lx = -.42f, Ly = -.58f, Lz = .70f; float ll = std::sqrt(Lx * Lx + Ly * Ly + Lz * Lz);
    float diff = clampf((nx * Lx + ny * Ly + nz * Lz) / ll);
    float hx = Lx / ll, hy = Ly / ll, hz = Lz / ll + 1; float hl = std::sqrt(hx * hx + hy * hy + hz * hz);
    float sp = std::pow(clampf((nx * hx + ny * hy + nz * hz) / hl), m.shine) * m.spec;
    float rim = std::pow(clampf(1 - nz), m.rimPow);
    float tex = 1 + m.noise * (fbm(x * .09f + 11, y * .09f + 5) - .5f) * 3.0f;
    if (m.scratch > 0) { float s = std::fabs(std::sin((x * .8f + y * .35f) * .9f + fbm(x * .2f, y * .2f) * 9)); tex *= 1 - m.scratch * smooth(.96f, 1.f, s) * .6f; }
    float vert = 1 + m.grad * (-(y / W) * 2.0f);
    Col c = m.base * (tex * vert * (.30f + .85f * diff));
    c = c + m.spec2 * sp + m.rim * rim;
    float ef = m.emitFromEdge > 0 ? std::pow(clampf(1 - clampf(-d / (m.bevel * 1.2f + 1))), 2.0f) * m.emitFromEdge : 1.0f;
    c = c + m.emit * ef;
    float a = cov * m.alpha;
    outc = c * a + outc * (1 - a);
    outa = a + outa * (1 - a);
}

static Image render(int N, const std::vector<Layer>& layers, int ss = 2) {
    Image img(N, N);
    float half = N * .5f;
    for (int py = 0; py < N; py++)
        for (int px = 0; px < N; px++) {
            Col acc{0, 0, 0}; float aacc = 0;
            for (int sy = 0; sy < ss; sy++)
                for (int sx = 0; sx < ss; sx++) {
                    float x = px + (sx + .5f) / ss - half, y = py + (sy + .5f) / ss - half;
                    Col c{0, 0, 0}; float a = 0;
                    for (const Layer& L : layers) {
                        float d = L.sdf(x, y);
                        if (L.shadow) { float sh = clampf(L.glowK * std::exp(-std::max(d, 0.f) / L.glowR)); c = c * (1 - sh); continue; }
                        if (L.glow) {
                            float g = std::exp(-std::max(d, 0.f) / L.glowR) * L.glowK;
                            c = c + L.m.emit * g; a = a + (1 - a) * clampf(g * .9f);
                        } else shade(L, x, y, d, c, a, half);
                    }
                    { float f = 1 - smooth(.78f * half, .98f * half, std::hypot(x, y)); c = c * f; a *= f; }  // fade glow to 0 before the canvas edge (no visible quad border)
                    acc = acc + c; aacc += a;
                }
            float k = 1.0f / (ss * ss); float* o = &img.p[(py * N + px) * 4];
            o[0] = acc.r * k; o[1] = acc.g * k; o[2] = acc.b * k; o[3] = aacc * k;  // premultiplied
        }
    return img;
}

// ---- PNG writer (stored deflate) ----
static uint32_t crcT[256]; static void crcInit() { for (uint32_t n = 0; n < 256; n++) { uint32_t c = n; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; crcT[n] = c; } }
static uint32_t crc(const uint8_t* b, size_t n, uint32_t c = 0xffffffffu) { for (size_t i = 0; i < n; i++) c = crcT[(c ^ b[i]) & 255] ^ (c >> 8); return c; }
static void be32(std::vector<uint8_t>& v, uint32_t x) { for (int i = 3; i >= 0; i--) v.push_back((x >> (i * 8)) & 255); }
static void chunk(std::vector<uint8_t>& out, const char* t, const std::vector<uint8_t>& d) {
    be32(out, (uint32_t)d.size()); std::vector<uint8_t> b(t, t + 4); b.insert(b.end(), d.begin(), d.end());
    out.insert(out.end(), b.begin(), b.end()); be32(out, crc(b.data(), b.size()) ^ 0xffffffffu);
}
static void writePng(const std::string& path, int w, int h, const std::vector<uint8_t>& rgba) {
    crcInit();
    std::vector<uint8_t> raw; for (int y = 0; y < h; y++) { raw.push_back(0); raw.insert(raw.end(), rgba.begin() + y * w * 4, rgba.begin() + (y + 1) * w * 4); }
    std::vector<uint8_t> z = {0x78, 0x01}; size_t pos = 0;
    while (pos < raw.size()) { size_t n = std::min<size_t>(65535, raw.size() - pos); z.push_back(pos + n == raw.size()); z.push_back(n & 255); z.push_back(n >> 8); z.push_back(~n & 255); z.push_back((~n >> 8) & 255); z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n); pos += n; }
    uint32_t a = 1, b = 0; for (uint8_t c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; } be32(z, (b << 16) | a);
    std::vector<uint8_t> out = {0x89, 'P', 'N', 'G', 13, 10, 26, 10}, ih; be32(ih, w); be32(ih, h); ih.push_back(8); ih.push_back(6); ih.push_back(0); ih.push_back(0); ih.push_back(0);
    chunk(out, "IHDR", ih); chunk(out, "IDAT", z); chunk(out, "IEND", {});
    FILE* f = std::fopen(path.c_str(), "wb"); if (!f) { std::perror(path.c_str()); return; } std::fwrite(out.data(), 1, out.size(), f); std::fclose(f);
}
static std::vector<uint8_t> toRgba8(const Image& im, bool straight) {
    std::vector<uint8_t> o(im.w * im.h * 4);
    for (int i = 0; i < im.w * im.h; i++) { float a = im.p[i * 4 + 3]; float k = straight && a > 1e-4f ? 1 / a : 1;
        for (int c = 0; c < 3; c++) o[i * 4 + c] = (uint8_t)std::lround(clampf(im.p[i * 4 + c] * k) * 255);
        o[i * 4 + 3] = (uint8_t)std::lround(clampf(a) * 255); }
    return o;
}

#include "designs.h"
#include "designs_enemies.h"
#include "designs_bosses.h"
#include "designs_ships.h"

// Scale a design so its body (everything except glow/shadow layers) has an area-equivalent radius of `target` px,
// capped so the longest reach still fits the canvas. Ties visual size to the game's collision radius for any shape.
static std::vector<Layer> fitLayers(std::vector<Layer> v, float target) {
    float ext = 1; int cnt = 0;
    for (int y = -128; y <= 128; y += 2) for (int x = -128; x <= 128; x += 2) {
        bool in = false;
        for (const Layer& l : v) if (!l.glow && !l.shadow && l.sdf((float)x, (float)y) < 0) { in = true; break; }
        if (in) { cnt++; ext = std::max(ext, std::hypot((float)x, (float)y)); }
    }
    float req = std::sqrt(cnt * 4.f / 3.14159265f);
    float k = std::min(target / req, 90.f / ext);
    for (Layer& l : v) {
        SDF a = l.sdf; l.sdf = [=](float x, float y) { return a(x / k, y / k) * k; };
        l.m.bevel *= k; l.glowR *= k;
    }
    return v;
}

// `./spritegen --ships <outdir>` writes player.png + skin_{default,crimson,frost,emerald,golden,void,inferno,spectral}.png (384px, the size of the old
// baked skins) + ships_sheet.png. The ship is scaled so its length is ~52% of the cell like the original art.
static int mainShips(const std::string& dir) {
    struct S { const char* name; std::vector<Layer> (*make)(); } list[] = {{"default", shipDefault}, {"crimson", shipCrimson}, {"frost", shipFrost}, {"emerald", shipEmerald},
                                                                         {"golden", shipGolden}, {"void", shipVoid}, {"inferno", shipInferno}, {"spectral", shipSpectral}};
    const int N = 384, cols = 4, SW = 192 * cols, SH = 192 * 2;
    Image sheet(SW, SH);
    for (int i = 0; i < SW * SH; i++) { sheet.p[i * 4] = .035f; sheet.p[i * 4 + 1] = .045f; sheet.p[i * 4 + 2] = .09f; sheet.p[i * 4 + 3] = 1; }
    int idx = 0;
    for (auto& d : list) {
        std::vector<Layer> v = d.make();
        const float k = 1.47f * N / 384.0f;
        for (Layer& l : v) { SDF a = l.sdf; l.sdf = [=](float x, float y) { return a(x / k, y / k) * k; }; l.m.bevel *= k; l.glowR *= k; }
        Image im = render(N, v);
        auto px = toRgba8(im, true);
        writePng(dir + "skin_" + d.name + ".png", N, N, px);
        if (idx == 0) writePng(dir + "player.png", N, N, px);
        int ox = (idx % cols) * 192, oy = (idx / cols) * 192;  // half-size preview
        for (int y = 0; y < 192; y++) for (int x = 0; x < 192; x++) {
            float s[4] = {0, 0, 0, 0};
            for (int j = 0; j < 4; j++) for (int c = 0; c < 4; c++) s[c] += im.p[(((y * 2 + j / 2) * N) + x * 2 + j % 2) * 4 + c] * .25f;
            float* o = &sheet.p[((oy + y) * SW + ox + x) * 4];
            for (int c = 0; c < 3; c++) o[c] = s[c] + o[c] * (1 - s[3]);
        }
        idx++;
    }
    writePng(dir + "ships_sheet.png", SW, SH, toRgba8(sheet, false));
    std::printf("wrote 8 ships + player.png to %s\n", dir.c_str());
    return 0;
}

// `./spritegen --enemies <outdir>` writes enemy_0..13.png (same names/order as assets/sprites) + enemies_sheet.png.
static int mainEnemies(const std::string& dir) {
    std::vector<Layer> (*list[14])() = {designChaser, eSpeeder, eSwarm, designShooter, designTank, designBomber, eSplitter, eBerserker, eSniper, eOrbiter, eHealer, eGhost, eElite, eDasher};
    const int N = 256, cols = 7, SW = N * cols, SH = N * 2;
    Image sheet(SW, SH);
    for (int i = 0; i < SW * SH; i++) { sheet.p[i * 4] = .035f; sheet.p[i * 4 + 1] = .045f; sheet.p[i * 4 + 2] = .09f; sheet.p[i * 4 + 3] = 1; }
    for (int i = 0; i < 14; i++) {
        Image im = render(N, fitLayers(list[i](), 40.f * N / 192.f));
        writePng(dir + "enemy_" + std::to_string(i) + ".png", N, N, toRgba8(im, true));
        int ox = (i % cols) * N, oy = (i / cols) * N;
        for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
            const float* s = &im.p[(y * N + x) * 4]; float* o = &sheet.p[((oy + y) * SW + ox + x) * 4];
            for (int c = 0; c < 3; c++) o[c] = s[c] + o[c] * (1 - s[3]);
        }
    }
    writePng(dir + "enemies_sheet.png", SW, SH, toRgba8(sheet, false));
    std::printf("wrote 14 enemy sprites to %s\n", dir.c_str());
    return 0;
}

// `./spritegen --bosses <outdir>` writes boss_0..19.png + bossorn_0..19.png (256px; body radius ~80 so it matches 1.55 x boss.r) + bosses_sheet.png.
static int mainBosses(const std::string& dir) {
    std::vector<Layer> (*body[20])() = {boss0, boss1, boss2, boss3, boss4, boss5, boss6, boss7, boss8, boss9, boss10, boss11, boss12, boss13, boss14, boss15, boss16, boss17, boss18, boss19};
    const int N = 256, T = 128, cols = 10, SW = T * cols, SH = T * 4;
    Image sheet(SW, SH);
    for (int i = 0; i < SW * SH; i++) { sheet.p[i * 4] = .035f; sheet.p[i * 4 + 1] = .045f; sheet.p[i * 4 + 2] = .09f; sheet.p[i * 4 + 3] = 1; }
    for (int i = 0; i < 20; i++) for (int k = 0; k < 2; k++) {
        Image im = render(N, k ? orn(i) : body[i]());
        writePng(dir + (k ? "bossorn_" : "boss_") + std::to_string(i) + ".png", N, N, toRgba8(im, true));
        int ox = (i % cols) * T, oy = ((i / cols) * 2 + k) * T;
        for (int y = 0; y < T; y++) for (int x = 0; x < T; x++) {
            float acc[4] = {0, 0, 0, 0};
            for (int dy = 0; dy < 2; dy++) for (int dx = 0; dx < 2; dx++) { const float* s = &im.p[((y * 2 + dy) * N + x * 2 + dx) * 4]; for (int c = 0; c < 4; c++) acc[c] += s[c] * .25f; }
            float* o = &sheet.p[((oy + y) * SW + ox + x) * 4];
            for (int c = 0; c < 3; c++) o[c] = acc[c] + o[c] * (1 - acc[3]);
        }
    }
    writePng(dir + "bosses_sheet.png", SW, SH, toRgba8(sheet, false));
    std::printf("wrote 40 boss sprites to %s\n", dir.c_str());
    return 0;
}

int main(int argc, char** argv) {
    if (argc > 2 && std::string(argv[1]) == "--bosses") return mainBosses(argv[2]);
    if (argc > 2 && std::string(argv[1]) == "--ships") return mainShips(argv[2]);
    if (argc > 2 && std::string(argv[1]) == "--enemies") return mainEnemies(argv[2]);
    std::string dir = argc > 1 ? argv[1] : "out/";
    const int N = 192;
    struct D { const char* name; std::vector<Layer> (*make)(); } list[] = {
        {"player", designPlayer}, {"chaser", designChaser}, {"shooter", designShooter}, {"tank", designTank}, {"bomber", designBomber}, {"boss", designBoss}};
    int cols = 3, rows = 2, SW = N * cols, SH = N * rows;
    Image sheet(SW, SH);
    for (int i = 0; i < SW * SH; i++) { sheet.p[i * 4] = .035f; sheet.p[i * 4 + 1] = .045f; sheet.p[i * 4 + 2] = .09f; sheet.p[i * 4 + 3] = 1; }
    int idx = 0;
    for (auto& d : list) {
        Image im = render(N, d.make());
        writePng(dir + d.name + ".png", N, N, toRgba8(im, true));
        int ox = (idx % cols) * N, oy = (idx / cols) * N;
        for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
            const float* s = &im.p[(y * N + x) * 4]; float* o = &sheet.p[((oy + y) * SW + ox + x) * 4];
            for (int c = 0; c < 3; c++) o[c] = s[c] + o[c] * (1 - s[3]);
        }
        idx++;
    }
    writePng(dir + "sheet.png", SW, SH, toRgba8(sheet, false));
    std::printf("wrote %d sprites + sheet.png to %s\n", idx, dir.c_str());
    return 0;
}
