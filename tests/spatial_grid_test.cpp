// A6: SpatialGrid::first must return exactly what a linear scan (lowest overlapping index) returns, for any population,
// cell size and query, and must be reusable across builds. Behaviour-preserving refactors depend on this guarantee.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

#include "SpatialGrid.h"

using neon::SpatialGrid;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

struct C { float x, y, r; };  // x,y in world units; r in "pixels" (radiusScale converts)

static int linearFirst(const std::vector<C>& cs, float k, float x, float y, float r) {
    for (int i = 0; i < (int)cs.size(); i++)
        if (std::hypot(cs[i].x - x, cs[i].y - y) < cs[i].r * k + r) return i;
    return -1;
}

int main() {
    std::mt19937 rng(777);
    std::uniform_real_distribution<float> pos(-3.0f, 3.0f), rad(6.0f, 40.0f);
    const float k = 2.0f / 800.0f;  // pixel radius -> world units (as the game does with 2/height)

    // 1) equals the linear scan: several populations (tiny ones hit the direct-scan fallback) and cell sizes
    for (int n : {0, 1, 5, 40, 150, 400}) {
        for (float cell : {.05f, .25f, 1.0f}) {
            std::vector<C> cs(n);
            for (auto& c : cs) c = {pos(rng), pos(rng), rad(rng)};
            SpatialGrid g;
            g.build(cs, cell, k);
            for (int q = 0; q < 400; q++) {
                const float x = pos(rng), y = pos(rng), r = rad(rng) * k;
                const int want = linearFirst(cs, k, x, y, r);
                const int got = g.first(x, y, r, [&](int i) { return std::hypot(cs[i].x - x, cs[i].y - y) < cs[i].r * k + r; });
                CHECK(got == want, "n=%d cell=%.2f: grid=%d linear=%d", n, cell, got, want);
            }
        }
    }

    // 2) several hits in range: the LOWEST index must win (index order is what keeps results identical to the old scan)
    {
        std::vector<C> cs = {{2.5f, 2.5f, 20}, {0.01f, 0.0f, 20}, {0.0f, 0.01f, 20}, {-0.01f, 0.0f, 20}};
        SpatialGrid g;
        g.build(cs, .25f, k);
        const int got = g.first(0, 0, .02f, [&](int i) { return std::hypot(cs[i].x, cs[i].y) < cs[i].r * k + .02f; });
        CHECK(got == 1, "expected lowest overlapping index 1, got %d", got);
    }

    // 3) rebuild with a different population reuses storage and gives fresh answers
    {
        SpatialGrid g;
        std::vector<C> a(300), b(10);
        for (auto& c : a) c = {pos(rng), pos(rng), rad(rng)};
        for (auto& c : b) c = {pos(rng), pos(rng), rad(rng)};
        for (int round = 0; round < 20; round++) {
            const std::vector<C>& cs = round % 2 ? b : a;
            g.build(cs, .25f, k);
            for (int q = 0; q < 50; q++) {
                const float x = pos(rng), y = pos(rng), r = rad(rng) * k;
                const int want = linearFirst(cs, k, x, y, r);
                CHECK(g.first(x, y, r, [&](int i) { return std::hypot(cs[i].x - x, cs[i].y - y) < cs[i].r * k + r; }) == want, "round %d mismatch", round);
            }
        }
    }

    // 4) bullet-hell scale (informational timing): 1400 bullets x 120 enemies
    {
        std::vector<C> en(120);
        for (auto& c : en) c = {pos(rng), pos(rng), 25.0f};
        std::vector<C> bl(1400);
        for (auto& c : bl) c = {pos(rng), pos(rng), 5.0f};
        using clk = std::chrono::steady_clock;
        long lin = 0, grid = 0;
        auto t0 = clk::now();
        for (int f = 0; f < 200; f++) for (auto& b : bl) lin += linearFirst(en, k, b.x, b.y, b.r * k) >= 0;
        auto t1 = clk::now();
        SpatialGrid g;
        for (int f = 0; f < 200; f++) {
            g.build(en, .25f, k);
            for (auto& b : bl) grid += g.first(b.x, b.y, b.r * k, [&](int i) { return std::hypot(en[i].x - b.x, en[i].y - b.y) < en[i].r * k + b.r * k; }) >= 0;
        }
        auto t2 = clk::now();
        CHECK(lin == grid, "hit counts differ: linear %ld grid %ld", lin, grid);
        std::printf("bullets x enemies (200 frames): linear %.1f ms, grid %.1f ms\n",
                    std::chrono::duration<double, std::milli>(t1 - t0).count(), std::chrono::duration<double, std::milli>(t2 - t1).count());
    }

    if (fails) { std::printf("spatial_grid_test FAILED (%d)\n", fails); return 1; }
    std::printf("spatial_grid_test passed\n");
    return 0;
}
