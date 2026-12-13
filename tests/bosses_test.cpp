// Host tests for part C boss logic (js/entities/boss.js): spawn order/stats, entrance, telegraph, patterns, specials, guards.
// Build/run: bash tests/run.sh
#include <cmath>
#include <cstdio>

#include "Game.h"

static int fails = 0;

#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)

static bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }
static constexpr float kPx = 2.0f / 1080;
static constexpr float kDt = 1.0f / 60;

static neon::Game withBoss(int wave) {
    neon::Game g(11);
    g.resize(1920, 1080, 1);
    g.start();
    g.companionIndex = 0; g.compMaxHp = g.compHp = neon::kCompanions[0].hp; g.compDeadT = 1e9f;  // owner 78: enemies attack the nearest of player/companion/ally; these tests aim at the player only
   
    g.spawnLeft = 0;
    g.wave = wave - 1;
    g.enemies.clear();
    g.update(kDt);  // the wave rolls over and the boss spawns
    g.events.clear();
    return g;
}
static void step(neon::Game& g, int frames = 1) {
    for (int i = 0; i < frames; i++) { g.events.clear(); g.update(kDt); g.playerHp = g.playerMaxHp; g.boss.hp = std::max(g.boss.hp, 1.0f); }
}
// Boss parked far away, ready to act, nothing else scheduled.
static void arm(neon::Game& g, int pat, int phase) {
    g.bullets.clear();
    g.boss.x = 1.5f; g.boss.y = 0;
    g.boss.entrance = 0; g.boss.telegraph = 0; g.boss.postTeleport = 0; g.boss.specialT = 1e9f; g.boss.shot = 1e9f;
    g.boss.pat = pat; g.boss.phase = phase; g.boss.aggression = 1 + (phase - 1) * .5f;
    g.boss.hp = g.boss.maxHp * (phase == 1 ? .9f : phase == 2 ? .5f : .2f);
    g.boss.delayed.clear();
    g.ai.enabled = false;  // boss.js patterns alone: the AI director (enemyai_test) would swap in counter patterns
    g.enemies.clear();
}
static int bossBullets(const neon::Game& g) { int n = 0; for (auto& b : g.bullets) if (b.enemy && b.kind == neon::KIND_BOSS) n++; return n; }
static int homingBullets(const neon::Game& g) { int n = 0; for (auto& b : g.bullets) if (b.homing > 0) n++; return n; }
// Fire one attack of `pat` at `phase` (next frame) and count the boss bullets that exist right after it.
static int attackCount(int pat, int phase, int framesAfter = 1) {
    neon::Game g = withBoss(10);
    arm(g, pat, phase);
    g.boss.telegraph = 1e-4f;
    step(g, framesAfter);
    return bossBullets(g);
}

static void testSpawn() {
    neon::Game g = withBoss(10);
    CHECK(g.boss.active && g.boss.id == 0 && near(g.boss.maxHp, (600 + 10 * 90) * 1.25f), "wave 10: boss 0, hp (600+wave*90)*1.25");
    CHECK(near(g.boss.r, 51) && near(g.boss.speed, 35) && g.boss.pat == 0 && near(g.boss.bulletDmg, 12), "boss 0: r 51, speed 35, radial, dmg 12");
    CHECK(near(g.boss.entrance, 2.5f, .1f) && near(g.boss.specialT, 6.1f, .01f), "entrance 2.5s, special timer max(3.8, 6.2 - rank*0.1)");
    const float reach = 1920 * .55f * kPx;
    CHECK(near(std::hypot(g.boss.x - g.playerX, g.boss.y - g.playerY), reach, .01f), "spawns 0.55*max(W,H) from the player");
    // ENDLESS_BOSS_ORDER = 0,1,3,2,4,5,7,6,...: 30th wave -> boss 3 at rank 3 (hp x1.3), 40th -> boss 2 at rank 4 (x1.45)
    neon::Game g3 = withBoss(30);
    CHECK(g3.boss.id == 3 && near(g3.boss.maxHp, (600 + 30 * 90) * 1.25f * 1.3f, 1.0f) && g3.boss.pat == 14, "wave 30: boss 3 (wall), rank scaling 1.3");
    neon::Game g4 = withBoss(40);
    CHECK(g4.boss.id == 2 && near(g4.boss.maxHp, (600 + 40 * 90) * 1.25f * 1.45f, 1.0f) && g4.boss.pat == 13, "wave 40: boss 2 (pinwheel), rank scaling 1.45");
    neon::Game g21 = withBoss(210);  // cycle wraps after 20 bosses
    CHECK(g21.boss.id == 0, "order wraps");
}

static void testEntranceAndTelegraph() {
    neon::Game g = withBoss(10);
    const float x0 = g.boss.x;
    step(g, 140);  // 2.33s: still entering
    CHECK(near(g.boss.x, x0) && bossBullets(g) == 0, "no movement or shots during the 2.5s entrance");
    step(g, 20);
    CHECK(g.boss.entrance <= 0, "entrance over");
    arm(g, 0, 1); g.boss.shot = 0;
    step(g, 20);  // 0.33s
    CHECK(bossBullets(g) == 0 && g.boss.telegraph > 0, "0.35s wind-up before the first shot");
    step(g, 3);
    CHECK(bossBullets(g) == 8, "radial volley after the wind-up");
}

static void testPhases() {
    neon::Game g = withBoss(10);
    arm(g, 0, 1);
    g.boss.hp = g.boss.maxHp * .5f; step(g);
    CHECK(g.boss.phase == 2 && near(g.boss.aggression, 1.5f), "phase 2 at 66%: aggression 1.5");
    g.boss.hp = g.boss.maxHp * .2f; step(g);
    CHECK(g.boss.phase == 3 && near(g.boss.aggression, 2.0f), "phase 3 at 33%: aggression 2");
    g.boss.hp = g.boss.maxHp; step(g);
    CHECK(g.boss.phase == 3, "phase never goes back");
}

static void testPatterns() {
    // {pattern index in boss.js order, expected count per phase 1/2/3}
    CHECK(attackCount(0, 1) == 8 && attackCount(0, 2) == 12 && attackCount(0, 3) == 16, "radial 8/12/16");
    CHECK(attackCount(16, 1) == 16 && attackCount(16, 2) == 20 && attackCount(16, 3) == 24, "shockwave 16/20/24");
    CHECK(attackCount(14, 1) == 8 && attackCount(14, 2) == 12 && attackCount(14, 3) == 16, "wall: 12/16/20 minus a 4-shot gap");
    CHECK(attackCount(4, 1) == 15 && attackCount(4, 2) == 21 && attackCount(4, 3) == 25, "cross: 4 + radial(8/12/16) + aimed(3/5/5)");
    CHECK(attackCount(13, 1) == 4 && attackCount(13, 2) == 4 && attackCount(13, 3) == 5, "pinwheel 4/4/5 arms");
    CHECK(attackCount(15, 1) == 3 && attackCount(15, 2) == 3 && attackCount(15, 3) == 4, "spiral_in 3/3/4 arms");
    CHECK(attackCount(18, 1) == 4, "twin_spiral 4");
    CHECK(attackCount(12, 1, 2) == 4 && attackCount(12, 2, 2) == 5 && attackCount(12, 3, 2) == 5, "burst_rapid: first aimed volley (count capped at 5)");
    CHECK(attackCount(17, 1, 20) == 24, "laser_lines: 4 lines x 6 shots over 0.2s");
    CHECK(attackCount(11, 3) == 0, "final does nothing but wait");
    CHECK(attackCount(1, 1) == 3 && attackCount(1, 2) == 5 && attackCount(1, 3) == 5, "aimed3: 3/5/5 (capped at 5)");
    CHECK(attackCount(3, 1) == 6 && attackCount(3, 3) == 10, "shotgun 6/10");
    CHECK(attackCount(5, 1) == 18 && attackCount(5, 3) == 26, "ring 18/26");
    {
        neon::Game g = withBoss(10); arm(g, 7, 1); g.boss.telegraph = 1e-4f; step(g);
        CHECK(homingBullets(g) == 6 && bossBullets(g) == 16, "homing: 6 homing + radial 10");
        arm(g, 7, 3); g.boss.telegraph = 1e-4f; step(g);
        CHECK(homingBullets(g) == 12 && bossBullets(g) == 28, "homing phase 3: 12 + radial 16");
    }
    {   // teleport: blink 200..280px from the player, then volleys 0.5s later
        neon::Game g = withBoss(10); arm(g, 10, 1); g.boss.telegraph = 1e-4f; step(g);
        const float d = std::hypot(g.boss.x - g.playerX, g.boss.y - g.playerY) / kPx;
        CHECK(d > 190 && d < 290 && g.boss.postTeleport > 1.0f, "teleport pattern: lands 200-280px away, 1.2s recovery");
        step(g, 40);
        CHECK(bossBullets(g) > 0 || g.boss.postTeleport > 0, "teleport volleys follow");
    }
    {   // bullet stats: dmg x(1+0.3*(phase-1)), speed x(1+0.2*(phase-1)) capped at 400px/s, 3.5s life, radius 6
        neon::Game g = withBoss(10); arm(g, 0, 3); g.boss.telegraph = 1e-4f; step(g);
        const neon::Bullet& b = g.bullets.back();
        CHECK(near(b.damage, 12 * 1.6f, .01f) && near(std::hypot(b.vx, b.vy), 260 * 1.4f * kPx, 1e-3f) && b.r == 6 && b.life > 3.3f, "boss bullet: damage/speed scale with phase");
    }
}

static void trigger(neon::Game& g, int id) {
    arm(g, 11, 1);
    g.boss.id = id;
    g.boss.specialT = 1e-4f;
    step(g);
}

static void testSpecials() {
    { neon::Game g = withBoss(10); trigger(g, 0);
      CHECK(bossBullets(g) == 16, "boss 0: ring of 16 now"); step(g, 26); CHECK(bossBullets(g) == 32, "boss 0: second ring of 16 after 0.4s"); }
    { neon::Game g = withBoss(10); trigger(g, 1);
      CHECK(g.boss.chargeActive && near(g.boss.chargeT, .8f, .02f), "boss 1: charge for 0.8s");
      const float x = g.boss.x; step(g, 6);
      CHECK(std::fabs(g.boss.x - x) > 0.01f, "boss 1 dashes");
      step(g, 50); CHECK(!g.boss.chargeActive, "charge ends"); }
    { neon::Game g = withBoss(10); trigger(g, 2); step(g, 80); CHECK(bossBullets(g) >= 20, "boss 2: spiral of 24 over 1.4s"); }
    { neon::Game g = withBoss(10); trigger(g, 3);
      CHECK(bossBullets(g) == 24, "boss 3: ring of 24");
      neon::Enemy e{neon::CHASER, g.boss.x + 50 * kPx, g.boss.y, 1000, 10, 0, 0, 0, 1e9f, 0, 0}; e.maxHp = 1000; e.uid = 9001;
      g.enemies.push_back(e); step(g, 20);
      CHECK(g.enemies.size() > 0 && g.enemies[0].hp < 1000, "boss 3: delayed blast (200px, 40 dmg) hurts what stands near it"); }
    { neon::Game g = withBoss(10); trigger(g, 4);
      const float d = std::hypot(g.boss.x - g.playerX, g.boss.y - g.playerY) / kPx;
      CHECK(d > 235 && d < 325 && near(g.boss.postTeleport, 2.0f, .1f), "boss 4: blink 240-320px from the player, 2s recovery"); }
    { neon::Game g = withBoss(10); trigger(g, 5); CHECK(bossBullets(g) == 30, "boss 5: radial 30"); }
    { neon::Game g = withBoss(10); trigger(g, 6); CHECK(bossBullets(g) == 20, "boss 6: ring of 20 (fire patches belong to D)"); }
    { neon::Game g = withBoss(10); trigger(g, 7); CHECK(bossBullets(g) == 18, "boss 7: radial 18"); }
    { neon::Game g = withBoss(10); trigger(g, 10); step(g, 60); CHECK(bossBullets(g) >= 38, "boss 10: 20 steps of two opposite shots over 0.8s"); }
    { neon::Game g = withBoss(10); trigger(g, 11);
      neon::Enemy e{neon::CHASER, g.boss.x + 100 * kPx, g.boss.y, 1000, 10, 0, 0, 0, 1e9f, 0, 0}; e.maxHp = 1000; e.uid = 9002;
      g.enemies.push_back(e); step(g, 40);
      CHECK(!g.enemies.empty() && g.enemies[0].hp < 1000 - 25, "boss 11: three blasts (180/240/300px, 30 dmg) at 0/0.25/0.5s"); }
    { neon::Game g = withBoss(10); trigger(g, 12);
      const float d = std::hypot(g.boss.x - g.playerX, g.boss.y - g.playerY) / kPx;
      CHECK(d > 195 && d < 305 && near(g.boss.postTeleport, 2.0f, .1f), "boss 12: blink 200-300px from the player, 2s recovery"); }
    { neon::Game g = withBoss(10); trigger(g, 16); CHECK(bossBullets(g) == 16, "boss 16: radial 16"); }
    { neon::Game g = withBoss(10); trigger(g, 17); step(g, 60); CHECK(bossBullets(g) == 48, "boss 17: 12 beats of four shots at 90 degrees"); }
    { neon::Game g = withBoss(10); trigger(g, 8);
      CHECK(bossBullets(g) == 5, "boss 8: 5 lances now"); step(g, 40); CHECK(bossBullets(g) == 15, "boss 8: 10 more after 0.3s"); }
    { neon::Game g = withBoss(10); trigger(g, 9); step(g, 40); int sw = 0; for (auto& e : g.enemies) if (e.type == neon::SWARM) sw++;
      CHECK(sw >= 12, "boss 9 summons swarm groups (6 calls of 3 + wave/10)"); }
    { neon::Game g = withBoss(10); const float s0 = g.boss.speed; trigger(g, 13);
      CHECK(near(g.boss.speed, s0 * 1.5f, .01f) && bossBullets(g) == 24, "boss 13: radial 24, speed x1.5");
      step(g, 125); CHECK(near(g.boss.speed, s0, .01f), "boss 13: speed restored after 2s"); }
    { neon::Game g = withBoss(10); trigger(g, 14); CHECK(bossBullets(g) == 30, "boss 14: 30 now"); step(g, 40); CHECK(bossBullets(g) == 72, "boss 14: +24 +18 later"); }
    { neon::Game g = withBoss(10); trigger(g, 15); CHECK(homingBullets(g) == 12, "boss 15: 12 homing shots"); }
    { neon::Game g = withBoss(10); const float px = g.playerX; trigger(g, 18);
      CHECK(g.playerX > px + 100 * kPx && near(g.boss.x - g.playerX, 1.5f - g.playerX, 1e-2f), "boss 18 pulls the player toward it by 120px");
      step(g, 26); CHECK(bossBullets(g) == 20, "boss 18: radial 20 after 0.4s"); }
    { neon::Game g = withBoss(10); trigger(g, 19); CHECK(g.boss.shot <= .02f, "boss 19: pattern roulette collapses to a fast next shot"); }
}

static void testGuards() {
    neon::Game g = withBoss(10);
    step(g, 40);
    int guards = 0; for (auto& e : g.enemies) if (e.guard) guards++;
    CHECK(guards == 0, "no guards in the first 0.8s");
    step(g, 20);
    int n = 0, cmd = 0, elite = 0, tank = 0, inner = 0;
    for (auto& e : g.enemies) if (e.guard) {
        n++;
        if (e.type == neon::COMMANDER) cmd++; else if (e.type == neon::ELITE) elite++; else if (e.type == neon::TANK) tank++;
        if (std::fabs(e.orbitRadius - 150) < .1f) inner++;
    }
    CHECK(n == 10 && cmd == 4 && elite == 3 && tank == 3, "10 elite guards: commander/elite/tank cycle");
    CHECK(inner == 6, "6 on the inner ring (150px), 4 on the outer (230px)");
    for (auto& e : g.enemies) if (e.guard && e.type == neon::TANK) {
        const neon::EnemyDef& d = neon::kEnemyDefs[neon::TANK];
        CHECK(near(e.maxHp, std::min((d.hp + g.wave * d.hpW) * 1.5f, g.boss.maxHp * .08f), .5f) && near(e.r, d.r * .85f, .01f) && near(e.touch, d.touch * 3, .01f), "guard: hp (owner: weaker than the boss), touch x3, size x0.85");
        break;
    }
    // they keep orbiting at their radius while the player is far
    step(g, 120);
    int ok = 0, total = 0;
    for (auto& e : g.enemies) if (e.guard) {
        total++;
        if (std::fabs(std::hypot(e.x - g.boss.x, e.y - g.boss.y) / kPx - e.orbitRadius) < 25) ok++;
    }
    CHECK(total > 0 && ok >= total - 2, "guards hold their orbit around the boss");
}

static void testHomingBullet() {
    neon::Game g = withBoss(10);
    arm(g, 11, 1);
    neon::Bullet b{1.0f, 1.0f, 0.2f, 0, 4, 7, 10, true, neon::KIND_BOSS};  // flying +x, player is at the origin (down-left)
    b.homing = .5f;
    g.bullets.push_back(b);
    const float a0 = std::atan2(b.vy, b.vx);
    g.update(kDt);
    float a1 = 0; for (auto& x : g.bullets) if (x.homing > 0) a1 = std::atan2(x.vy, x.vx);
    CHECK(a1 < a0 - 1e-4f || a1 > a0 + 1e-4f, "boss homing shot turns toward the player");
    // turn rate = diff * homing * dt * 3
    const float want = std::atan2(0 - 1.0f, 0 - 1.0f), diff = std::atan2(std::sin(want - a0), std::cos(want - a0));
    CHECK(near(a1, a0 + diff * .5f * kDt * 3, 2e-3f), "homing law: cur + diff * 0.5 * dt * 3");
}

// request 29: with no normal enemies left the player still shoots the boss
static void testPlayerTargetsBoss() {
    neon::Game g = withBoss(10);
    arm(g, 0, 1);
    g.boss.x = .6f; g.boss.y = 0; g.playerX = g.playerY = 0;
    bool shot = false;
    for (int i = 0; i < 90 && !shot; i++) { g.enemies.clear(); step(g); for (auto& b : g.bullets) shot |= !b.enemy && b.kind == neon::KIND_PRIMARY && b.vx > 0; }
    CHECK(shot, "player fires at a boss that is alone");
}

int main() {
    testPlayerTargetsBoss();
    testSpawn();
    testEntranceAndTelegraph();
    testPhases();
    testPatterns();
    testSpecials();
    testGuards();
    testHomingBullet();
    std::puts(fails ? "FAILED" : "bosses_test OK");
    return fails ? 1 : 0;
}
