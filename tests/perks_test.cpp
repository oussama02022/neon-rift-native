// Headless tests for the perk upgrades (streak, brainchip, plating, adrenaline, surge, orbmagnet).
// Build: g++ -std=c++17 -O1 -Wall -Wextra -Iapp/src/main/cpp/game tests/perks_test.cpp app/src/main/cpp/game/Game.cpp -o perks_test
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "Game.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)
static bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }

static neon::Game fresh(unsigned seed = 1) {
    neon::Game g(seed);
    g.resize(1920, 1080, 2.0f);
    g.start();
    return g;
}

int main() {
    static_assert(neon::kUpgradeCount == 22, "16 original upgrades + 6 perks");

    // Kill streak: every kill adds a stack (max 10), damage grows 1.2%/stack/level, fades after 3s.
    {
        neon::Game g = fresh();
        g.upLevel[neon::UP_STREAK] = 2;
        g.spawnLeft = 0;
        for (int i = 0; i < 3; i++) { g.enemies.push_back({neon::CHASER, 3.0f, 0.0f, 0, 13, 0, 0, 0, 1, 0, 0}); g.enemies.back().uid = 100 + i; }
        g.enemies.push_back({neon::CHASER, 3.0f, 0.0f, 1e9f, 13, 0, 0, 0, 1, 0, 0});  // keeps the wave alive, off screen
        g.enemies.back().uid = 200; g.enemies.back().maxHp = 1e9f;
        g.update(1.0f / 60);
        CHECK(g.streakCount == 3, "three kills -> three streak stacks");
        CHECK(near(g.streakMul(), 1.0f + 3 * 0.012f * 2), "streak damage multiplier = 1 + stacks*1.2%*level");
        for (int i = 0; i < 30; i++) { g.enemies.push_back({neon::CHASER, 3.0f, 0.0f, 0, 13, 0, 0, 0, 1, 0, 0}); g.enemies.back().uid = 300 + i; }
        g.update(1.0f / 60);
        CHECK(g.streakCount == neon::perk::STREAK_MAX, "streak is capped at 10 stacks");
        for (int i = 0; i < 200; i++) g.update(1.0f / 60);  // > 3 seconds without a kill
        CHECK(g.streakCount == 0 && near(g.streakMul(), 1.0f), "streak fades after 3 seconds");
        neon::Game h = fresh();
        h.spawnLeft = 0;
        h.enemies.push_back({neon::CHASER, 3.0f, 0.0f, 0, 13, 0, 0, 0, 1, 0, 0});
        h.enemies.push_back({neon::CHASER, 3.0f, 0.0f, 1e9f, 13, 0, 0, 0, 1, 0, 0}); h.enemies.back().maxHp = 1e9f;
        h.update(1.0f / 60);
        CHECK(h.streakCount == 0, "no streak without the perk");
    }

    // Damage plating: -4% per level, capped at 35%, stacks with the aegis shield.
    {
        neon::Game g = fresh();
        CHECK(near(g.damageTakenMul(), g.companionIndex == 4 ? .45f : 1.0f), "no plating baseline");
        g.companionIndex = 1;  // drone: no shield
        g.upLevel[neon::UP_PLATING] = 5;
        CHECK(near(g.damageTakenMul(), 0.80f), "plating lv5 = -20% damage taken");
        g.upLevel[neon::UP_PLATING] = 50;
        CHECK(near(g.damageTakenMul(), 0.65f), "plating capped at -35%");
        g.upLevel[neon::UP_PLATING] = 5; g.companionIndex = 4;  // aegis
        CHECK(near(g.damageTakenMul(), 0.45f * 0.80f), "plating stacks with aegis");
        g.companionIndex = 1;
        g.enemies.push_back({neon::CHASER, g.playerX, g.playerY, 1e9f, 13, 0, 10, 0, 1, 0, 0}); g.enemies.back().maxHp = 1e9f; g.enemies.back().uid = 5;
        g.spawnLeft = 0;
        g.update(1.0f / 60);
        CHECK(near(g.playerHp, 100.0f - 10.0f * 0.80f), "touch damage is reduced by plating");
    }

    // Adrenaline: only below 40% HP, -8% fire interval per level, floor 0.07s.
    {
        neon::Game g = fresh();
        g.upLevel[neon::UP_ADRENALINE] = 5;
        CHECK(near(g.fireInterval(), 0.5f), "adrenaline inactive at full health");
        g.playerHp = 39.0f;
        CHECK(near(g.fireInterval(), 0.5f * 0.6f), "adrenaline lv5 below 40% HP: -40% interval");
        g.playerHp = 41.0f;
        CHECK(near(g.fireInterval(), 0.5f), "adrenaline off just above 40% HP");
        g.upLevel[neon::UP_OVERCLOCK] = 6; g.playerHp = 10;
        CHECK(g.fireInterval() >= neon::perk::MIN_FIRE_INTERVAL - 1e-6f && near(g.fireInterval(), 0.2f * 0.6f), "adrenaline stacks with overclock above the floor");
    }

    // Brain chip: +8% XP per level; Level surge: heal 10% max HP per level gained.
    {
        neon::Game a = fresh(2), b = fresh(2);
        b.upLevel[neon::UP_BRAINCHIP] = 5;
        a.spawnLeft = b.spawnLeft = 0;
        a.orbs.push_back({a.playerX, a.playerY, 10.0f, 0});
        b.orbs.push_back({b.playerX, b.playerY, 10.0f, 0});
        a.update(1.0f / 60); b.update(1.0f / 60);
        CHECK(near(a.xp, 10.0f) && near(b.xp, 14.0f), "brain chip lv5 = +40% XP");
        b.upLevel[neon::UP_XPBOOST] = 2;  // temporary power stacks multiplicatively: x1.4 x1.6
        b.orbs.push_back({b.playerX, b.playerY, 10.0f, 0});
        const float before = b.xp;
        b.update(1.0f / 60);
        CHECK(near(b.xp - before, 10.0f * 1.4f * 1.6f), "brain chip stacks with xpboost");

        neon::Game g = fresh(3);
        g.spawnLeft = 0; g.upLevel[neon::UP_SURGE] = 2; g.playerHp = 50;
        g.orbs.push_back({g.playerX, g.playerY, 100.0f, 0});
        g.update(1.0f / 60);
        CHECK(g.levelUpPending && g.level == 2, "orb grants a level");
        CHECK(near(g.playerHp, 70.0f), "surge lv2 heals 20% of max HP on level-up");
        g.pickUpgrade(0);
        neon::Game n = fresh(3);
        n.spawnLeft = 0; n.playerHp = 50;
        n.orbs.push_back({n.playerX, n.playerY, 100.0f, 0});
        n.update(1.0f / 60);
        CHECK(near(n.playerHp, 50.0f), "no surge without the perk");
    }

    // Orb magnet: +25% range per level on top of the current range, never above the hard cap.
    {
        neon::Game g = fresh();
        const float base = g.magnetRadius();
        g.upLevel[neon::UP_ORBMAGNET] = 4;
        CHECK(near(g.magnetRadius(), base * 2.0f, .01f), "orb magnet lv4 doubles the range");
        g.upLevel[neon::UP_MAGNET] = 18;
        CHECK(g.magnetRadius() <= neon::base::MAGNET * neon::base::MAGNET_MUL_CAP + .01f, "orb magnet never exceeds the hard cap");
    }

    // New perks are offered on level-up and never exceed their max level.
    {
        bool offered[neon::kUpgradeCount] = {};
        bool overMax = false;
        for (unsigned seed = 1; seed <= 20; seed++) {
            neon::Game g = fresh(seed);
            g.spawnLeft = 0;
            g.orbs.push_back({g.playerX, g.playerY, 30000.0f, 0});  // dozens of queued level-ups
            g.update(1.0f / 60);
            int guard = 0;
            while (g.levelUpPending && guard++ < 500) {
                for (int i = 0; i < g.choiceCount; i++) offered[g.choices[i]] = true;
                g.pickUpgrade(guard % g.choiceCount);
            }
            for (int i = 0; i < neon::kUpgradeCount; i++) if (g.upLevel[i] > neon::kUpgrades[i].maxLevel) overMax = true;
        }
        CHECK(!overMax, "upgrade levels never exceed their max");
        for (int id : {neon::UP_STREAK, neon::UP_BRAINCHIP, neon::UP_PLATING, neon::UP_ADRENALINE, neon::UP_SURGE, neon::UP_ORBMAGNET})
            CHECK(offered[id], "every new perk shows up in level-up choices");
    }

    // Soak test: 10 simulated minutes with every perk maxed stays finite, bounded and consistent.
    {
        neon::Game g = fresh(77);
        for (int i = 0; i < neon::kUpgradeCount; i++) g.upLevel[i] = neon::kUpgrades[i].maxLevel;
        for (int i = 0; i < neon::kUpgradeCount; i++) if (neon::kUpgrades[i].temp) g.tempTimer[i] = 1e9f;
        g.playerMaxHp = neon::base::HP_CAP; g.playerHp = g.playerMaxHp;
        bool ok = true; int maxStreak = 0, deaths = 0;
        for (int i = 0; i < 60 * 600 && ok; i++) {
            const auto j = g.joystick();
            g.touch(j.cx + std::cos(i * .01f) * j.maxTravel, j.cy + std::sin(i * .013f) * j.maxTravel, i ? 1 : 0);
            if (g.levelUpPending) g.pickUpgrade(0);
            if (g.gameOver) { deaths++; g.start(); for (int k = 0; k < neon::kUpgradeCount; k++) g.upLevel[k] = neon::kUpgrades[k].maxLevel; for (int k = 0; k < neon::kUpgradeCount; k++) if (neon::kUpgrades[k].temp) g.tempTimer[k] = 1e9f; g.playerMaxHp = neon::base::HP_CAP; g.playerHp = g.playerMaxHp; }
            g.update(1.0f / 60);
            maxStreak = std::max(maxStreak, g.streakCount);
            if (!std::isfinite(g.playerHp) || !std::isfinite(g.xp) || !std::isfinite(g.playerX) || g.playerHp > g.playerMaxHp + .01f || g.streakCount > neon::perk::STREAK_MAX) ok = false;
        }
        CHECK(ok, "soak: state stays finite and within limits with all perks maxed");
        CHECK(maxStreak > 0, "soak: streak builds up during real play");
        std::printf("soak: wave=%d level=%d kills=%d maxStreak=%d deaths=%d\n", g.wave, g.level, g.kills, maxStreak, deaths);
    }
    std::printf(fails ? "FAILED (%d)\n" : "OK\n", fails);
    return fails ? 1 : 0;
}
