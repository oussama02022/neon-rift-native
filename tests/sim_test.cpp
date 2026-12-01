// Headless simulation test: runs the game core on the host (no GL, no Android).
// Build: g++ -std=c++17 -O1 -Wall -Wextra -Iapp/src/main/cpp/game tests/sim_test.cpp app/src/main/cpp/game/Game.cpp -o sim_test
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "Game.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)

static bool finite(const neon::Game& g) {
    if (!std::isfinite(g.playerX) || !std::isfinite(g.playerY) || !std::isfinite(g.playerHp)) return false;
    for (auto& e : g.enemies) if (!std::isfinite(e.x) || !std::isfinite(e.y) || !std::isfinite(e.hp)) return false;
    for (auto& b : g.bullets) if (!std::isfinite(b.x) || !std::isfinite(b.y)) return false;
    return !g.boss.active || (std::isfinite(g.boss.x) && std::isfinite(g.boss.y));
}

int main() {
    const int sizes[][2] = {{2400, 1080}, {1280, 720}, {1080, 2400}};
    for (auto& s : sizes) {
        neon::Game g(12345);
        g.resize(s[0], s[1], 2.75f);
        g.start();
        CHECK(g.wave == 1 && g.spawnLeft > 0, "wave 1 starts with spawns");
        int maxWave = 1;
        size_t maxEnemies = 0;
        for (int i = 0; i < 60 * 600; i++) {  // 10 simulated minutes @60fps
            const auto j = g.joystick();
            g.touch(j.cx + std::cos(i * .01f) * j.maxTravel, j.cy + std::sin(i * .013f) * j.maxTravel, i ? 1 : 0);
            g.update(1.0f / 60);
            if (!finite(g)) { CHECK(false, "non-finite state"); break; }
            if (g.wave > maxWave) maxWave = g.wave;
            if (g.enemies.size() > maxEnemies) maxEnemies = g.enemies.size();
            if (g.playerHp < 0 || g.playerHp > 100) { CHECK(false, "hp out of range"); break; }
        }
        CHECK((int)maxEnemies <= neon::kMaxEnemies, "enemy cap respected");
        std::printf("%dx%d: maxWave=%d maxEnemies=%zu bullets=%zu\n", s[0], s[1], maxWave, maxEnemies, g.bullets.size());
    }
    // Determinism: same seed + same inputs => same result.
    neon::Game a(7), b(7);
    a.resize(1920, 1080, 2); b.resize(1920, 1080, 2); a.start(); b.start();
    for (int i = 0; i < 3000; i++) { a.update(1.0f / 60); b.update(1.0f / 60); }
    CHECK(a.enemies.size() == b.enemies.size() && a.wave == b.wave && a.playerHp == b.playerHp, "deterministic with seed");
    std::printf(fails ? "FAILED (%d)\n" : "OK\n", fails);
    return fails ? 1 : 0;
}
