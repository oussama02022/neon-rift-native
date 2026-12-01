// Headless simulation test: runs the game core on the host (no GL, no Android).
// Build: g++ -std=c++17 -O1 -Wall -Wextra -Iapp/src/main/cpp/game tests/sim_test.cpp app/src/main/cpp/game/Game.cpp -o sim_test
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "Fx.h"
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
        neon::Fx fx;
        g.resize(s[0], s[1], 2.75f);
        g.start();
        fx.reset(g);
        size_t maxParticles = 0;
        CHECK(g.wave == 1 && g.spawnLeft > 0, "wave 1 starts with spawns");
        int maxWave = 1;
        size_t maxEnemies = 0;
        for (int i = 0; i < 60 * 600; i++) {  // 10 simulated minutes @60fps
            const auto j = g.joystick();
            g.touch(j.cx + std::cos(i * .01f) * j.maxTravel, j.cy + std::sin(i * .013f) * j.maxTravel, i ? 1 : 0);
            g.update(1.0f / 60);
            fx.update(1.0f / 60, g);
            if (fx.particles.size() > maxParticles) maxParticles = fx.particles.size();
            if (!std::isfinite(fx.shakeX) || !std::isfinite(fx.damageFlash)) { CHECK(false, "fx non-finite"); break; }
            if (!finite(g)) { CHECK(false, "non-finite state"); break; }
            if (g.wave > maxWave) maxWave = g.wave;
            if (g.enemies.size() > maxEnemies) maxEnemies = g.enemies.size();
            if (g.playerHp < 0 || g.playerHp > 100) { CHECK(false, "hp out of range"); break; }
        }
        CHECK((int)maxEnemies <= neon::kMaxEnemies, "enemy cap respected");
        CHECK(maxParticles > 0 && maxParticles <= 700, "particles active and capped");
        std::printf("%dx%d: maxWave=%d maxEnemies=%zu bullets=%zu\n", s[0], s[1], maxWave, maxEnemies, g.bullets.size());
    }
    // Biomes: switch every 10 waves, cycle after 5 biomes, transition blends over time.
    CHECK(neon::biomeIndexForWave(1) == 0 && neon::biomeIndexForWave(10) == 0, "biome 0 for waves 1-10");
    CHECK(neon::biomeIndexForWave(11) == 1 && neon::biomeIndexForWave(51) == 0, "biome change at 11, cycle at 51");
    {
        neon::Game g(1); neon::Fx fx;
        g.resize(1920, 1080, 2); g.start(); fx.reset(g);
        g.emit(neon::EvType::WaveStart, 0, 0, 0, 1, 1, 1, 11);
        fx.update(.016f, g);
        CHECK(fx.biomeIndex == 1 && fx.biomeBlend < 1 && fx.biomeFlash > 0, "biome transition starts on wave 11");
        for (int i = 0; i < 120; i++) fx.update(.016f, g);
        CHECK(fx.biomeBlend >= 1 && g.events.empty(), "biome transition completes, events consumed");
        g.emit(neon::EvType::BossKill, 0, 0, 52, 1, .3f, .5f);
        fx.update(.016f, g);
        CHECK(fx.particles.size() > 50 && fx.shake > 0, "boss kill makes burst and shake");
    }
    // Determinism: same seed + same inputs => same result.
    neon::Game a(7), b(7);
    a.resize(1920, 1080, 2); b.resize(1920, 1080, 2); a.start(); b.start();
    for (int i = 0; i < 3000; i++) { a.update(1.0f / 60); b.update(1.0f / 60); }
    CHECK(a.enemies.size() == b.enemies.size() && a.wave == b.wave && a.playerHp == b.playerHp, "deterministic with seed");
    std::printf(fails ? "FAILED (%d)\n" : "OK\n", fails);
    return fails ? 1 : 0;
}
