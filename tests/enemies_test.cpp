// Host tests for part C enemy behaviour (minelayer, lancer, vortex, hive, bomber, contact/freeze rules).
// Expected numbers come from js/entities/enemyExtra.js and enemy.js (see comments). Build/run: bash tests/run.sh
#include <cmath>
#include <cstdio>

#define private public
#include "Game.h"
#undef private

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)

static bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }
static constexpr float kPx = 2.0f / 1080;  // px -> world at 1920x1080 (density 1)
static constexpr float kDt = 1.0f / 60;

// Enemy that does not move by itself (speed 0) and is placed `distPx` to the right of the player.
static neon::Enemy make(int type, float distPx, float shot = 1e9f, int uid = 7000) {
    const neon::EnemyDef& d = neon::kEnemyDefs[type];
    neon::Enemy e{type, distPx * kPx, 0, 1e9f, d.r, 0, 3.0f, 18.0f, shot, 0, 0};
    e.maxHp = 1e9f;
    e.uid = uid;
    return e;
}

// No spawns, passive companion, a far inert enemy that keeps the wave alive. The tested enemies are added by the caller.
static neon::Game quiet() {
    neon::Game g(11);
    g.resize(1920, 1080, 1);
    g.start();
    g.spawnLeft = 0;
    g.companionIndex = 0;
    neon::Enemy far = make(neon::CHASER, 1e6f, 1e9f, 4999);
    g.enemies.push_back(far);
    g.events.clear();
    return g;
}

static void run(neon::Game& g, int frames) {
    for (int i = 0; i < frames; i++) { g.events.clear(); g.update(kDt); g.playerHp = g.playerMaxHp; }
}
static int countMines(const neon::Game& g) { int n = 0; for (auto& b : g.bullets) if (b.mine && b.enemy) n++; return n; }
static int countKind(const neon::Game& g, int kind) { int n = 0; for (auto& b : g.bullets) if (b.enemy && b.kind == kind) n++; return n; }
static const neon::Enemy* find(const neon::Game& g, int uid) { for (auto& e : g.enemies) if (e.uid == uid) return &e; return nullptr; }

static void testMinelayer() {
    neon::Game g = quiet();
    g.enemies.push_back(make(neon::MINELAYER, 320, 0.05f));  // 260..390 px: holds position
    run(g, 6);
    CHECK(countMines(g) == 1, "minelayer drops a mine when its timer runs out");
    const neon::Bullet* m = nullptr;
    for (auto& b : g.bullets) if (b.mine) m = &b;
    CHECK(m && m->kind == neon::KIND_MINE && near(m->life, 9.0f - 1.0f / 60 * 0, 0.2f) && m->arm > 0.5f && m->arm <= 0.9f, "mine: life 9s, arming 0.9s");
    CHECK(near(m->damage, 18.0f), "mine damage = enemy bullet damage");
    run(g, 215);  // 3.4s period: second mine after ~3.4s
    CHECK(countMines(g) == 2, "second mine after 3.4s");
    // cap: with 14 mines already on the field no new one is laid
    neon::Game g2 = quiet();
    for (int i = 0; i < 14; i++) { neon::Bullet b{0.6f, 0.0f, 0, 0, 9, 12, 18, true, neon::KIND_MINE}; b.mine = true; b.arm = 0.9f; g2.bullets.push_back(b); }
    g2.enemies.push_back(make(neon::MINELAYER, 320, 0.05f));
    run(g2, 30);
    CHECK(countMines(g2) == 14, "mine cap is 14");
}

static void testMine() {
    neon::Game g = quiet();
    neon::Bullet b{0.0f, 0.0f, 0, 0, 9, 12, 18, true, neon::KIND_MINE};  // right on the player
    b.mine = true; b.arm = 0.9f;
    g.bullets.push_back(b);
    for (int i = 0; i < 40; i++) { g.events.clear(); g.update(kDt); }  // 0.67s < arm
    CHECK(countMines(g) == 1 && g.playerHp >= g.playerMaxHp - 1e-3f, "armed mine does nothing for 0.9s");
    float hp = g.playerHp;
    for (int i = 0; i < 40; i++) { g.events.clear(); g.update(kDt); }
    CHECK(countMines(g) == 0 && g.playerHp < hp - 10.0f, "mine explodes on the player after arming and deals its damage");
}

static void testLancer() {
    neon::Game g = quiet();
    g.enemies.push_back(make(neon::LANCER, 450, 0.05f));  // 380..520 px: holds, < 660 can aim
    run(g, 10);
    const neon::Enemy* e = find(g, 7000);
    CHECK(e && e->state == 1, "lancer starts aiming when its timer ends and the player is within 660px");
    run(g, 40);  // 0.83s into the 1.0s aim
    CHECK(find(g, 7000)->state == 1 && countKind(g, neon::KIND_LANCER) == 0, "no shot while aiming");
    run(g, 15);  // aim over -> burst of 3, 0.09s apart
    CHECK(find(g, 7000)->state == 2 || find(g, 7000)->state == 0, "aim ends");
    run(g, 20);
    CHECK(countKind(g, neon::KIND_LANCER) + 0 >= 1, "burst bullets fly");
    run(g, 30);
    const neon::Enemy* l = find(g, 7000);
    CHECK(l && l->state == 0 && near(l->shot, 2.4f, 0.8f), "after the burst the lancer returns to moving with a 2.4s cooldown");
}

static void testLancerBurstCount() {
    // count the bullets of one burst exactly: stop the clock right after the third one
    neon::Game g = quiet();
    neon::Enemy e = make(neon::LANCER, 450);
    e.state = 2; e.burst = 3; e.timer = 0; e.phase = 3.14159265f;  // firing away from the player
    g.enemies.push_back(e);
    int fired = 0;
    for (int i = 0; i < 30; i++) {
        const int before = countKind(g, neon::KIND_LANCER);
        g.events.clear(); g.update(kDt); g.playerHp = g.playerMaxHp;
        if (countKind(g, neon::KIND_LANCER) > before) fired++;
    }
    CHECK(fired == 3, "a lancer burst is exactly 3 bullets");
    const neon::Bullet* b = nullptr;
    for (auto& x : g.bullets) if (x.kind == neon::KIND_LANCER) b = &x;
    CHECK(b && near(std::hypot(b->vx, b->vy), 760.0f * kPx, 1e-4f) && near(b->life, 1.4f, 0.6f) && b->damage > 17.9f, "lancer bullet: 760px/s, 1.4s life, enemy bullet damage");
}

static void testVortex() {
    neon::Game g = quiet();
    g.enemies.push_back(make(neon::VORTEX, 200));  // 175..250 px: holds
    const float x0 = g.playerX;
    run(g, 60);
    const float pullPx = (26.0f + 80.0f * (1.0f - 200.0f / 330.0f));  // px/s at 200px (R=330)
    CHECK(g.playerX > x0 && near(g.playerX - x0, pullPx * kPx, 0.25f * pullPx * kPx), "vortex drags the player toward itself (26+80*(1-d/330) px/s)");
    neon::Game g2 = quiet();
    g2.enemies.push_back(make(neon::VORTEX, 400));  // outside the field
    run(g2, 60);
    CHECK(near(g2.playerX, 0.0f, 1e-4f), "no pull outside 330px");
}

static void testHive() {
    neon::Game g = quiet();
    g.enemies.push_back(make(neon::HIVE, 300, 0.05f));  // 240..340 px: holds
    run(g, 6);
    int drones = 0;
    for (auto& e : g.enemies) if (e.owner == 7000) drones++;
    CHECK(drones == 2, "hive spawns 2 drones per cycle");
    for (auto& e : g.enemies) if (e.owner == 7000) CHECK(e.type == neon::SWARM, "drones are swarm enemies");
    // already 6 drones alive -> no more (inert, far away so the player's gun and the drones' own AI don't interfere)
    neon::Game g2 = quiet();
    g2.enemies.push_back(make(neon::HIVE, 300, 0.05f));
    for (int i = 0; i < 6; i++) { neon::Enemy d = make(neon::SWARM, 5000, 1e9f, 8000 + i); d.owner = 7000; g2.enemies.push_back(d); }
    run(g2, 30);
    int n2 = 0;
    for (auto& e : g2.enemies) if (e.owner == 7000) n2++;
    CHECK(n2 == 6, "hive does not exceed 6 drones");
}

static void testContact() {
    // touching enemies hurt, shove and skip their AI; frozen ones do nothing
    neon::Game g = quiet();
    neon::Enemy e = make(neon::CHASER, 10);  // inside r+16
    e.touch = 7.0f;
    g.enemies.push_back(e);
    g.events.clear(); g.update(kDt);
    CHECK(near(g.playerHp, g.playerMaxHp - 7.0f, 0.01f), "contact damage = enemy touch damage");
    const neon::Enemy* c = find(g, 7000);
    CHECK(c && c->x > 10 * kPx, "touching enemy is shoved away from the player (180px/s)");
    CHECK(c && near(c->touchCd, 0.5f - kDt, 0.02f), "touch cooldown 0.5s");

    neon::Game g2 = quiet();
    neon::Enemy f = make(neon::CHASER, 10);
    f.touch = 7.0f; f.frozen = 2.0f;
    g2.enemies.push_back(f);
    g2.events.clear(); g2.update(kDt);
    CHECK(near(g2.playerHp, g2.playerMaxHp, 1e-3f), "frozen enemy deals no touch damage");
}

static void testBomber() {
    // contact detonation hurts neighbours (not the player) and kills the bomber; a shot-down bomber also explodes
    neon::Game g = quiet();
    g.wave = 5;
    neon::Enemy b = make(neon::BOMBER, 10);
    b.touch = 4.0f;
    g.enemies.push_back(b);
    neon::Enemy n = make(neon::CHASER, 60, 1e9f, 7001);  // 50px from the bomber -> inside the 90px radius
    n.hp = n.maxHp = 1000;
    g.enemies.push_back(n);
    g.events.clear(); g.update(kDt);
    CHECK(find(g, 7000) == nullptr, "bomber is removed after detonating on contact");
    const neon::Enemy* nb = find(g, 7001);
    const float dmg = 25.0f + 5 * 2.0f;  // enemy.js: bulletExplode(.., 90, 25 + wave*2); contact + death = two blasts
    CHECK(nb && nb->hp < 1000 - dmg + 1 && nb->hp > 1000 - 2 * dmg - 1, "neighbour takes the blast(s)");

    neon::Game g2 = quiet();
    g2.wave = 5;
    neon::Enemy b2 = make(neon::BOMBER, 300);
    b2.hp = 0;  // shot down this frame
    g2.enemies.push_back(b2);
    neon::Enemy n2 = make(neon::CHASER, 330, 1e9f, 7001);
    n2.hp = n2.maxHp = 1000;
    g2.enemies.push_back(n2);
    g2.events.clear(); g2.update(kDt);
    const neon::Enemy* nb2 = find(g2, 7001);
    // neighbour 30 px away in a 90 px blast: bulletExplode falloff 1 - 30/90 * 0.4
    CHECK(nb2 && near(nb2->hp, 1000 - (25.0f + 5 * 2.0f) * (1 - 30.0f / 90 * .4f), 0.5f), "a bomber that dies still explodes (25 + wave*2)");
    CHECK(near(g2.playerHp, g2.playerMaxHp, 1e-3f), "explosion does not hurt the player");
}


static int countShells(const neon::Game& g) { int n = 0; for (auto& b : g.bullets) if (b.enemy && b.shell && b.life > 0) n++; return n; }

static void testTankCannon() {
    neon::Game g = quiet();
    neon::Enemy t = make(neon::TANK, 400, 0, 7000);
    t.tkCd = 0.02f;  // about to start aiming
    g.enemies.push_back(t);
    run(g, 3);
    const neon::Enemy* e = find(g, 7000);
    CHECK(e && e->tk == 1, "tank stops and aims once its timer ends and the player is 140..620px away");
    const float x0 = e->x;
    run(g, 40);
    e = find(g, 7000);
    CHECK(near(e->x, x0, 1e-5f) && e->tk == 1 && e->tkAim > .4f && e->tkAim < .7f && countShells(g) == 0, "stands still while aiming (1.25s), warning grows");
    run(g, 40);  // aim time over
    e = find(g, 7000);
    CHECK(countShells(g) == 1 && e->tk == 2, "fires one shell and recovers");
    const neon::Bullet* sh = nullptr;
    for (auto& b : g.bullets) if (b.shell) sh = &b;
    CHECK(sh && sh->kind == neon::KIND_SHELL && near(std::hypot(sh->vx, sh->vy), 340 * kPx, 1e-4f) && sh->r == 12 && near(sh->damage, 10) && near(sh->blast, 82) && sh->life > 3.0f,
          "shell: 340px/s, r 12, damage 10, blast 82, 3.2s life");
    CHECK(e->x > x0 + 6 * kPx, "barrel recoil pushes the tank away from the player");
    run(g, 45);  // 0.7s recovery
    e = find(g, 7000);
    CHECK(e->tk == 0 && e->tkCd >= 4.9f && e->tkCd <= 7.0f, "after recovering: creep again with a 5-7s cooldown");
}

static void testTankCannonRules() {
    // player walks up close while the tank aims: abort and chase again
    neon::Game g = quiet();
    neon::Enemy t = make(neon::TANK, 400, 0, 7000);
    t.tkCd = 0.02f;
    g.enemies.push_back(t);
    run(g, 5);
    find(g, 7000);
    g.enemies[g.enemies.size() - 1].x = 90 * kPx;  // now 90px away (< 0.7 * 140)
    for (auto& e : g.enemies) if (e.uid == 7000) e.x = 90 * kPx;
    run(g, 2);
    CHECK(find(g, 7000)->tk == 0 && near(find(g, 7000)->tkCd, 1.2f, .1f), "aim cancelled when the player gets within 98px");
    // out of range: retry after 0.8s
    neon::Game g2 = quiet();
    neon::Enemy far = make(neon::TANK, 900, 0, 7000);
    far.tkCd = 0.02f;
    g2.enemies.push_back(far);
    run(g2, 3);
    CHECK(find(g2, 7000)->tk == 0 && near(find(g2, 7000)->tkCd, .8f, .1f), "out of range (>620px): wait 0.8s and retry");
    // frozen tanks reset
    neon::Game g3 = quiet();
    neon::Enemy fr = make(neon::TANK, 400, 0, 7000);
    fr.tkCd = 0.02f;
    g3.enemies.push_back(fr);
    run(g3, 3);
    for (auto& e : g3.enemies) if (e.uid == 7000) e.frozen = 1.0f;
    run(g3, 2);
    CHECK(find(g3, 7000)->tk == 0 && near(find(g3, 7000)->tkCd, 1.5f, .1f), "a frozen tank drops its aim and waits 1.5s");
    // story tanks have no cannon
    neon::Game g4 = quiet();
    g4.storyLevel = 5;
    neon::Enemy st = make(neon::TANK, 400, 0, 7000);
    st.tkCd = 0.02f;
    g4.enemies.push_back(st);
    run(g4, 5);
    CHECK(find(g4, 7000)->tk == 0, "story tanks do not aim");
}

static void testShellImpact() {
    // direct hit: the shell's 10 damage, no extra splash
    neon::Game g = quiet();
    neon::Bullet b{0.0f, 0.0f, 0, 0, 3.0f, 12, 10, true, neon::KIND_SHELL};
    b.shell = true; b.blast = 82;
    g.bullets.push_back(b);
    g.events.clear(); g.update(kDt);
    CHECK(near(g.playerHp, g.playerMaxHp - 10.0f, .01f), "direct hit deals the shell damage");
    bool boom = false; for (auto& ev : g.events) if (ev.type == neon::EvType::Explosion) boom = true;
    CHECK(boom && countShells(g) == 0, "and the shell explodes");
    // expiry next to the player: 60% splash
    neon::Game g2 = quiet();
    neon::Bullet e2{60 * kPx, 0, 0, 0, 0.01f, 12, 10, true, neon::KIND_SHELL};  // 60px away, about to expire
    e2.shell = true; e2.blast = 82;
    g2.bullets.push_back(e2);
    g2.events.clear(); g2.update(kDt);
    CHECK(near(g2.playerHp, g2.playerMaxHp - 6.0f, .01f), "expired shell inside the blast radius hurts for round(10*0.6)");
    neon::Game g3 = quiet();
    neon::Bullet e3{200 * kPx, 0, 0, 0, 0.01f, 12, 10, true, neon::KIND_SHELL};
    e3.shell = true; e3.blast = 82;
    g3.bullets.push_back(e3);
    g3.update(kDt);
    CHECK(near(g3.playerHp, g3.playerMaxHp, .01f), "expired shell far away hurts nobody");
}

static void testTankLimits() {
    neon::Game g = quiet();
    g.wave = 30;  // tanks are unlocked
    int tanks = 0;
    for (int i = 0; i < 400 && (int)g.enemies.size() < 300; i++) {
        g.spawnEnemy();
        tanks = 0;
        for (auto& e : g.enemies) if (e.type == neon::TANK) tanks++;
    }
    CHECK(tanks <= 2, "never more than 2 cannon tanks alive at once");
}

static void testGuardTank() {
    neon::Game g = quiet();
    neon::Enemy t = make(neon::TANK, 300, 0, 7000);
    t.guard = true; t.tkCd = 0.02f;
    g.enemies.push_back(t);
    run(g, 3);
    CHECK(find(g, 7000)->tk == 1, "guard tank aims in range 120..640px");
    run(g, 70);  // 1.1s aim
    CHECK(countShells(g) == 1 && find(g, 7000)->tk == 0 && find(g, 7000)->tkCd >= 5.4f, "guard tank fires and waits 5.5-8s");
}

int main() {
    testMinelayer();
    testMine();
    testLancer();
    testLancerBurstCount();
    testVortex();
    testHive();
    testContact();
    testBomber();
    testTankCannon();
    testTankCannonRules();
    testShellImpact();
    testTankLimits();
    testGuardTank();
    std::puts(fails ? "FAILED" : "enemies_test OK");
    return fails ? 1 : 0;
}
