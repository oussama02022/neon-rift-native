// Difficulty (js/systems/difficulty.js + enemy.js mods): endless enemies get hp x1/1.35/1.8, speed x1/1.07/1.14 (before the 196 px/s cap)
// and touch/bullet damage x1/1.2/1.45. Story mode and the daily challenge ignore it. Build: bash tests/run.sh
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "Game.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)
static bool near(float a, float b, float rel = 2e-3f) { return std::fabs(a - b) <= rel * std::max(1.0f, std::fabs(b)); }

static const float kHp[3] = {1.0f, 1.35f, 1.8f}, kSp[3] = {1.0f, 1.07f, 1.14f}, kDm[3] = {1.0f, 1.2f, 1.45f};

// First enemy that appears in a fresh run (nothing can touch it in the frame it spawns).
static bool firstEnemy(neon::Game& g, neon::Enemy& out) {
    for (int i = 0; i < 600; i++) {
        g.update(1.0f / 60);
        if (!g.enemies.empty()) { out = g.enemies[0]; return true; }
    }
    return false;
}

int main() {
    // endless: every level scales hp / speed / damage of the freshly spawned enemy
    for (int d = 0; d < 3; d++) {
        neon::Game g(11);
        g.resize(1080, 1920, 2.0f);
        g.setDifficulty(d);
        g.start();
        neon::Enemy e{};
        CHECK(firstEnemy(g, e), "an enemy spawns in the first ten seconds");
        const neon::EnemyDef& def = neon::kEnemyDefs[e.type];
        CHECK(near(e.hp, (def.hp + g.wave * def.hpW) * kHp[d]), "endless hp = base * difficulty hp multiplier");
        CHECK(near(e.speed, std::min((def.speed + std::min(g.wave, 40) * def.spW) * kSp[d], 196.0f)), "endless speed = base * difficulty speed multiplier");
        CHECK(near(e.touch, def.touch * kDm[d]), "endless touch damage = base * difficulty damage multiplier");
    }

    // clamping and persistence across a restart
    {
        neon::Game g(3);
        g.setDifficulty(9);
        CHECK(g.difficulty == 2 && near(g.diffHp, 1.8f), "difficulty above nightmare clamps to nightmare");
        g.setDifficulty(-4);
        CHECK(g.difficulty == 0 && near(g.diffHp, 1.0f), "negative difficulty clamps to normal");
        g.setDifficulty(1);
        g.resize(1080, 1920, 2.0f);
        g.start();
        g.restart();
        CHECK(g.difficulty == 1 && near(g.diffHp, 1.35f) && near(g.diffSpeed, 1.07f) && near(g.diffDmg, 1.2f), "difficulty survives restart()");
    }

    // story mode ignores it: the hp follows the chapter scaling only
    {
        neon::Game g(5);
        g.resize(1080, 1920, 2.0f);
        g.setDifficulty(2);
        g.startStory(1);
        neon::Enemy e{};
        CHECK(firstEnemy(g, e), "a story enemy spawns");
        const neon::EnemyDef& def = neon::kEnemyDefs[e.type];
        CHECK(near(e.hp, (def.hp + g.wave * def.hpW) * g.storyHpMul * g.storyEliteMul), "story hp ignores the difficulty multiplier");
    }

    std::printf(fails ? "FAILED (%d)\n" : "OK\n", fails);
    return fails ? 1 : 0;
}
