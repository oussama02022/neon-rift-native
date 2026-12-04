// Host tests for the meteor shower (js/systems/hazards.js). Build/run: bash tests/run.sh
#include <cmath>
#include <cstdio>
#define private public
#include "Game.h"
#undef private

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)
static constexpr float kPx = 2.0f / 1080;

static neon::Game fresh() { neon::Game g(5); g.resize(1920, 1080, 1); g.start(); g.spawnLeft = 0; g.enemies.clear(); return g; }

static void testSchedule() {
    neon::Game g = fresh();
    g.hazardsOnWave(5); CHECK(g.hazLeft_ == 0, "no shower before wave 6");
    g.hazardsOnWave(6);
    CHECK(g.hazLeft_ == 11 && g.hazAlert_ > 2 && std::fabs(g.hazGap_ - .94f) < 1e-4f, "wave 6: 8+floor(6*0.5)=11 meteors, gap 0.94");
    CHECK(g.hazNextWave_ == 9 || g.hazNextWave_ == 10, "next shower 3 or 4 waves later");
    const int left = g.hazLeft_; g.hazardsOnWave(7); CHECK(g.hazLeft_ == left, "no new shower before nextWave");
    neon::Game b = fresh(); b.hazNextWave_ = 6; b.hazardsOnWave(10);
    CHECK(b.hazLeft_ == 0 && b.hazNextWave_ == 11, "boss waves postpone the shower");
    neon::Game c = fresh(); c.hazardsOnWave(61); CHECK(c.hazLeft_ == 20, "capped at 20 meteors");
}
static void testImpact() {
    neon::Game g = fresh();
    g.wave = 6;
    neon::Enemy e{neon::CHASER, 10 * kPx, 0, 500, 13, 0, 0, 0, 1e9f, 0, 0}; e.maxHp = 500; e.uid = 1;
    g.enemies.push_back(e);
    neon::Enemy far{neon::CHASER, 900 * kPx, 0, 500, 13, 0, 0, 0, 1e9f, 0, 0}; far.maxHp = 500; far.uid = 2;
    g.enemies.push_back(far);
    g.playerX = 0; g.playerY = 0; g.playerHp = 100;
    g.meteors.push_back({0, 0, 60, 0, false, false, .4f, -1});
    for (int i = 0; i < 70; i++) g.updateHazards(1.0f / 60);  // 1.17 s: still warning
    CHECK(g.meteors.size() == 1 && !g.meteors[0].hit && g.playerHp == 100, "warning phase is harmless");
    for (int i = 0; i < 12; i++) g.updateHazards(1.0f / 60);
    CHECK(g.meteors[0].hit, "impact at 1.3 s");
    CHECK(std::fabs(g.enemies[0].hp - (500 - (70 + 6 * 5))) < .01f && g.enemies[1].hp == 500, "enemy in radius takes 70+5*wave, far one untouched");
    CHECK(std::fabs(g.playerHp - (100 - (10 + 6 * .8f))) < .01f, "player takes 10+0.8*wave");
    for (int i = 0; i < 40; i++) g.updateHazards(1.0f / 60);
    CHECK(g.meteors.empty(), "meteor removed 0.45 s after impact");
}
static void testShowerRuns() {
    neon::Game g = fresh();
    g.hazardsOnWave(6);
    int maxActive = 0; bool alert = false;
    for (int i = 0; i < 60 * 40; i++) { g.updateHazards(1.0f / 60); maxActive = std::max<int>(maxActive, g.meteors.size()); alert |= g.hazAlertPending; g.playerHp = 100; }
    CHECK(alert, "alert banner flag raised");
    CHECK(g.hazLeft_ == 0 && maxActive >= 1 && maxActive <= 9, "all meteors spawned, never more than 9 at once");
}
static void testStoryOff() {
    neon::Game g = fresh(); g.storyLevel = 1; g.hazardsOnWave(6);
    for (int i = 0; i < 600; i++) g.updateHazards(1.0f / 60);
    CHECK(g.meteors.empty(), "no meteors in story mode");
}
int main() {
    testSchedule(); testImpact(); testShowerRuns(); testStoryOff();
    if (fails) { std::printf("%d failures\n", fails); return 1; }
    std::printf("hazards_test OK\n");
    return 0;
}
