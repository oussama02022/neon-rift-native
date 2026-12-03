// Headless tests for the render-side CPU texture code (PNG decode + atlas packing). No GL needed.
// Build: g++ -std=c++17 -O1 -Wall -Wextra -Iapp/src/main/cpp/game/render tests/texture_test.cpp app/src/main/cpp/game/render/Image.cpp -o texture_test
#include <cmath>
#include <cstdio>
#include <cstring>

#include "Image.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)

static const unsigned char PNG_RGBA_2X2[] = {137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,2,0,0,0,2,8,6,0,0,0,114,182,13,36,0,0,0,26,73,68,65,84,120,156,99,248,207,192,240,159,225,63,67,3,3,3,195,255,255,92,34,114,12,0,59,124,5,184,149,247,133,180,0,0,0,0,73,69,78,68,174,66,96,130};
static const unsigned char PNG_RGB_1X2[] = {137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,1,0,0,0,2,8,2,0,0,0,22,227,33,112,0,0,0,16,73,68,65,84,120,156,99,96,100,98,102,96,97,101,3,0,0,70,0,22,119,245,200,127,0,0,0,0,73,69,78,68,174,66,96,130};

static neon::Image solid(int w, int h, unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    neon::Image im;
    im.w = w; im.h = h;
    for (int i = 0; i < w * h; i++) { im.rgba.push_back(r); im.rgba.push_back(g); im.rgba.push_back(b); im.rgba.push_back(a); }
    return im;
}

static const unsigned char* px(const neon::AtlasPage& p, int x, int y) { return &p.pixels()[(static_cast<size_t>(y) * p.size() + x) * 4]; }

int main() {
    neon::Image im;
    CHECK(neon::decodePng(PNG_RGBA_2X2, sizeof PNG_RGBA_2X2, im), "decode RGBA png");
    CHECK(im.valid() && im.w == 2 && im.h == 2, "RGBA size");
    const unsigned char exp[16] = {255,0,0,255, 0,255,0,128, 0,0,255,255, 10,20,30,0};
    CHECK(im.rgba.size() == 16 && std::memcmp(im.rgba.data(), exp, 16) == 0, "RGBA pixels exact");
    CHECK(neon::decodePng(PNG_RGB_1X2, sizeof PNG_RGB_1X2, im), "decode RGB png");
    CHECK(im.w == 1 && im.h == 2 && im.rgba[3] == 255 && im.rgba[4] == 4 && im.rgba[7] == 255, "RGB expanded to opaque RGBA");
    CHECK(!neon::decodePng(PNG_RGBA_2X2, 20, im) && !im.valid(), "truncated png rejected");
    const unsigned char junk[] = {1, 2, 3, 4};
    CHECK(!neon::decodePng(junk, sizeof junk, im), "garbage rejected");
    CHECK(!neon::decodePng(nullptr, 0, im), "null rejected");

    // atlas: placement, uv, extrusion, no overlap, shelves, overflow
    neon::AtlasPage page(32);
    neon::AtlasRect a, b, c;
    neon::Image red = solid(10, 6, 255, 0, 0, 255), blue = solid(10, 8, 0, 0, 255, 255);
    CHECK(page.add(red, a) && a.x == 1 && a.y == 1 && a.w == 10 && a.h == 6, "first image at (1,1)");
    CHECK(page.add(blue, b) && b.x == 13 && b.y == 1, "second image on same shelf after padding");
    CHECK(std::fabs(a.u0 - 1.0f / 32) < 1e-6f && std::fabs(a.u1 - 11.0f / 32) < 1e-6f, "uv computed from pixel rect");
    CHECK(px(page, 0, 0)[0] == 255 && px(page, 11, 7)[0] == 255 && px(page, 5, 3)[0] == 255, "edge extrusion around image");
    CHECK(px(page, 13, 1)[2] == 255 && px(page, 12, 1)[2] == 255, "second image + its border");
    neon::Image wide = solid(20, 4, 0, 255, 0, 255);
    CHECK(page.add(wide, c) && c.x == 1 && c.y == 11, "image that does not fit the row goes to the next shelf");
    CHECK(!page.add(solid(40, 4, 1, 1, 1, 1), c), "oversized image rejected");
    CHECK(!page.add(neon::Image(), c), "empty image rejected");
    neon::AtlasPage full(8);
    CHECK(full.add(solid(6, 6, 1, 1, 1, 1), a) && !full.add(solid(6, 6, 1, 1, 1, 1), b), "page fills up");

    std::puts(fails ? "FAILED" : "texture_test OK");
    return fails ? 1 : 0;
}
