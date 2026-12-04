// A6: SpatialGrid must return a superset of the exact overlaps, report each id at most once, and be deterministic.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <set>
#include <vector>

#include "SpatialGrid.h"

using neon::SpatialGrid;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

struct C { float x, y, r; };

int main() {
    std::mt19937 rng(12345);
    std::uniform_real_distribution<float> pos(-3.0f, 3.0f), rad(.01f, .12f);

    // 1) correctness against brute force, several cell sizes (including one smaller than the biggest circle)
    for (float cellSize : {.05f, .25f, 1.0f}) {
        std::vector<C> cs(400);
        SpatialGrid g(cellSize);
        for (auto& c : cs) c = {pos(rng), pos(rng), rad(rng)};
        for (int i = 0; i < (int)cs.size(); i++) g.insert(i, cs[i].x, cs[i].y, cs[i].r);
        g.build();
        for (int q = 0; q < 300; q++) {
            const C a{pos(rng), pos(rng), rad(rng)};
            std::set<int> truth, got;
            for (int i = 0; i < (int)cs.size(); i++)
                if (std::hypot(cs[i].x - a.x, cs[i].y - a.y) < cs[i].r + a.r) truth.insert(i);
            int calls = 0;
            g.query(a.x, a.y, a.r, [&](int id) { calls++; got.insert(id); });
            CHECK(calls == (int)got.size(), "duplicate ids reported (cell %.2f): %d calls, %zu unique", cellSize, calls, got.size());
            for (int id : truth) CHECK(got.count(id), "missed overlap id=%d (cell %.2f)", id, cellSize);
        }
    }

    // 2) determinism: same input -> same candidate order
    {
        std::vector<C> cs(200);
        for (auto& c : cs) c = {pos(rng), pos(rng), rad(rng)};
        auto run = [&]() {
            SpatialGrid g(.25f);
            for (int i = 0; i < (int)cs.size(); i++) g.insert(i, cs[i].x, cs[i].y, cs[i].r);
            g.build();
            std::vector<int> order;
            g.query(0, 0, 1.5f, [&](int id) { order.push_back(id); });
            return order;
        };
        CHECK(run() == run(), "candidate order differs between identical runs");
    }

    // 3) reuse across frames (clear/insert/build) and empty grid
    {
        SpatialGrid g(.25f);
        int n = 0;
        g.query(0, 0, 1, [&](int) { n++; });
        CHECK(n == 0, "query before build must be empty");
        g.clear(); g.build();
        g.query(0, 0, 1, [&](int) { n++; });
        CHECK(n == 0, "empty grid must return nothing");
        for (int frame = 0; frame < 50; frame++) {
            g.clear();
            g.insert(0, 0, 0, .1f); g.insert(7, .05f, 0, .1f);
            g.build();
            std::set<int> got;
            g.query(0, 0, .05f, [&](int id) { got.insert(id); });
            CHECK(got.count(0) && got.count(7) && got.size() == 2, "frame %d: expected ids {0,7}", frame);
        }
    }

    // 4) bullet-hell scale: 1400 bullets x 120 enemies, grid vs brute force (informational timing only)
    {
        std::vector<C> en(120), bl(1400);
        for (auto& c : en) c = {pos(rng), pos(rng), .05f};
        for (auto& c : bl) c = {pos(rng), pos(rng), .02f};
        using clk = std::chrono::steady_clock;
        long brute = 0, grid = 0;
        auto t0 = clk::now();
        for (int f = 0; f < 200; f++) for (auto& b : bl) for (auto& e : en) brute += std::hypot(b.x - e.x, b.y - e.y) < b.r + e.r;
        auto t1 = clk::now();
        SpatialGrid g(.25f);
        for (int f = 0; f < 200; f++) {
            g.clear();
            for (int i = 0; i < (int)en.size(); i++) g.insert(i, en[i].x, en[i].y, en[i].r);
            g.build();
            for (auto& b : bl) g.query(b.x, b.y, b.r, [&](int id) { grid += std::hypot(b.x - en[id].x, b.y - en[id].y) < b.r + en[id].r; });
        }
        auto t2 = clk::now();
        CHECK(brute == grid, "grid found %ld hits, brute force %ld", grid, brute);
        std::printf("bullets x enemies: brute %.1f ms, grid %.1f ms (200 frames)\n",
                    std::chrono::duration<double, std::milli>(t1 - t0).count(), std::chrono::duration<double, std::milli>(t2 - t1).count());
    }

    if (fails) { std::printf("spatial_grid_test FAILED (%d)\n", fails); return 1; }
    std::printf("spatial_grid_test passed\n");
    return 0;
}
