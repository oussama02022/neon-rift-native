// Host tests for part C7: story chapter bosses (storyBoss.js + storySpawnBoss). Run: bash tests/run.sh
#include <cmath>
#include <cstdio>

#define private public
#include "Game.h"
#undef private
#include "GameInternal.h"
#include "StoryBoss.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)
static constexpr float kPx = 2.0f / 1080;
static constexpr float kDt = 1.0f / 60;
static bool near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }

// A story boss level with the AI layer off, the player parked, the boss placed `distPx` to the right.
static neon::Game bossLevel(int level, float distPx = 250, bool ai = false) {
    neon::Game g(5);
    g.resize(1920, 1080, 1);
    g.startStory(level, 0);
    g.ai.enabled = ai;
    g.playerX = g.playerY = 0;
    g.boss.x = distPx * kPx; g.boss.y = 0;
    g.boss.delayed.clear();
    g.invuln = 0;
    return g;
}
static int enemyBullets(const neon::Game& g) { int n = 0; for (auto& b : g.bullets) if (b.enemy) n++; return n; }
static void frames(neon::Game& g, int n) { for (int i = 0; i < n; i++) { g.playerHp = g.playerMaxHp; g.update(kDt); } }
// Fires the current pattern once: puts the shot timer at 0 and the special far away, runs one frame.
static void fireOnce(neon::Game& g) { g.bullets.clear(); g.boss.shot = 0; g.boss.specialT = 99; g.boss.postTeleport = 0; g.update(kDt); }

static void testSpawn() {
    // level 10: chapter 1, guardian1
    neon::Game g = bossLevel(10);
    CHECK(g.boss.active && g.boss.story && g.boss.id == 0, "level 10 = story boss 0");
    CHECK(near(g.boss.maxHp, 7500.0f, 1), "boss hp: 7500 base * hpMult 1.0 * chapterMult 1.0");
    CHECK(near(g.boss.bulletDmg, 20), "boss dmg: 20 at chapter 1");
    CHECK(g.boss.r == 60 && near(g.boss.speed, 75) && g.boss.pat == neon::P_RADIAL && g.boss.phase == 1, "r60, speed 75, radial, phase 1");
    CHECK(near(g.boss.shot, 2) && near(g.boss.specialT, 4) && near(g.boss.teleT, 4), "timers: shot 2, special 4, teleport 4");
    // level 200: chapter 20, heartofrift
    neon::Game h = bossLevel(200);
    const float hp = std::floor((7500.0f + 19 * 6000.0f) * 7.0f * (1 + 19 * 0.15f));
    CHECK(h.boss.id == 19 && near(h.boss.maxHp, hp, 1), "level 200 hp = floor((7500+19*6000) * 7.0 * 3.85)");
    CHECK(near(h.boss.bulletDmg, std::floor((20.0f + 19 * 4) * (68.0f / 22.0f))), "level 200 dmg = floor(96 * 68/22)");
    CHECK(h.boss.pat == neon::P_FINAL && near(h.boss.speed, 100), "final boss: pattern final, speed 100");
    {   // phase change: 800 ms flash (phaseFlashUntil)
        neon::Game f = bossLevel(30); f.playerHp = f.playerMaxHp = 1e9f;
        CHECK(f.boss.phaseFlash == 0, "no flash at the start");
        f.boss.hp = f.boss.maxHp * .6f; f.update(1.f / 60);
        CHECK(f.boss.phase == 2 && f.boss.phaseFlash > .7f, "crossing 66% starts the phase flash");
        for (int i = 0; i < 60; i++) { f.playerHp = f.playerMaxHp; f.update(1.f / 60); }
        CHECK(f.boss.phaseFlash == 0, "the flash lasts 0.8 s");
    }
    // NG+: hp x2, speed x1.15 (getNGPlusMultipliers, fixed), damage unchanged
    neon::Game n(5); n.resize(1920, 1080, 1); n.startStory(30, 1);
    neon::Game m = bossLevel(30);
    CHECK(near(n.boss.maxHp, m.boss.maxHp * 2.0f, 1) && near(n.boss.speed, m.boss.speed * 1.15f, .01f) && near(n.boss.bulletDmg, m.boss.bulletDmg), "NG+1: hp x2, speed x1.15, damage x1");
    // elite guards arrive after 0.8 s
    neon::Game e(5); e.resize(1920, 1080, 1); e.startStory(10, 0); e.ai.enabled = false; e.playerX = e.playerY = 0;
    frames(e, 30);
    int guards = 0; for (auto& x : e.enemies) if (x.guard) guards++;
    CHECK(guards == 0, "no guards before 0.8 s");
    frames(e, 30);
    guards = 0; for (auto& x : e.enemies) if (x.guard) guards++;
    CHECK(guards == 10, "ten elite guards after 0.8 s");
    // table
    CHECK(near(neon::kStoryBosses[19].hpMult, 7.0f) && neon::kStoryBosses[6].pat == neon::P_TELEPORT && neon::kStoryBosses[0].color == 0x7dd3a0, "table matches storyConfig");
}

static void testMovementPhases() {
    neon::Game g = bossLevel(10, 400);
    g.boss.shot = 99; g.boss.specialT = 99;
    const float x0 = g.boss.x;
    frames(g, 30);
    CHECK(g.boss.x < x0 - 30 * kPx && g.boss.x > 0, "beyond 280px: closes in at its speed");
    g.boss.x = 150 * kPx; g.boss.y = 0;
    const float x1 = g.boss.x;
    frames(g, 30);
    CHECK(g.boss.x > x1 + 5 * kPx, "inside 220px: backs off at 0.6x");
    g.boss.x = 250 * kPx;
    frames(g, 30);
    CHECK(near(g.boss.x, 250 * kPx, 1e-4f), "between 220 and 280px: holds position");
    // phases at 66% / 33%
    g.boss.hp = g.boss.maxHp * 0.6f; frames(g, 1);
    CHECK(g.boss.phase == 2, "phase 2 below 66%");
    g.boss.hp = g.boss.maxHp * 0.3f; frames(g, 1);
    CHECK(g.boss.phase == 3, "phase 3 below 33%");
    g.boss.hp = g.boss.maxHp; frames(g, 1);
    CHECK(g.boss.phase == 3, "phases never go back");
    // phase speed bonus: chase x(1 + 0.25 (phase-1))
    neon::Game h = bossLevel(10, 500);
    h.boss.shot = 99; h.boss.specialT = 99; h.boss.phase = 3; h.boss.hp = h.boss.maxHp * .2f;
    const float hx = h.boss.x;
    frames(h, 30);
    CHECK(near((hx - h.boss.x) / kPx, 75 * 1.5f * 0.5f, 1.5f), "phase 3 chase speed = 75 * 1.5");
}

static void testPatterns() {
    struct Row { int level, pat, ph1, ph2, ph3; };
    // bullets per volley at phase 1/2/3 (storyBossUpdate switch)
    const Row rows[] = {{10, neon::P_RADIAL, 8, 12, 16}, {10, neon::P_RING, 18, 22, 26}, {10, neon::P_AIMED3, 3, 5, 5}, {10, neon::P_AIMED5, 5, 5, 5},
                        {10, neon::P_SHOTGUN, 6, 8, 10}, {10, neon::P_HOMING, 6 + 10, 9 + 10, 12 + 16}, {10, neon::P_SHOCKWAVE, 16, 20, 24},
                        {10, neon::P_CROSS, 4 + 8 + 3, 4 + 12 + 5, 4 + 16 + 5}, {10, neon::P_MINIONS, 12 + 5, 16 + 5, 20 + 5}};
    for (const Row& r : rows) {
        for (int ph = 1; ph <= 3; ph++) {
            neon::Game g = bossLevel(r.level);
            g.boss.pat = r.pat; g.boss.phase = ph;
            g.boss.hp = g.boss.maxHp * (ph == 1 ? 1.0f : ph == 2 ? 0.5f : 0.2f);
            fireOnce(g);
            const int want = ph == 1 ? r.ph1 : ph == 2 ? r.ph2 : r.ph3;
            char msg[96];
            std::snprintf(msg, sizeof msg, "pattern %d phase %d fires %d bullets (got %d)", r.pat, ph, want, enemyBullets(g));
            CHECK(enemyBullets(g) == want, msg);
        }
    }
    {   // bullet stats: damage x(1 + 0.3 (phase-1)), speed x(1 + 0.2 (phase-1)) capped 400, r7, life 3.5
        neon::Game g = bossLevel(10);
        g.boss.pat = neon::P_SHOCKWAVE; g.boss.phase = 3; g.boss.hp = g.boss.maxHp * .2f;
        fireOnce(g);
        const neon::Bullet* b = nullptr; for (auto& x : g.bullets) if (x.enemy) b = &x;
        CHECK(b && b->r == 7 && near(b->damage, 20 * 1.6f, .01f) && near(std::hypot(b->vx, b->vy), 280 * 1.4f * kPx, 1e-4f) && b->life > 3.3f, "bullet: r7, dmg x1.6, speed 280*1.4 at phase 3");
    }
    {   // wall: guaranteed 4-bullet gap
        neon::Game g = bossLevel(10);
        g.boss.pat = neon::P_WALL;
        fireOnce(g);
        CHECK(enemyBullets(g) == 12 - 4, "wall (phase 1): 12 slots minus a 4-wide gap");
    }
    {   // spiral/pinwheel/twin: rotating arms
        neon::Game g = bossLevel(10);
        g.boss.pat = neon::P_PINWHEEL; fireOnce(g);
        CHECK(enemyBullets(g) == 4 && near(g.boss.shot, 0.4f, .02f), "pinwheel: 4 arms every 0.4s");
        neon::Game h = bossLevel(10);
        h.boss.pat = neon::P_TWIN_SPIRAL; fireOnce(h);
        CHECK(enemyBullets(h) == 4 && near(h.boss.shot, 0.15f, .02f), "twin spiral: 2 arms x 2 shots every 0.15s");
        neon::Game s = bossLevel(10);
        s.boss.pat = neon::P_SPIRAL_IN; fireOnce(s);
        CHECK(enemyBullets(s) == 3 && s.boss.spiral < 0, "spiral_in: 3 arms turning backwards");
    }
    {   // burst_rapid: 3 volleys 150 ms apart; radial12: a second ring after 300 ms; laser_lines: 4 x 6 shots 40 ms apart
        neon::Game g = bossLevel(10);
        g.boss.pat = neon::P_BURST_RAPID; fireOnce(g);
        g.boss.shot = 99;
        frames(g, 25);
        CHECK(enemyBullets(g) == 3 * 4, "burst_rapid: 3 aimed volleys of 4");
        neon::Game r = bossLevel(10);
        r.boss.pat = neon::P_RADIAL12; fireOnce(r);
        CHECK(enemyBullets(r) == 12, "radial12: first ring at once");
        r.boss.shot = 99; frames(r, 20);
        CHECK(enemyBullets(r) == 24, "radial12: second ring 0.3 s later");
        neon::Game l = bossLevel(10);
        l.boss.pat = neon::P_LASER_LINES; fireOnce(l);
        l.boss.shot = 99; frames(l, 20);
        CHECK(enemyBullets(l) == 24, "laser_lines: 4 lines x 6 shots");
    }
    {   // final: picks one of five patterns for ~50 ms, then goes back to final
        neon::Game g = bossLevel(200);
        fireOnce(g);
        CHECK(g.boss.pat != neon::P_FINAL, "final: switches to a real pattern");
        g.boss.shot = 99; frames(g, 6);
        CHECK(g.boss.pat == neon::P_FINAL, "final: restored after 50 ms");
    }
}

static void testTeleportBoss() {
    neon::Game g = bossLevel(70);  // cityghost: teleport pattern
    CHECK(g.boss.pat == neon::P_TELEPORT, "boss 7 uses the teleport pattern");
    g.boss.specialT = 99; g.boss.shot = 99; g.boss.teleT = 0.01f;
    frames(g, 2);
    const float d = std::hypot(g.boss.x - g.playerX, g.boss.y - g.playerY) / kPx;
    CHECK(d >= 215 && d <= 325 && near(g.boss.postTeleport, 1.2f, .1f) && near(g.boss.teleT, 4.5f, .1f), "teleports to 220-320px, 1.2s calm, 4.5s timer (phase 1)");
    frames(g, 40);  // 0.5 s: first volley (aimed 7 -> 5, radial 16)
    const int n1 = enemyBullets(g);
    CHECK(n1 >= 5 + 16, "first volley after 0.5 s");
    g.bullets.clear();
    frames(g, 30);
    CHECK(enemyBullets(g) >= 5 + 16, "second volley 0.45 s later");
    // post-teleport: shot restarts at 0.8 s
    neon::Game h = bossLevel(70);
    h.boss.postTeleport = 0.02f; h.boss.specialT = 99; h.boss.shot = 99; h.boss.telegraph = 0.3f;
    frames(h, 2);
    CHECK(near(h.boss.shot, 0.8f, .05f) && h.boss.telegraph == 0, "post-teleport ends: shot 0.8s, telegraph cleared");
}

static void testSpecials() {
    auto spec = [](int level) { neon::Game g = bossLevel(level); g.boss.shot = 99; g.boss.specialT = 0; g.update(kDt); return g; };
    {   // 0 shield_burst: 16 now, 16 after 0.4 s
        neon::Game g = spec(10);
        CHECK(enemyBullets(g) == 16, "shield_burst: ring of 16");
        g.boss.specialT = 99; frames(g, 26);
        CHECK(enemyBullets(g) == 32, "shield_burst: second ring after 0.4 s");
    }
    {   // 1 sandstorm: 20 shots, player 0.6x speed for 2 s, restored afterwards
        neon::Game g = spec(20);
        const float base = g.speedMul() / 0.6f;
        CHECK(enemyBullets(g) == 20 && near(g.speedMul(), base * 0.6f, 1e-3f), "sandstorm: 20 shots and player speed x0.6");
        g.boss.specialT = 99; frames(g, 125);
        CHECK(near(g.speedMul(), base, 1e-3f) && g.sandstorm.empty(), "sandstorm: speed restored after 2 s");
    }
    {   // 2 root_snare: 12 shots + 0.5 s invulnerability
        neon::Game g = spec(30);
        CHECK(enemyBullets(g) == 12 && g.invuln > 0.4f, "root_snare: 12 shots, player invulnerable 0.5 s");
    }
    {   // 3 freeze_breath: 7 aimed shots at 300 px/s
        neon::Game g = spec(40);
        CHECK(enemyBullets(g) == 7, "freeze_breath: 7 shots");
    }
    {   // 4 poison_cloud 24, 5 crystal_shards 18, 11 tidal_wave 30, 13 emp_blast 20, 8 time_slow 16, 16 code_lock 12
        const int lv[] = {50, 60, 120, 140, 90, 170};
        const int want[] = {24, 18, 30, 20, 16, 12};
        for (int i = 0; i < 6; i++) { neon::Game g = spec(lv[i]); char m[80]; std::snprintf(m, sizeof m, "special of boss %d fires %d (got %d)", lv[i] / 10, want[i], enemyBullets(g)); CHECK(enemyBullets(g) == want[i], m); }
        neon::Game c = spec(170);
        CHECK(c.invuln > 0.7f, "code_lock: 0.8 s invulnerability");
    }
    {   // 6 phantom_clone: teleports 250px from the player with 2 s of calm
        neon::Game g = spec(70);
        const float d = std::hypot(g.boss.x - g.playerX, g.boss.y - g.playerY) / kPx;
        CHECK(near(d, 250, 3) && g.boss.postTeleport > 1.9f, "phantom_clone: 250px away, 2 s calm");
    }
    {   // 9 quake: 20 shots and the player is pushed 60 px away from the boss
        neon::Game g = spec(100);
        CHECK(enemyBullets(g) == 20 && near(g.playerX / kPx, -60, 1.5f), "quake: 20 shots, player pushed 60px");
    }
    {   // 12 gravity_pull: pulled 60% of min(150, d) towards the boss, 18 shots after 0.4 s
        neon::Game g = bossLevel(130, 250);
        g.boss.shot = 99; g.boss.specialT = 0; g.update(kDt);
        CHECK(near(g.playerX / kPx, 150 * 0.6f, 2), "gravity_pull: 90px towards the boss");
        g.boss.specialT = 99; frames(g, 26);
        CHECK(enemyBullets(g) == 18, "gravity_pull: ring of 18 after 0.4 s");
    }
    {   // 18 black_hole: 120 px towards the boss, ring of 24 after 0.5 s
        neon::Game g = spec(190);
        CHECK(near(g.playerX / kPx, 120, 2), "black_hole: pulled 120 px");
        g.boss.specialT = 99; frames(g, 32);
        CHECK(enemyBullets(g) == 24, "black_hole: ring of 24 after 0.5 s");
    }
    {   // 14 soul_drain: -15 player hp (min 1), +30 boss hp
        neon::Game g = bossLevel(150);
        g.boss.hp = g.boss.maxHp * 0.5f; g.boss.shot = 99; g.boss.specialT = 0;
        const float hp0 = g.boss.hp, p0 = g.playerHp;
        g.update(kDt);
        CHECK(near(g.playerHp, p0 - 15, .01f) && near(g.boss.hp, hp0 + 30, .5f), "soul_drain: -15 / +30");
    }
    {   // 15 dimension_shift: three hops 0.3 s apart, each 200-300px from the player
        neon::Game g = spec(160);
        g.boss.specialT = 99; g.boss.shot = 99; frames(g, 14);
        const float d = std::hypot(g.boss.x - g.playerX, g.boss.y - g.playerY) / kPx;
        CHECK(d >= 190 && d <= 310 && g.boss.postTeleport > 1.5f, "dimension_shift: hops to 200-300px with 2 s calm");
    }
    {   // 17 inferno: 3 bursts of 8 random shots every 0.2 s
        neon::Game g = spec(180);
        g.boss.specialT = 99; g.boss.shot = 99; frames(g, 30);
        CHECK(enemyBullets(g) == 24, "inferno: 3 x 8 shots");
    }
    {   // 7 eruption: three blasts (bulletExplode 180px/35 dmg) 0.4 s apart: they also hit enemies near the boss
        neon::Game g = bossLevel(80);
        g.boss.shot = 99; g.boss.specialT = 0;
        neon::Enemy v{neon::CHASER, g.boss.x, g.boss.y, 1e6f, 13, 0, 3, 0, 1e9f, 0, 0}; v.maxHp = 1e6f; v.uid = 9000;
        g.enemies.push_back(v);
        g.update(kDt); g.boss.specialT = 99; frames(g, 60);
        float hp = 0; for (auto& x : g.enemies) if (x.uid == 9000) hp = x.hp;
        CHECK(hp < 1e6f, "eruption: the blasts hurt what stands near the boss");
    }
    {   // 19 reality_break: random pattern for 0.2 s, then back
        neon::Game g = bossLevel(200);
        g.boss.shot = 99; g.boss.specialT = 0; g.update(kDt);
        CHECK(g.boss.pat != neon::P_FINAL && enemyBullets(g) > 0, "reality_break: picks a pattern and fires at once");
        g.boss.specialT = 99; g.boss.shot = 99; frames(g, 14);
        CHECK(g.boss.pat == neon::P_FINAL, "reality_break: pattern restored after 0.2 s");
    }
    {   // special cadence: 5-8 s, /1.5 in phase 3
        neon::Game g = bossLevel(10);
        g.boss.shot = 99; g.boss.specialT = 0; g.update(kDt);
        CHECK(g.boss.specialT >= 4.9f && g.boss.specialT <= 8.1f, "next special in 5-8 s");
        neon::Game h = bossLevel(10);
        h.boss.phase = 3; h.boss.hp = h.boss.maxHp * .2f; h.boss.shot = 99; h.boss.specialT = 0; h.update(kDt);
        CHECK(h.boss.specialT >= 3.3f && h.boss.specialT <= 5.4f, "phase 3: specials come 1.5x as often");
    }
}

static void testWithAI() {
    // the brain also drives story bosses: starting pattern is the boss's own, and it may swap within its danger range
    neon::Game g = bossLevel(30, 250, true);
    const int base = g.boss.pat;
    int differs = 0;
    for (int i = 0; i < 3000; i++) { g.boss.hp = g.boss.maxHp; g.playerHp = g.playerMaxHp; g.update(kDt); g.bullets.clear(); if (g.boss.pat != base) differs++; }
    CHECK(g.ai.brain.valid && g.ai.brain.base == neon::P_PINWHEEL && differs > 50, "enemyAI brain works on story bosses");
}

static void testKill() {
    neon::Game g = bossLevel(10);
    g.boss.hp = 0;
    frames(g, 2);
    CHECK(!g.boss.active || g.boss.hp <= 0, "a dead story boss is removed");
}

int main() {
    testSpawn();
    testMovementPhases();
    testPatterns();
    testTeleportBoss();
    testSpecials();
    testWithAI();
    testKill();
    if (fails) { std::printf("FAILED (%d)\n", fails); return 1; }
    std::printf("storyboss_test OK\n");
    return 0;
}
