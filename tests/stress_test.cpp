// S2/S4: long soak of every mode (endless, boss waves, story, daily) with random touches, level-ups, revives and a
// save/load round trip. Fails on NaN/Inf, on unbounded growth of the entity lists and reports the slowest update.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "Game.h"
using namespace neon;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); std::exit(1); } } while (0)

static double worst = 0, total = 0; static long frames = 0; static size_t maxEnemies = 0, maxBullets = 0, maxParticles = 0;
static void soak(Game& g, int steps, unsigned seed, const char* name) {
    unsigned r = seed;
    auto rnd = [&] { r = r * 1664525u + 1013904223u; return (r >> 8) / 16777216.0f; };
    for (int i = 0; i < steps; i++) {
        if (i % 40 == 0) g.touch(rnd() * g.width * g.pxPerDp, rnd() * g.height * g.pxPerDp, i % 400 ? 1 : 0);
        if (i % 700 == 0) g.dash();
        if (i % 900 == 0) g.nuke();
        if (g.levelUpPending) g.pickUpgrade((int)(rnd() * 3));
        if (g.relicPending) g.pickRelic(0);
        if (g.gameOver && !g.storyWon && !g.revive()) g.restart();
        if (g.storyWon) g.restart();
        g.events.clear();
        const auto t0 = std::chrono::steady_clock::now();
        g.update(1.f / 60);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        worst = std::max(worst, ms); total += ms; frames++;
        maxEnemies = std::max(maxEnemies, g.enemies.size()); maxBullets = std::max(maxBullets, g.bullets.size());
        if (i % 120 == 0) {
            CHECK(std::isfinite(g.playerX) && std::isfinite(g.playerY) && std::isfinite(g.playerHp));
            for (const Enemy& e : g.enemies) CHECK(std::isfinite(e.x) && std::isfinite(e.y) && std::isfinite(e.hp));
            CHECK(g.enemies.size() < 600 && g.bullets.size() < 6000 && g.orbs.size() < 4000);
        }
    }
    std::printf("  %-8s ok (wave %d, level %d)\n", name, g.wave, g.level);
}
int main() {
    for (unsigned seed : {1u, 2u, 3u}) {
        Game g(seed); g.resize(1080, 2400, 3.f);
        g.start(); g.wave = 28 + (int)seed * 10; g.level = 20; g.playerMaxHp = g.playerHp = 1e5f;  // late waves: dense spawns, bosses on x0           // survive long enough to reach late waves and bosses
        g.setControls((int)(seed % 3), seed == 2, 1.5f);
        soak(g, 30000, seed * 7, "endless");
        const std::string s = g.saveRun();                       // mid-run save round trip
        Game h(seed + 10); h.resize(1080, 2400, 3.f);
        if (!s.empty()) { CHECK(h.loadRun(s)); soak(h, 3000, seed, "reload"); }
        for (int lvl : {1, 10, 50, 100, 200}) { Game st(seed); st.resize(1080, 2400, 3.f); st.startStory(lvl, lvl == 50 ? 2 : 0); st.playerMaxHp = st.playerHp = 1e5f; soak(st, 6000, seed + lvl, "story"); }
        Game d(seed); d.resize(1080, 2400, 3.f); d.startDaily(20261206u + seed); soak(d, 6000, seed, "daily");
    }
    std::printf("frames %ld, mean %.3f ms, worst %.2f ms, peak enemies %zu bullets %zu\n", frames, total / frames, worst, maxEnemies, maxBullets);
    CHECK(total / frames < 4.0);  // host budget: the phone needs 16.6 ms for the whole frame; a host mean over 4 ms flags a regression
    std::puts("stress_test OK");
}
