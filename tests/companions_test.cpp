// Host tests for companion skills (js/systems/companionSkills.js). Build/run: bash tests/run.sh
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <vector>
#define private public  // tests poke the skill charge directly
#include "Game.h"
#undef private

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)
static constexpr float kPx = 2.0f / 1080;
static constexpr float kDt = 1.0f / 60;

static neon::Game quiet(int comp) {
    neon::Game g(11);
    g.resize(1920, 1080, 1);
    g.start();
    g.spawnLeft = 0; g.enemies.clear();
    g.companionIndex = comp;
    return g;
}
static neon::Enemy dummy(float xPx, float yPx, int uid) {
    neon::Enemy e{neon::CHASER, xPx * kPx, yPx * kPx, 1e6f, 13, 0, 0, 0, 1e9f, 0, 0};
    e.maxHp = 1e6f; e.uid = uid; return e;
}
static void step(neon::Game& g, int n) { for (int i = 0; i < n; i++) { g.events.clear(); g.update(kDt); } }

static void testCharge() {
    neon::Game g = quiet(3);
    g.enemies.push_back(dummy(1e5f, 0, 1));
    const float c0 = g.compCharge_; step(g, 60);
    CHECK(std::fabs((g.compCharge_ - c0) - 3.0f) < .3f, "medic charges 3.0 per second with enemies present");
}
static void testMedic() {
    neon::Game g = quiet(3);
    g.enemies.push_back(dummy(1e5f, 0, 1));
    g.playerHp = 50; g.compCharge_ = 100;
    step(g, 1);
    CHECK(g.compUses_ == 1 && g.compCharge_ < 5, "medic skill fires when HP < 60%");
    CHECK(g.playerHp > 50 + g.playerMaxHp * .3f, "revive pulse heals ~35% of max HP");
    g.playerHp = 40; g.compCharge_ = 100; step(g, 30);
    CHECK(g.compUses_ == 1, "skill cooldown of 3 s blocks a second use");
    step(g, 200); g.compCharge_ = 100; g.playerHp = 40; step(g, 1);
    CHECK(g.compUses_ == 2, "skill fires again after the cooldown");
}
static void testNotReady() {
    neon::Game g = quiet(3);
    g.enemies.push_back(dummy(1e5f, 0, 1));
    g.playerHp = g.playerMaxHp; g.compCharge_ = 100; step(g, 5);
    CHECK(g.compUses_ == 0 && g.compCharge_ >= 100, "full charge waits for the ready condition");
}
static void testFrost() {
    neon::Game g = quiet(7);
    for (int i = 0; i < 4; i++) g.enemies.push_back(dummy(150 + i * 10, 20, 10 + i));
    g.enemies.push_back(dummy(1e5f, 0, 99));
    g.compCharge_ = 100; step(g, 1);
    int frozen = 0; for (auto& e : g.enemies) if (e.uid < 99 && e.frozen > 2) frozen++;
    CHECK(g.compUses_ == 1 && frozen == 4, "frost skill freezes enemies in 520 px");
    CHECK(g.enemies.back().frozen == 0, "far enemy untouched");
}
static void testWolfKnockback() {
    neon::Game g = quiet(6);
    for (int i = 0; i < 3; i++) g.enemies.push_back(dummy(150, i * 10, 20 + i));
    const float x0 = g.enemies[0].x;
    g.compCharge_ = 100; step(g, 1);
    CHECK(g.compUses_ == 1 && g.enemies[0].x > x0 + 100 * kPx, "wolf howl knocks enemies back ~110 px");
    CHECK(g.compRage_ > 5, "wolf rage lasts ~6 s");
}
static void testAegisClearsBullets() {
    neon::Game g = quiet(4);
    g.enemies.push_back(dummy(1e5f, 0, 1));
    for (int i = 0; i < 5; i++) g.bullets.push_back({g.playerX + 40 * kPx, g.playerY + i * 5 * kPx, 0, 0, 5, 3, 1, true, neon::KIND_ENEMY});
    g.compCharge_ = 100; step(g, 1);
    int left = 0; for (auto& b : g.bullets) if (b.enemy) left++;
    CHECK(g.compUses_ == 1 && left == 0 && g.compDome_ > 3, "aegis dome clears enemy bullets and lasts 4 s");
}
static void testSkillPower() {
    neon::Game g = quiet(3);
    g.enemies.push_back(dummy(1e5f, 0, 1));
    float heal1 = 0, heal3 = 0;
    for (int u = 0; u < 3; u++) {
        g.compSkCd_ = 0; g.compCharge_ = 100; g.compRegen_ = 0; g.playerHp = 10;
        const float before = g.playerHp; step(g, 1);
        const float h = g.playerHp - before; if (u == 0) heal1 = h; if (u == 2) heal3 = h;
    }
    CHECK(heal3 > heal1 * 1.1f, "each use strengthens the skill by 8%");
}
static void testHealth() {  // companions.js: contact damage, death for 20 s, return at full health, regen
    neon::Game g = quiet(1);
    g.update(kDt);
    const float hp0 = g.compHp;
    CHECK(hp0 > 0 && g.compMaxHp == hp0, "companion starts at full health");
    const float orb = neon::kCompanions[1].orbit * kPx;
    neon::Enemy e = dummy(0, 0, 1);
    e.x = g.playerX + std::cos(g.companionAngle) * orb; e.y = g.playerY + std::sin(g.companionAngle) * orb; e.speed = 0;
    g.enemies.push_back(e);
    g.update(kDt);
    CHECK(g.compHp < hp0 && g.compTouchCd > 0, "contact hurts the companion and starts the 0.8 s cooldown");
    g.compHp = 1; g.compTouchCd = 0;
    g.enemies[0].x = g.playerX + std::cos(g.companionAngle) * orb; g.enemies[0].y = g.playerY + std::sin(g.companionAngle) * orb;
    g.update(kDt);
    CHECK(g.compDeadT > 0, "companion dies at 0 hp");
    g.enemies.clear();
    for (int i = 0; i < 60 * 21; i++) { g.playerHp = g.playerMaxHp; g.update(kDt); }
    CHECK(g.compDeadT == 0 && g.compHp == g.compMaxHp, "companion returns at full health after 20 s");
}
int main() {
    testCharge(); testMedic(); testNotReady(); testFrost(); testWolfKnockback(); testAegisClearsBullets(); testSkillPower(); testHealth();
    if (fails) { std::printf("%d failures\n", fails); return 1; }
    std::printf("companions_test OK\n");
    return 0;
}
