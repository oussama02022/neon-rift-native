// Host tests for fire patches / black holes / shockwaves and the evolution on-hit effects (bullet.js, config.js WEAPON_EVOLUTIONS).
#include <cmath>
#include <cstdio>
#define private public
#include "Game.h"
#undef private

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)
static constexpr float kPx = 2.0f / 1080;
static neon::Game fresh() { neon::Game g(3); g.resize(1920, 1080, 1); g.start(); g.spawnLeft = 0; g.enemies.clear(); return g; }
static neon::Enemy dummy(float xPx, float yPx, int uid) {
    neon::Enemy e{neon::CHASER, xPx * kPx, yPx * kPx, 1000, 13, 0, 0, 0, 1e9f, 0, 0}; e.maxHp = 1000; e.uid = uid; return e;
}
static void testFire() {
    neon::Game g = fresh(); g.enemies.push_back(dummy(10, 0, 1)); g.enemies.push_back(dummy(400, 0, 2));
    g.spawnFirePatch(0, 0, 50, 2.0f, 8);
    for (int i = 0; i < 60; i++) g.updateAreas(1.0f / 60);
    CHECK(std::fabs(g.enemies[0].hp - (1000 - 8 * 3)) < .01f, "patch burns every 0.4 s (t=0,.4,.8 -> 3 ticks in 1 s)");
    CHECK(g.enemies[1].hp == 1000, "far enemy not burned");
    for (int i = 0; i < 90; i++) g.updateAreas(1.0f / 60);
    CHECK(g.firePatches.empty(), "patch expires after its duration");
}
static void testBlackHole() {
    neon::Game g = fresh(); g.enemies.push_back(dummy(100, 0, 1));
    g.spawnBlackHole(0, 0, 220, 400, 3.0f, 20);
    const float x0 = g.enemies[0].x;
    for (int i = 0; i < 30; i++) g.updateAreas(1.0f / 60);
    CHECK(g.enemies[0].x < x0, "black hole pulls enemies towards its centre");
    for (int i = 0; i < 200; i++) g.updateAreas(1.0f / 60);
    CHECK(g.blackHoles.empty() && g.enemies[0].hp < 1000 - 20, "black hole ticks and collapses with double damage");
}
static void testShock() {
    neon::Game g = fresh(); g.enemies.push_back(dummy(0, 0, 1)); g.enemies.push_back(dummy(350 - 13, 0, 2));
    g.shocks.push_back({0, 0, .6f, 40});
    for (int i = 0; i < 30; i++) g.updateAreas(1.0f / 60);
    CHECK(g.enemies[0].hp == 1000, "shockwave waits for its delay");
    for (int i = 0; i < 10; i++) g.updateAreas(1.0f / 60);
    CHECK(std::fabs(g.enemies[0].hp - 960) < .01f && g.enemies[1].hp > 1000 - 40 && g.enemies[1].hp < 1000 - 19, "shockwave 40 at the centre, ~50% at the edge");
}
static void hit(neon::Game& g, int weapon, int uid) {
    neon::Bullet b{0, 0, 0, 0, 1, 6, 10, false, neon::KIND_WEAPON + weapon};
    g.weaponHit(b, 0, 0, uid);
}
static void testEvolutionHit() {
    neon::Game g = fresh(); g.enemies.push_back(dummy(0, 0, 1));
    hit(g, 9, 1);
    CHECK(g.blackHoles.empty(), "base grenade makes no black hole");
    for (const auto& e : neon::kEvos) if (e.weapon == 9) g.relicOn[e.relic] = true;
    hit(g, 9, 1);
    CHECK(g.blackHoles.size() == 1 && g.blackHoles[0].r == 220 && g.blackHoles[0].life == 3.0f, "black_hole evolution: radius 220, 3 s");
    neon::Game s = fresh(); s.enemies.push_back(dummy(0, 0, 1));
    for (const auto& e : neon::kEvos) if (e.weapon == 5) s.relicOn[e.relic] = true;
    hit(s, 5, 1);
    CHECK(s.shocks.size() == 1 && s.shocks[0].dmg == 40 && std::fabs(s.shocks[0].t - .6f) < 1e-4f, "supernova queues its 0.6 s shockwave");
    CHECK(s.enemies[0].hp <= 1000 - 220 + .01f, "supernova blast does 220");
    neon::Game m = fresh(); m.enemies.push_back(dummy(0, 0, 1));
    for (const auto& e : neon::kEvos) if (e.weapon == 0) m.relicOn[e.relic] = true;
    hit(m, 0, 1);
    CHECK(m.firePatches.size() == 1 && m.firePatches[0].r == 50 && m.firePatches[0].max == 2.0f, "meteor_shot leaves a 2 s fire patch");
}
static void testBounce() {
    neon::Game g = fresh();
    g.enemies.push_back(dummy(0, 0, 1)); g.enemies.push_back(dummy(200, 0, 2)); g.enemies.push_back(dummy(800, 0, 3));
    neon::Bullet b{0, 0, 600 * kPx, 0, 1, 6, 10, false, neon::KIND_WEAPON + 6};
    b.pierce = 999; b.bounce = 8; b.bounceRange = 260;
    g.weaponHit(b, 0, 0, 1);
    CHECK(b.bounceCount == 1 && b.vx > 0 && b.life >= .5f, "disc bounces to the next enemy within 260 px");
    g.weaponHit(b, g.enemies[1].x, g.enemies[1].y, 2);
    CHECK(b.pierce == 0, "no enemy within range: the disc is consumed");
    neon::Bullet c{0, 0, 1, 0, 1, 6, 10, false, neon::KIND_WEAPON + 3}; c.pierce = 999; c.bounce = 2; c.bounceRange = 300;
    c.bounceCount = 2; g.weaponHit(c, 0, 0, 1);
    CHECK(c.pierce == 0, "bounce budget exhausted ends the bullet");
}
static void testStorm() {
    neon::Game g = fresh(); g.enemies.push_back(dummy(100, 0, 1)); g.enemies.push_back(dummy(600, 0, 2));
    for (const auto& e : neon::kEvos) if (e.weapon == 7) g.relicOn[e.relic] = true;
    for (int i = 0; i < 125; i++) g.updateAreas(1.0f / 60);
    CHECK(std::fabs(g.enemies[0].hp - 950) < .01f && g.enemies[1].hp == 1000, "storm_caller strikes the nearest enemy in 280 px for 50 every 2 s");
}
int main() { testFire(); testBlackHole(); testShock(); testEvolutionHit(); testBounce(); testStorm();
    if (fails) { std::printf("%d failures\n", fails); return 1; }
    std::printf("areas_test OK\n"); return 0; }
