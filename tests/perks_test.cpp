// Headless tests for the perk upgrades (Part D / D1): values checked against js/systems/perks.js.
// Build (all simulation units, no GL):
//   G=app/src/main/cpp/game; g++ -std=c++17 -O1 -Wall -Wextra -I$G tests/perks_test.cpp $(ls $G/*.cpp | grep -v Renderer.cpp) -o perks_test && ./perks_test
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "Game.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)
static bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }

static neon::Game fresh(unsigned seed = 1) {
    neon::Game g(seed);
    g.resize(1080, 1920, 2.0f);  // 540 x 960 dp
    g.start();
    return g;
}
static neon::Enemy dead(float x) { neon::Enemy e{neon::CHASER, x, 0.0f, 0, 13, 0, 0, 0, 1, 0, 0}; return e; }
static neon::Enemy dummy(float x, float y) { neon::Enemy e{neon::CHASER, x, y, 1e9f, 13, 0, 0, 0, 1, 0, 0}; e.maxHp = 1e9f; return e; }

int main() {
    // streak: +1 stack per kill (max 10), +1.2% damage per stack per level, fades after 3 s without a kill
    {
        neon::Game g = fresh();
        g.upLevel[neon::UP_STREAK] = 2; g.spawnLeft = 0;
        for (int i = 0; i < 3; i++) g.enemies.push_back(dead(50.0f));
        g.enemies.push_back(dummy(30.0f, 30.0f));
        const float before = g.damageMul();
        g.update(1.0f / 60);
        CHECK(g.streakN == 3, "streak: three kills -> three stacks");
        CHECK(near(g.damageMul() / before, 1.0f + 3 * .012f * 2, 1e-3f), "streak: damage x(1 + stacks*1.2%*level)");
        for (int i = 0; i < 30; i++) g.enemies.push_back(dead(50.0f));
        g.update(1.0f / 60);
        CHECK(g.streakN == 10, "streak: capped at 10 stacks");
        for (int i = 0; i < 200; i++) { g.enemies.erase(std::remove_if(g.enemies.begin(), g.enemies.end(), [](const neon::Enemy& e) { return e.hp > 1e8f; }), g.enemies.end()); g.enemies.push_back(dummy(3000.0f, 3000.0f)); g.update(1.0f / 60); }
        CHECK(g.streakN == 0, "streak: fades after 3 s");
        neon::Game h = fresh(); h.spawnLeft = 0;
        h.enemies.push_back(dead(50.0f)); h.enemies.push_back(dummy(30.0f, 30.0f));
        h.update(1.0f / 60);
        CHECK(h.streakN == 0, "streak: nothing without the perk");
    }
    // adrenaline: only under 40% HP, -8% interval per level, floor 0.07 s applied AFTER the base 0.2 s floor (playerRate)
    {
        neon::Game g = fresh();
        g.upLevel[neon::UP_ADRENALINE] = 5;
        CHECK(near(g.fireInterval(), 0.5f), "adrenaline: inactive at full HP");
        g.playerHp = 39.0f;
        CHECK(near(g.fireInterval(), 0.5f * 0.6f), "adrenaline lv5 below 40% HP: x0.6");
        g.playerHp = 41.0f;
        CHECK(near(g.fireInterval(), 0.5f), "adrenaline: off above 40% HP");
        g.upLevel[neon::UP_OVERCLOCK] = 6; g.playerHp = 10.0f;
        CHECK(near(g.fireInterval(), 0.2f * 0.6f), "adrenaline goes below the 0.2 s base floor (down to 0.07 s)");
        g.upLevel[neon::UP_ADRENALINE] = 5; g.rb[neon::RB_RATE] = 5.0f;
        CHECK(g.fireInterval() >= .07f - 1e-6f, "adrenaline never below 0.07 s");
    }
    // brainchip + surge
    {
        neon::Game a = fresh(2), b = fresh(2);
        b.upLevel[neon::UP_BRAINCHIP] = 5; a.spawnLeft = b.spawnLeft = 0;
        a.enemies.push_back(dummy(3000.0f, 3000.0f)); b.enemies.push_back(dummy(3000.0f, 3000.0f));
        a.orbs.push_back({a.playerX, a.playerY, 10.0f, 0}); b.orbs.push_back({b.playerX, b.playerY, 10.0f, 0});
        a.update(1.0f / 60); b.update(1.0f / 60);
        CHECK(near(a.xp, 10.0f) && near(b.xp, 14.0f), "brainchip lv5: +40% XP");
        neon::Game g = fresh(3); g.spawnLeft = 0; g.upLevel[neon::UP_SURGE] = 2; g.playerHp = 50.0f;
        g.enemies.push_back(dummy(3000.0f, 3000.0f));
        g.orbs.push_back({g.playerX, g.playerY, 100.0f, 0});
        g.update(1.0f / 60);
        CHECK(g.level == 2 && near(g.playerHp, 70.0f), "surge lv2: +20% max HP on level-up");
    }
    // blades: endless = fade 3 waves after the pick, other modes = 40 s
    {
        neon::Game g = fresh(); g.spawnLeft = 0;
        g.enemies.push_back(dummy(3000.0f, 3000.0f));
        g.upLevel[neon::UP_BLADES] = 2; g.tempTimer[neon::UP_BLADES] = neon::kBladeSeconds; g.bladeStartWave = 4; g.wave = 4;
        for (int i = 0; i < 60 * 45; i++) g.update(1.0f / 60);  // 45 s in the same wave: still there in endless
        CHECK(g.upLevel[neon::UP_BLADES] == 2 && g.bladeCount() == 2, "blades endless: still active after 45 s (same wave)");
        g.wave = 6; g.update(1.0f / 60);
        CHECK(g.upLevel[neon::UP_BLADES] == 2, "blades endless: still active 2 waves later");
        g.wave = 7; g.update(1.0f / 60);
        CHECK(g.upLevel[neon::UP_BLADES] == 0 && g.bladeCount() == 0, "blades endless: gone after 3 waves");
        neon::Game s = fresh(); s.startStory(3); s.spawnLeft = 0;
        s.enemies.push_back(dummy(3000.0f, 3000.0f));
        s.upLevel[neon::UP_BLADES] = 3; s.tempTimer[neon::UP_BLADES] = neon::kBladeSeconds;
        for (int i = 0; i < 60 * 39; i++) s.update(1.0f / 60);
        CHECK(s.upLevel[neon::UP_BLADES] == 3 && s.bladeCount() == 3, "blades story: active at 39 s");
        for (int i = 0; i < 60 * 2; i++) s.update(1.0f / 60);
        CHECK(s.upLevel[neon::UP_BLADES] == 0, "blades story: gone after 40 s");
        neon::Game d = fresh(); d.spawnLeft = 0; d.enemies.push_back(dummy(3000.0f, 3000.0f));
        d.upLevel[neon::UP_BLADES] = 1; d.tempTimer[neon::UP_BLADES] = neon::kBladeSeconds;
        d.update(1.0f / 60);
        CHECK(d.bladeCount() == 1, "blades: one blade at lv1");
    }
    // blades damage: 10 + wave*1.2 per hit, 0.45 s between hits per enemy
    {
        neon::Game g = fresh(); g.spawnLeft = 0; g.wave = 5;
        g.upLevel[neon::UP_BLADES] = 1; g.tempTimer[neon::UP_BLADES] = 40.0f; g.bladeStartWave = 5;
        float bx, by; g.bladePos(0, bx, by);
        g.enemies.push_back(dummy(bx, by));
        g.enemies.back().hp = 1000.0f; g.enemies.back().maxHp = 1000.0f;
        g.update(1.0f / 60);
        CHECK(near(g.enemies.back().hp, 1000.0f - (10 + 5 * 1.2f), 1e-2f), "blades: 10 + wave*1.2 damage on contact");
    }
    // orbmagnet: +25%/level on the pickup range (capped), lv5 pulse every 20 s pulls on-screen orbs at 700 px/s for 1 s
    {
        neon::Game g = fresh();
        const float base = g.magnetRadius();
        g.upLevel[neon::UP_ORBMAGNET] = 4;
        CHECK(near(g.magnetRadius(), base * 2.0f, .01f), "orbmagnet lv4: range x2");
        g.upLevel[neon::UP_MAGNET] = 18;
        CHECK(g.magnetRadius() <= neon::base::MAGNET * neon::base::MAGNET_MUL_CAP + .01f, "orbmagnet: never above the hard cap");

        neon::Game p = fresh(); p.spawnLeft = 0; p.enemies.push_back(dummy(3000.0f, 3000.0f));
        p.upLevel[neon::UP_ORBMAGNET] = 5;
        const float k = 2.0f / p.height;
        p.orbs.push_back({p.playerX, p.playerY + 420 * k, 5.0f, 0});  // on screen (hh = 496 dp), far outside the pickup range
        const float y0 = p.orbs[0].y;
        for (int i = 0; i < 60 * 19; i++) p.update(1.0f / 60);
        CHECK(near(p.orbs[0].y, y0, 1e-4f) && p.omActive <= 0, "orbmagnet lv5: no pull before 20 s");
        for (int i = 0; i < 60 * 2; i++) p.update(1.0f / 60);   // 20 s mark passed: 1 s pulse at 700 px/s
        CHECK(p.orbs.empty() && near(p.xp, 5.0f), "orbmagnet lv5: the pulse pulled the far orb in and it was collected");
        neon::Game q = fresh(); q.spawnLeft = 0; q.enemies.push_back(dummy(3000.0f, 3000.0f));
        q.upLevel[neon::UP_ORBMAGNET] = 4; q.orbs.push_back({q.playerX, q.playerY + 420 * k, 5.0f, 0});
        for (int i = 0; i < 60 * 25; i++) q.update(1.0f / 60);
        CHECK(near(q.orbs[0].y, q.playerY + 420 * k, 1e-4f), "orbmagnet lv4: no pulse");
    }
    // nuke: unlock at level 10, +6 charge per kill (x rate), 100 charge = 1 ready, max 3 (+charges), damage 230..550, radius 280..450
    {
        neon::Game g = fresh(); g.spawnLeft = 0;
        g.enemies.push_back(dummy(3000.0f, 3000.0f));
        g.enemies.push_back(dead(50.0f));
        g.update(1.0f / 60);
        CHECK(g.nukeCharge == 0.0f && g.nukeReady == 0, "nuke: locked below level 10");
        g.level = 10;
        for (int i = 0; i < 17; i++) g.enemies.push_back(dead(50.0f));
        g.update(1.0f / 60);
        CHECK(g.nukeReady == 1 && g.nukeCharge == 0.0f && g.nukeMaxReady() == 1, "nuke: 17 kills x6 -> exactly ONE nuke is stored (cap 1), the extra charge is dropped");
        CHECK(g.nuke() && g.nukeReady == 0, "nuke: fires and consumes a charge");
        g.upLevel[neon::UP_NUKE_CHARGES] = 2;
        CHECK(g.nukeMaxReady() == 3, "nuke: the in-run nuke-charges upgrade adds one stored nuke per level");
        {   // owner: shop nukeStart lv1/2/3 -> 2/3/4 stored; nuke kills never charge the next nuke; level 10 hands out the first nuke
            neon::Game h = fresh(); int lv[neon::Game::kMetaCount] = {}; lv[neon::Game::M_NUKESTART] = 3; h.setMeta(lv, neon::Game::kMetaCount);
            CHECK(h.nukeMaxReady() == 4, "nuke: shop level 3 -> 4 stored");
            lv[neon::Game::M_NUKESTART] = 1; h.setMeta(lv, neon::Game::kMetaCount);
            CHECK(h.nukeMaxReady() == 2, "nuke: shop level 1 -> 2 stored");
            neon::Game k = fresh(); k.spawnLeft = 0; k.level = 10; k.nukeReady = 1;
            k.enemies.push_back(dummy(3000.0f, 3000.0f));
            neon::Enemy v = dead(50.0f); v.hp = 5; v.x = k.playerX + .05f; v.y = k.playerY; k.enemies.push_back(v);
            const float c0 = k.nukeCharge;
            CHECK(k.nuke(), "nuke: fired for the kill test");
            k.update(1.0f / 60);
            CHECK(k.nukeCharge == c0 && k.nukeReady == 0, "nuke: a kill made by the nuke does not charge the next nuke");
        }
    }
    // soak: 10 simulated minutes with every non-temp upgrade maxed stays finite and bounded
    {
        neon::Game g = fresh(77);
        for (int i = 0; i < neon::kUpgradeCount; i++) g.upLevel[i] = neon::kUpgrades[i].maxLevel;
        for (int i = 0; i < neon::kUpgradeCount; i++) g.tempTimer[i] = 1e9f;
        g.playerMaxHp = neon::base::HP_CAP; g.playerHp = g.playerMaxHp; g.level = 12;
        bool ok = true; int deaths = 0;
        for (int i = 0; i < 60 * 600 && ok; i++) {
            const auto j = g.joystick();
            g.touch((j.cx + std::cos(i * .01f) * j.maxTravel) * g.pxPerDp, (j.cy + std::sin(i * .013f) * j.maxTravel) * g.pxPerDp, i ? 1 : 0);
            if (g.relicPending) g.pickRelic(0); if (g.levelUpPending) g.pickUpgrade(0);
            if (g.gameOver) { deaths++; g.start(); for (int k = 0; k < neon::kUpgradeCount; k++) { g.upLevel[k] = neon::kUpgrades[k].maxLevel; g.tempTimer[k] = 1e9f; } g.playerMaxHp = neon::base::HP_CAP; g.playerHp = g.playerMaxHp; }
            g.update(1.0f / 60);
            if (!std::isfinite(g.playerHp) || !std::isfinite(g.xp) || !std::isfinite(g.playerX) || g.playerHp > g.playerMaxHp + .01f || g.streakN > 10) ok = false;
        }
        CHECK(ok, "soak: state stays finite and within limits");
        std::printf("soak: wave=%d level=%d kills=%d deaths=%d\n", g.wave, g.level, g.kills, deaths);
    }
    std::printf(fails ? "FAILED (%d)\n" : "OK\n", fails);
    return fails ? 1 : 0;
}
