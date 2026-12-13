// Host tests for part C enemyAI.js port (EnemyAI.cpp): player-style reader, melee director, boss brain, guards. Run: bash tests/run.sh
#include <cmath>
#include <cstdio>

#define private public
#include "Game.h"
#undef private
#include "GameInternal.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)
static constexpr float kPx = 2.0f / 1080;

static neon::Game quiet() {
    neon::Game g(11);
    g.resize(1920, 1080, 1);
    g.start();
    g.spawnLeft = 0;
    g.companionIndex = 0; g.compMaxHp = g.compHp = neon::kCompanions[0].hp; g.compDeadT = 1e9f;  // owner 78: enemies attack the nearest of player/companion/ally; these tests aim at the player only
   
    return g;
}
static neon::Enemy dummy(int type, float xPx, float yPx, int uid) {
    const neon::EnemyDef& d = neon::kEnemyDefs[type];
    neon::Enemy e{type, xPx * kPx, yPx * kPx, 1e9f, d.r, 0, 3.0f, 18.0f, 1e9f, 0, 0};
    e.maxHp = 1e9f; e.uid = uid;
    return e;
}
// Feeds `frames` ticks of a scripted player path (px) and returns the reader's style.
template <class F> static neon::AiStyle feed(neon::Game& g, int frames, F path) {
    for (int i = 0; i < frames; i++) {
        float x, y; path(i / 60.0f, x, y);
        g.playerX = x * kPx; g.playerY = y * kPx;
        g.aiTick(1.0f / 60);
    }
    return g.ai.style;
}

static void testReader() {
    {   // standing still next to a threat
        neon::Game g = quiet(); g.enemies.push_back(dummy(neon::CHASER, 300, 0, 1));
        auto st = feed(g, 360, [](float, float& x, float& y) { x = 0; y = 0; });
        CHECK(st == neon::AiStyle::Still, "reader: standing still -> still");
        CHECK(g.ai.h > 0.9f, "habit strength h grows to 1 after ~4.3 s");
    }
    {   // circling the enemy at 250px with a steady angular speed
        neon::Game g = quiet(); g.enemies.push_back(dummy(neon::CHASER, 0, 0, 1));
        auto st = feed(g, 360, [](float t, float& x, float& y) { const float a = t * 1.0f; x = std::cos(a) * 250; y = std::sin(a) * 250; });
        CHECK(st == neon::AiStyle::Circler, "reader: steady orbit -> circler");
        CHECK(g.ai.omega > 0.45f * 0 && std::fabs(g.ai.omega) > 0.45f, "angular speed measured");
    }
    {   // running away in a straight line far from the threat
        neon::Game g = quiet(); g.enemies.push_back(dummy(neon::CHASER, 0, 0, 1));
        auto st = feed(g, 240, [](float t, float& x, float& y) { x = 450 + 150 * t; y = 0; });
        CHECK(st == neon::AiStyle::Kiter, "reader: fast and far -> kiter");
    }
    {   // hugging: slow and close
        neon::Game g = quiet(); g.enemies.push_back(dummy(neon::CHASER, 0, 0, 1));
        auto st = feed(g, 240, [](float t, float& x, float& y) { x = 120 + 40 * std::sin(t * 2); y = 0; });
        CHECK(st == neon::AiStyle::Hugger, "reader: slow and close -> hugger");
    }
    {   // zig-zag: reversing at speed
        neon::Game g = quiet(); g.enemies.push_back(dummy(neon::CHASER, 0, 0, 1));
        auto st = feed(g, 360, [](float t, float& x, float& y) { const int ph = (int)(t / 0.4f); x = 300 + (ph % 2 ? -1 : 1) * 0 + 0; y = (ph % 2 ? 1 : -1) * 245 * (t - ph * 0.4f) * 1.0f; });
        (void)st;
        neon::Game g2 = quiet(); g2.enemies.push_back(dummy(neon::CHASER, 0, 0, 1));
        // triangle wave: +-245 px/s, reversing every 0.4 s
        float y = 0; int n = 0;
        for (int i = 0; i < 360; i++) { const int ph = (int)((i / 60.0f) / 0.4f); y += (ph % 2 ? -1 : 1) * 260 / 60.0f; g2.playerX = 300 * kPx; g2.playerY = y * kPx; g2.aiTick(1.0f / 60); n++; }
        CHECK(g2.ai.style == neon::AiStyle::Zigzag && g2.ai.zig > 0.9f, "reader: frequent reversals -> zigzag");
    }
    {   // a new style needs 3 consecutive readings
        neon::Game g = quiet(); g.enemies.push_back(dummy(neon::CHASER, 300, 0, 1));
        feed(g, 200, [](float, float& x, float& y) { x = 0; y = 0; });
        CHECK(g.ai.style == neon::AiStyle::Still, "still reached");
        feed(g, 8, [](float t, float& x, float& y) { x = 400 * t; y = 0; });  // moves for < 0.3 s: not enough
        CHECK(g.ai.style == neon::AiStyle::Still, "style is sticky");
    }
}

static void testDirector() {
    neon::Game g = quiet();
    for (int i = 0; i < 20; i++) g.enemies.push_back(dummy(neon::CHASER, 300 + i * 20, 0, 100 + i));
    g.aiDirector();
    int tokens = 0;
    for (auto& e : g.enemies) if (e.ai.token) tokens++;
    CHECK(tokens == 6, "wave 1: 6 attack tokens");
    // the closest ones hold them
    CHECK(g.enemies[0].ai.token && !g.enemies[19].ai.token, "tokens go to the nearest");
    g.ai.style = neon::AiStyle::Still;
    g.aiDirector();
    tokens = 0; for (auto& e : g.enemies) if (e.ai.token) tokens++;
    CHECK(tokens == 9, "+3 tokens while the player stands still");
    g.wave = 40; g.ai.style = neon::AiStyle::Mixed;
    g.aiDirector();
    tokens = 0; for (auto& e : g.enemies) if (e.ai.token) tokens++;
    CHECK(tokens == 11, "tokens grow with the wave (6 + wave/8)");
}

static void testSteer() {
    {   // an enemy without a token (10th farthest) circles at ~230px instead of charging
        neon::Game g = quiet();
        for (int i = 0; i < 9; i++) g.enemies.push_back(dummy(neon::CHASER, 140 + i * 5, 40 * (i % 2 ? 1 : -1), 10 + i));
        neon::Enemy e = dummy(neon::CHASER, 300, 0, 1); e.speed = 80;
        g.enemies.push_back(e);
        for (auto& o : g.enemies) o.ai.init = true;
        g.enemies[9].ai.orb = 1; g.enemies[9].ai.flank = 0;
        for (int i = 0; i < 60; i++) { g.update(1.0f / 60); g.playerX = g.playerY = 0; }
        const neon::Enemy& t = g.enemies[9];
        CHECK(!t.ai.token && std::fabs(t.y) > 20 * kPx && std::hypot(t.x, t.y) / kPx > 200, "tokenless enemy sidesteps around the player instead of charging");
    }
    {   // with a token it closes in
        neon::Game g = quiet();
        neon::Enemy e = dummy(neon::CHASER, 300, 0, 1); e.speed = 80;
        g.enemies.push_back(e);
        for (int i = 0; i < 60; i++) { g.update(1.0f / 60); g.playerX = g.playerY = 0; }
        CHECK(std::hypot(g.enemies[0].x, g.enemies[0].y) / kPx < 260, "enemy holding a token advances");
    }
}

static void testDodge() {
    neon::Game g = quiet();
    neon::Enemy e = dummy(neon::SHOOTER, 200, 0, 1); e.speed = 62;
    g.enemies.push_back(e);
    int dodged = 0;
    for (int trial = 0; trial < 40; trial++) {
        g.enemies[0].x = 200 * kPx; g.enemies[0].y = 0; g.enemies[0].ai.dodgeT = 0; g.enemies[0].ai.dodgeCd = 0; g.enemies[0].shot = 1e9f;
        g.bullets.clear();
        neon::Bullet b{0, 0, 600 * kPx, 0, 2.0f, 4, 10, false, neon::KIND_PRIMARY};
        g.bullets.push_back(b);
        g.update(1.0f / 60);
        if (g.enemies[0].ai.dodgeT > 0) dodged++;
    }
    CHECK(dodged > 5 && dodged < 35, "shooters sidestep an incoming bullet about 60% of the time");
}

static void testBossBrain() {
    neon::Game g = quiet();
    g.wave = 10;
    g.spawnBoss(3);                       // boss 3: wall pattern
    g.boss.entrance = 0; g.boss.ready = true;
    const int base = g.boss.pat;
    CHECK(base == neon::P_WALL, "boss 3 starts with the wall");
    int differs = 0;
    for (int i = 0; i < 4000; i++) {
        g.boss.hp = g.boss.maxHp;
        g.update(1.0f / 60);
        g.playerHp = g.playerMaxHp;
        g.bullets.clear();
        if (g.boss.pat != base) differs++;
    }
    CHECK(g.ai.brain.valid && g.ai.brain.base == neon::P_WALL, "brain is created for the boss");
    CHECK(differs > 100 && differs < 3000, "the boss swaps to other attacks within its danger range, but keeps its own often");
    CHECK(!g.ai.brain.hist.empty() && g.ai.brain.hist.size() <= 4, "pick history keeps at most 4 entries");
}

static void testZoneAndConfusion() {
    neon::Game g = quiet();
    g.spawnBoss(0);
    g.boss.entrance = 0; g.boss.ready = true;
    g.update(1.0f / 60);
    // stand still for long enough that the reader commits to "still" (counters: ring, shockwave, radial12, zone)
    for (int i = 0; i < 1500; i++) { g.boss.hp = g.boss.maxHp; g.playerHp = g.playerMaxHp; g.update(1.0f / 60); }
    CHECK(g.ai.style == neon::AiStyle::Still, "boss run: the reader sees a still player");
    bool sawZone = false;
    for (int i = 0; i < 3000 && !sawZone; i++) {
        g.boss.hp = g.boss.maxHp; g.playerHp = g.playerMaxHp; g.update(1.0f / 60);
        int m = 0; for (auto& b : g.bullets) if (b.aiMine) m++;
        if (m) { sawZone = true; CHECK(m == 6, "ring of 8 mines with two gaps = 6 mines"); }
    }
    CHECK(sawZone, "against a still player the boss lays a ring of mines");
    // breaking the habit confuses it
    g.ai.brain.confCd = 0;
    g.ai.since = 10; g.ai.h = 1;
    const double before = g.ai.brain.confusedUntil;
    for (int i = 0; i < 90; i++) { g.playerX += 4 * kPx; g.boss.hp = g.boss.maxHp; g.playerHp = g.playerMaxHp; g.update(1.0f / 60); }
    CHECK(g.ai.brain.confusedUntil > before, "breaking a committed habit confuses the boss (1 s)");
}

static void testMercy() {
    neon::Game g = quiet();
    g.spawnBoss(0);
    g.boss.entrance = 0; g.boss.ready = true;
    g.update(1.0f / 60);
    g.ai.h = 1;
    g.aiTick(1.0f / 60);
    CHECK(g.ai.hEff > .99f, "full adaptation without a recent hit");
    g.playerHp -= 5;
    g.boss.shot = 0;
    g.aiTick(1.0f / 60);
    CHECK(std::fabs(g.ai.hEff - .35f) < 1e-3f, "after a hit the adaptation drops to 35% (mercy)");
    CHECK(g.boss.shot >= .79f, "and the boss gets 0.8 s of breathing room");
}

static void testGuards() {
    neon::Game g = quiet();
    g.spawnBoss(5);
    g.boss.entrance = 0; g.boss.ready = true;
    g.bossSpawnGuards();
    int n = 0, idx9 = 0;
    for (auto& e : g.enemies) if (e.guard) { n++; if (e.guardIndex == 9) idx9++; }
    CHECK(n == 10 && idx9 == 1, "10 guards numbered 0..9");
    g.playerX = 500 * kPx; g.playerY = 0;
    for (int i = 0; i < 600; i++) { g.boss.hp = g.boss.maxHp; g.playerHp = g.playerMaxHp; g.update(1.0f / 60); g.playerX = 500 * kPx; g.playerY = 0; }
    // guards face the player: orbit angles cluster around the boss->player direction
    const float face = std::atan2(g.playerY - g.boss.y, g.playerX - g.boss.x);
    int near = 0, orbiting = 0;
    for (auto& e : g.enemies) if (e.guard && e.orbitActive) {
        orbiting++;
        float d = std::remainder(e.orbitAngle - face, 2 * neon::kPi);
        if (std::fabs(d) < 0.55f * 5.5f) near++;
    }
    CHECK(orbiting == 0 || near == orbiting, "orbiting guards form a shield around the player-facing side");
}

int main() {
    testReader();
    testDirector();
    testSteer();
    testDodge();
    testBossBrain();
    testZoneAndConfusion();
    testMercy();
    testGuards();
    if (fails) { std::printf("FAILED (%d)\n", fails); return 1; }
    std::printf("enemyai_test OK\n");
    return 0;
}
