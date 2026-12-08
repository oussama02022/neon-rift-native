// Headless simulation test: runs the game core on the host (no GL, no Android).
// Build and run: bash tests/run.sh
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cstdlib>

#include "FixedStep.h"
#include "Fx.h"
#include "Game.h"
#include "GameState.h"
#include "Quality.h"
#include "BulletGrid.h"

#include <random>

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)

static bool finite(const neon::Game& g) {
    if (!std::isfinite(g.playerX) || !std::isfinite(g.playerY) || !std::isfinite(g.playerHp)) return false;
    for (auto& e : g.enemies) if (!std::isfinite(e.x) || !std::isfinite(e.y) || !std::isfinite(e.hp)) return false;
    for (auto& b : g.bullets) if (!std::isfinite(b.x) || !std::isfinite(b.y)) return false;
    return !g.boss.active || (std::isfinite(g.boss.x) && std::isfinite(g.boss.y));
}

// ------------------------------------------------------------------ per-system tests
static bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }
static constexpr float kPx = 2.0f / 1080;  // px -> world at the 1920x1080 test size (density 1)
static constexpr float kDt = 1.0f / 60;

static neon::Enemy dummy(int type, float x, float y, float hp = 1e9f) {
    const neon::EnemyDef& d = neon::kEnemyDefs[type];
    neon::Enemy e{type, x, y, hp, d.r, 0, 0, 0, 1e9f, 0, 0};  // speed/touch 0, never shoots
    e.maxHp = hp;
    e.uid = 5000;
    return e;
}

// A run with nothing happening: no spawns, passive companion, one far enemy that keeps the wave alive.
static neon::Game quiet(unsigned seed = 11) {
    neon::Game g(seed);
    g.resize(1920, 1080, 1);
    g.start();
    g.spawnLeft = 0;
    g.companionIndex = 0;  // pixie: no damage, no healing
    g.enemies.push_back(dummy(neon::CHASER, 5.0f, 0.0f));
    g.enemies.back().uid = 4999;
    g.events.clear();
    return g;
}

static void run(neon::Game& g, int frames) {
    for (int i = 0; i < frames; i++) { g.events.clear(); g.update(kDt); }
}

static void testPlayer() {
    neon::Game g = quiet();
    const auto j = g.joystick();
    g.touch(j.cx + j.maxTravel * 3, j.cy, 0);  // beyond full travel is normalised
    run(g, 60);
    CHECK(near(g.playerX, neon::base::SPEED * kPx) && near(g.playerY, 0), "player moves at base speed");
    g.touch(j.cx, j.cy, 2);
    const float x = g.playerX;
    run(g, 30);
    CHECK(g.playerX == x, "releasing the joystick stops the player");
    g.upLevel[neon::UP_REACTOR] = 2; g.playerX = 0;
    g.touch(j.cx, j.cy - j.maxTravel, 0);  // up
    run(g, 30);
    CHECK(near(g.playerY, neon::base::SPEED * 1.2f * .5f * kPx), "reactor adds 10% speed per level");
    run(g, 600);
    CHECK(g.playerY > 3.0f, "the world is unbounded");
    const float y = g.playerY;
    g.update(10.0f);
    CHECK(near(g.playerY - y, .05f * neon::base::SPEED * 1.2f * kPx), "huge dt is clamped to 50ms");
}

static void testWaves() {
    neon::Game g(21); g.resize(1920, 1080, 1); g.start();
    CHECK(g.spawnLeft == 10, "wave 1 spawns 8 + 2*wave");
    bool onlyUnlocked = true;
    for (int i = 0; i < 600; i++) {
        g.playerHp = g.playerMaxHp; if (g.relicPending) g.pickRelic(0); if (g.levelUpPending) g.pickUpgrade(0);
        g.update(kDt);
        for (auto& e : g.enemies) if (g.wave == 1 && neon::kEnemyDefs[e.type].unlock > 1) onlyUnlocked = false;
    }
    CHECK(onlyUnlocked, "wave 1 only spawns unlocked enemy types");
    g = quiet(); g.wave = 4; g.lastEventWave = 4; g.extraLastWave = 4; g.playerHp = 20; g.enemies.clear();  // no random event
    g.update(kDt);
    CHECK(g.wave == 5 && g.spawnLeft == 18 && g.playerHp == g.playerMaxHp, "cleared wave advances; wave 5 refills HP");
    g = quiet(); g.wave = 60; g.lastEventWave = 60; g.extraLastWave = 60; g.enemies.clear();
    g.update(kDt);
    CHECK(g.wave == 61 && g.spawnLeft == 80, "spawn count capped at 80");
}

static void testEnemies() {
    {   // splitter -> 3 swarm children
        neon::Game g = quiet(); g.wave = 12;
        g.enemies.push_back(dummy(neon::SPLITTER, 3.0f, 0, 0));
        run(g, 1);
        int kids = 0; bool hpOk = true;
        for (auto& e : g.enemies) if (e.type == neon::SWARM) { kids++; hpOk = hpOk && e.hp == 18 + 12 * 3 && e.r == 7; }
        CHECK(kids == 3 && hpOk && g.kills == 1, "splitter splits into 3 swarm units");
    }
    {   // healer restores nearby damaged allies
        neon::Game g = quiet(); g.wave = 25;
        neon::Enemy h = dummy(neon::HEALER, 1.0f, 0); h.timer = 0; h.uid = 1;
        neon::Enemy ally = dummy(neon::TANK, 1.1f, 0, 500); ally.hp = 100; ally.uid = 2;
        g.enemies.push_back(h); g.enemies.push_back(ally);
        run(g, 1);
        CHECK(near(g.enemies[2].hp, 100 + 25 + 25 * 2), "healer heals 25 + 2*wave");
    }
    {   // ghost blinks next to the player
        neon::Game g = quiet();
        neon::Enemy e = dummy(neon::GHOST, 1.5f, 0); e.timer = 0;
        g.enemies.push_back(e);
        run(g, 1);
        const float d = std::hypot(g.enemies[1].x - g.playerX, g.enemies[1].y - g.playerY) / kPx;
        CHECK(d >= 149 && d <= 241, "ghost teleports 150-240px from the player");
    }
    {   // dasher: chase -> wind-up -> dash -> chase
        neon::Game g = quiet(); g.playerHp = g.playerMaxHp = 1e6f;
        neon::Enemy e = dummy(neon::DASHER, 200 * kPx, 0); e.speed = 70; e.timer = 0;
        g.enemies.push_back(e);
        bool seen[3] = {}; bool back = false;
        for (int i = 0; i < 120; i++) { run(g, 1); const int st = g.enemies[1].state; if (st == 0 && seen[2]) back = true; seen[st] = true; }
        CHECK(seen[1] && seen[2] && back, "dasher cycles through its three states");
    }
    {   // berserker speeds up as it loses health
        neon::Game g = quiet();
        neon::Enemy a = dummy(neon::BERSERKER, 1.5f, .5f, 100); a.speed = 70; a.uid = 1;
        neon::Enemy b = dummy(neon::BERSERKER, 1.5f, -.5f, 100); b.speed = 70; b.hp = 10; b.uid = 2;
        g.enemies.push_back(a); g.enemies.push_back(b);
        run(g, 30);
        CHECK(std::hypot(g.enemies[2].x, g.enemies[2].y) < std::hypot(g.enemies[1].x, g.enemies[1].y), "wounded berserker is faster");
    }
    {   // shooter keeps its distance and fires
        neon::Game g = quiet();
        neon::Enemy e = dummy(neon::SHOOTER, 100 * kPx, 0); e.speed = 62; e.bullet = 8; e.shot = .01f;
        g.enemies.push_back(e);
        run(g, 1);
        bool fired = false; for (auto& b : g.bullets) fired = fired || (b.enemy && b.kind == neon::KIND_ENEMY && b.damage == 8);
        CHECK(g.enemies[1].x > 100 * kPx && fired, "shooter backs off when close and fires");
    }
}

static void testBullets() {
    auto shot = [](float x, float damage, bool enemy) { return neon::Bullet{x, 0, 0, 0, 1.0f, 6, damage, enemy}; };
    {
        neon::Game g = quiet();
        neon::Enemy a = dummy(neon::TANK, 2.3f, 0, 100); a.uid = 1; g.enemies.push_back(a);  // beyond auto-fire range
        g.bullets.push_back(shot(2.0f, 30, false));
        g.bullets.back().vx = 1.0f;
        run(g, 40);
        CHECK(near(g.enemies[1].hp, 70) && g.bullets.empty(), "player bullet damages once and is consumed");
    }
    {
        neon::Game g = quiet();
        neon::Enemy a = dummy(neon::TANK, 2.1f, 0, 100); a.uid = 1;
        neon::Enemy b = dummy(neon::TANK, 2.35f, 0, 100); b.uid = 2;
        g.enemies.push_back(a); g.enemies.push_back(b);
        g.bullets.push_back(shot(1.95f, 30, false));
        g.bullets.back().vx = 1.0f; g.bullets.back().pierce = 1;
        run(g, 40);
        CHECK(near(g.enemies[1].hp, 70) && near(g.enemies[2].hp, 70) && g.bullets.empty(), "piercing bullet hits two enemies once each");
    }
    {
        neon::Game g = quiet(); g.companionIndex = 1;
        g.bullets.push_back(shot(g.playerX, 12, true));
        run(g, 1);
        CHECK(near(g.playerHp, 88) && g.hitTimer > 0, "enemy bullet damages the player");
        neon::Bullet m = shot(g.playerX, 20, true); m.mine = true; m.arm = .5f; m.life = 9;
        g.bullets = {m};
        run(g, 20);
        CHECK(near(g.playerHp, 88), "mine is harmless while arming");
        run(g, 30);
        CHECK(near(g.playerHp, 68) && g.bullets.empty(), "armed mine detonates");
        g.bullets = {shot(1.5f, 5, true)}; g.bullets[0].life = .1f;
        run(g, 10);
        CHECK(g.bullets.empty(), "expired bullets are removed");
    }
    {
        neon::Game g = quiet(); g.upLevel[neon::UP_EXPLOSIVE] = 1; g.tempTimer[neon::UP_EXPLOSIVE] = 100;
        neon::Enemy a = dummy(neon::TANK, 1.5f, 0, 1000); a.uid = 1;
        neon::Enemy b = dummy(neon::TANK, 1.5f, 60 * kPx, 1000); b.uid = 2;
        g.enemies.push_back(a); g.enemies.push_back(b);
        g.bullets.push_back(shot(1.5f, 100, false));
        run(g, 1);
        // bulletExplode falloff: full 40 near the centre, 40 * (1 - 60/63 * 0.4) at 60 px of a 63 px blast
        CHECK(near(g.enemies[1].hp, 1000 - 100 - 40, 1.0f) && near(g.enemies[2].hp, 1000 - 40 * (1 - 60.0f / 63 * .4f), 1.0f), "explosive rounds splash 40% at level 1");
        bool crit = false;
        for (auto& ev : g.events) crit |= ev.type == neon::EvType::EnemyHit && (ev.flags & neon::EV_CRIT);
        CHECK(!crit, "ordinary hit is not flagged critical");
    }
}

static void testWeapons() {
    neon::Game g = quiet(); g.upLevel[neon::UP_MULTISHOT] = 2;
    g.enemies.push_back(dummy(neon::TANK, 1.0f, 0));
    run(g, 1);
    int primary = 0; for (auto& b : g.bullets) if (b.kind == neon::KIND_PRIMARY) primary++;
    CHECK(primary == 3, "multishot level 2 fires 3 primary bullets");
    {  // original weapon model: pistol only at the start, one weapon at a time, charges refill, empty secondary falls back to the pistol
        neon::Game w = quiet(); w.enemies.push_back(dummy(neon::TANK, 1.0f, 0));
        CHECK(!w.hasSecondary() && !w.secondaryActive(), "run starts with the pistol only");
        int sec = 0; for (int i = 0; i < 120; i++) { run(w, 1); for (auto& e : w.events) if (e.type == neon::EvType::Shot && e.a >= neon::KIND_WEAPON) sec++; }
        CHECK(sec == 0, "no secondary weapon shots without an equipped weapon");
        w.equipWeapon(0);
        CHECK(w.secondaryWeapon() == 0 && w.secondaryActive() && w.secondaryChargeCount() == (neon::kWeapons[0].charges + 1) / 2, "equip: current weapon, half the charges");
        int shots = 0, primary = 0;
        for (int i = 0; i < 400 && w.secondaryActive(); i++) { run(w, 1); for (auto& e : w.events) if (e.type == neon::EvType::Shot) { if (e.a == neon::KIND_WEAPON) shots++; else if (e.a == neon::KIND_PRIMARY) primary++; } }
        CHECK(shots >= (neon::kWeapons[0].charges + 1) / 2 && shots <= (neon::kWeapons[0].charges + 1) / 2 + 2 && primary == 0, "only the secondary fires while it has charges (charges also refill while firing)");
        CHECK(!w.secondaryActive() && w.secondaryExhausted() && w.secondaryChargeCount() == 0, "empty secondary falls back to the pistol");
        CHECK(!w.switchWeapon(), "cannot switch to an empty secondary");
        for (int i = 0; i < 400 && w.secondaryChargeCount() == 0; i++) run(w, 1);
        CHECK(w.secondaryChargeCount() > 0 && w.switchWeapon() && w.secondaryActive() && w.switchWeapon() && !w.secondaryActive(), "charges refill over time; switch toggles pistol/secondary");
    }
    {
        neon::Game w = quiet(); w.level = 5;  // endless level 5: the weapon choice replaces the cards (a double pick opens the next screen)
        w.levelUpPending = true; w.choiceCount = 1; w.choices[0] = neon::UP_DOUBLEPICK; w.choiceRarity[0] = 0;
        w.pickUpgrade(0);
        CHECK(w.weaponPending && w.weaponChoiceCount == 3 && w.weaponChoices[0] != w.weaponChoices[1] && w.weaponChoices[1] != w.weaponChoices[2] && w.weaponChoices[0] != w.weaponChoices[2], "level 5: 3 distinct weapons instead of upgrade cards");
        const float px = w.playerX; w.enemies.push_back(dummy(neon::TANK, 1.0f, 0)); run(w, 30);
        CHECK(w.bullets.empty() && w.playerX == px, "the run is paused while the weapon choice is open");
        const int chosen = w.weaponChoices[1]; w.pickWeapon(1);
        CHECK(!w.levelUpPending && !w.weaponPending && w.secondaryWeapon() == chosen && w.secondaryActive(), "pickWeapon equips the chosen weapon");
        neon::Game k = quiet(); k.level = 5; k.levelUpPending = true; k.choiceCount = 1; k.choices[0] = neon::UP_DOUBLEPICK; k.choiceRarity[0] = 0; k.pickUpgrade(0); k.pickWeapon(-1);
        CHECK(!k.weaponPending && !k.hasSecondary(), "skip keeps the pistol");
    }
    {   // player.js nearestVisibleEnemy: half the screen + the enemy's own radius, no extra margin; the ship faces the target, else its heading
        neon::Game v = quiet();
        const float rw = neon::kEnemyDefs[neon::TANK].r * 2.0f / v.height;
        v.enemies.push_back(dummy(neon::TANK, (float)v.width / v.height + rw + .05f, 0)); run(v, 30);
        CHECK(v.bullets.empty(), "enemy just beyond the screen edge + radius is not targeted");
        neon::Game u = quiet();
        u.enemies.push_back(dummy(neon::TANK, 0, 1.0f)); run(u, 90);
        CHECK(std::abs(u.shipAngle() - 1.5707963f) < .05f, "ship turns smoothly to face the visible target");
    }
    g = quiet(); run(g, 120);
    CHECK(g.bullets.empty(), "no firing when every enemy is out of range");
}

static void testCompanions() {
    neon::Game g = quiet(); g.companionIndex = 3; g.playerHp = 50;  // medic
    run(g, 60);
    CHECK(near(g.playerHp, 54), "medic heals 4");
    g = quiet(); g.companionIndex = 1;  // drone
    g.enemies.push_back(dummy(neon::TANK, 150 * kPx, 0));
    bool fired = false;
    for (int i = 0; i < 60; i++) { run(g, 1); for (auto& b : g.bullets) fired = fired || (b.kind == neon::KIND_COMPANION && b.damage == 8); }
    CHECK(fired, "drone shoots enemies in range");
    g = quiet(); g.companionIndex = 4;  // aegis
    g.bullets.push_back({0, 0, 0, 0, 1.0f, 6, 20, true});
    run(g, 1);
    CHECK(near(g.playerHp, 80), "aegis companion has no damage reduction (original: it only deletes bullets)");
}

static void testBoss() {
    neon::Game g = quiet(); g.wave = 9; g.enemies.clear();
    g.update(kDt);
    CHECK(g.wave == 10 && g.boss.active && g.spawnLeft == 0, "wave 10 is a boss wave");
    CHECK(near(g.boss.maxHp, (600 + 10 * 90) * 1.25f) && g.boss.id == 0 && g.boss.r == 51, "first boss stats");  // boss.js bossSpawn: r = 50 + min(20, bossNum)
    const float hpAt[3] = {1.0f, .5f, .2f};
    const int bulletsAt[3] = {8, 12, 16};  // boss 0 fires pattern 0 (radial)
    for (int p = 0; p < 3; p++) {
        g.bullets.clear(); g.boss.x = 1.5f; g.boss.y = 0; g.boss.hp = g.boss.maxHp * hpAt[p]; g.boss.shot = 0;
        g.companionIndex = 0; g.boss.burstLeft = 0; g.boss.entrance = 0; g.boss.telegraph = 0; g.boss.specialT = 1e9f;
        int n = 0;
        for (int f = 0; f < 60 && n == 0; f++) {  // 0.35s wind-up (telegraph), then the attack
            run(g, 1);
            for (auto& b : g.bullets) if (b.kind == neon::KIND_BOSS) n++;
        }
        CHECK(g.boss.phase == p + 1 && n == bulletsAt[p], "boss phase and volley size");
    }
    g.enemies.push_back(dummy(neon::CHASER, 5.0f, 0));
    g.orbs.clear(); g.pickups.clear(); g.boss.x = 1.5f; g.boss.y = 0; g.boss.hp = 0;
    run(g, 1);
    bool enemyBullets = false; for (auto& b : g.bullets) enemyBullets = enemyBullets || b.enemy;
    float xp = 0; for (auto& o : g.orbs) xp += o.v;
    CHECK(!g.boss.active && !enemyBullets && near(xp, 15 * 50.0f) && g.pickups.size() == 2, "boss death drops orbs and pickups, clears bullets");
    g.enemies.clear(); g.lastEventWave = g.wave;
    run(g, 1);
    CHECK(g.wave == 11, "next wave after the boss");
}

static void testOrbs() {
    neon::Game g = quiet();
    g.orbs.push_back({60 * kPx, 0, 5, 0});
    g.orbs.push_back({600 * kPx, 0, 5, 0});
    run(g, 60);
    CHECK(g.orbs.size() == 1 && near(g.orbs[0].x, 600 * kPx) && near(g.xp, 5), "magnet collects only nearby orbs");
    g = quiet();
    for (int i = 0; i < 25; i++) g.orbs.push_back({800 * kPx, 0, 2, 0});
    run(g, 40);
    CHECK(g.orbs.size() == 1 && near(g.orbs[0].v, 50), "crowded orbs merge and keep their value");
    g = quiet();
    g.enemies.push_back(dummy(neon::TANK, 3.0f, 0, 0));
    run(g, 1);
    CHECK(g.orbs.size() == 1 && g.orbs[0].v == neon::kEnemyDefs[neon::TANK].val, "kill drops the enemy XP value");
}

static void testProgression() {
    neon::Game g = quiet();
    g.orbs.push_back({0, 0, 80, 0});
    run(g, 1);
    CHECK(g.level == 2 && g.xpNext == 90, "xp curve: 80 -> 90");
    g.pickUpgrade(99);
    CHECK(g.levelUpPending, "invalid slot is ignored");
    const float x = g.playerX;
    g.touch(0, 0, 0); run(g, 10);
    CHECK(g.playerX == x, "simulation pauses while picking");
    auto force = [&](int id) { g.levelUpPending = true; g.choiceCount = 1; g.choices[0] = id; g.choiceRarity[0] = 0; g.pickUpgrade(0); };
    g.playerHp = 50; force(neon::UP_ARMOR);
    CHECK(g.playerMaxHp == 115 && g.playerHp == 65, "armor raises max HP and heals the step");
    force(neon::UP_DURATION); force(neon::UP_PIERCE);
    CHECK(g.tempTimer[neon::UP_PIERCE] == neon::kTempBaseDuration + neon::kTempDurationStep, "duration extends temporary upgrades");
    g.upLevel[neon::UP_CRIT] = 99; g.upLevel[neon::UP_CRITDMG] = 99; g.upLevel[neon::UP_REACTOR] = 99;
    CHECK(g.critChance() == neon::base::CRIT_CAP && g.critMul() == neon::base::CRITDMG_CAP && g.speedMul() == neon::base::SPEED_MUL_CAP, "crit and speed caps");
    g = quiet(); g.upLevel[neon::UP_LIFESTEAL] = 2; g.tempTimer[neon::UP_LIFESTEAL] = 100; g.playerHp = 50;
    g.enemies.push_back(dummy(neon::CHASER, 3.0f, 0, 0));
    run(g, 1);
    CHECK(near(g.playerHp, 52), "lifesteal heals 1 per level per kill");
}

// ------------------------------------------------------------------ determinism with a fixed seed
template <class T> static void mix(std::uint64_t& h, const T& v) {
    unsigned char b[sizeof(T)];
    std::memcpy(b, &v, sizeof(T));
    for (unsigned char c : b) h = (h ^ c) * 1099511628211ull;
}

// Plays a scripted run and hashes the whole simulation state and event stream every frame.
static std::uint64_t traceRun(unsigned seed, int startWave) {
    neon::Game g(seed); g.resize(1920, 1080, 1);
    if (startWave < 0) g.startStory(-startWave); else { g.start(); g.wave = startWave; }
    std::uint64_t h = 1469598103934665603ull;
    for (int i = 0; i < 6000; i++) {
        const auto j = g.joystick();
        g.touch(j.cx + std::cos(i * .01f) * j.maxTravel, j.cy + std::sin(i * .013f) * j.maxTravel, i ? 1 : 0);
        if (g.relicPending) g.pickRelic(0); if (g.levelUpPending) g.pickUpgrade(i % g.choiceCount);
        if (g.storyWon) g.restart();
        if (i % 300 == 0) { g.dash(); g.nuke(); }
        g.playerHp = g.playerMaxHp;  // immortal, so the run reaches later waves
        g.events.clear();
        g.update(kDt);
        mix(h, g.playerX); mix(h, g.playerY); mix(h, g.wave); mix(h, g.kills); mix(h, g.level); mix(h, g.xp);
        mix(h, g.boss.active); mix(h, g.boss.x); mix(h, g.boss.y); mix(h, g.boss.hp);
        for (auto& e : g.enemies) { mix(h, e.type); mix(h, e.x); mix(h, e.y); mix(h, e.hp); mix(h, e.state); mix(h, e.uid); }
        for (auto& b : g.bullets) { mix(h, b.x); mix(h, b.y); mix(h, b.damage); mix(h, b.kind); }
        for (auto& o : g.orbs) { mix(h, o.x); mix(h, o.y); mix(h, o.v); }
        for (auto& p : g.pickups) { mix(h, p.kind); mix(h, p.x); mix(h, p.y); }
        for (auto& e : g.events) { mix(h, e.type); mix(h, e.x); mix(h, e.y); mix(h, e.a); }
    }
    return h;
}

static void testDeterminism() {
    for (int wave : {1, 9, 49, -5, -20}) {
        const std::uint64_t a = traceRun(1234, wave);
        CHECK(a == traceRun(1234, wave), "same seed reproduces the exact run");
        CHECK(a != traceRun(4321, wave), "a different seed gives a different run");
    }
}
static void testPerks() {
    neon::Game g = quiet(); g.upLevel[neon::UP_STREAK] = 2;
    for (int i = 0; i < 3; i++) g.enemies.push_back(dummy(neon::CHASER, 3.0f, 0, 0));
    run(g, 1);
    CHECK(g.streakN == 3 && near(g.damageMul(), 1.0f + 3 * .012f * 2), "kill streak raises damage");
    run(g, 200);
    CHECK(g.streakN == 0 && near(g.damageMul(), 1), "kill streak fades");
    g = quiet(); g.upLevel[neon::UP_PLATING] = 5;
    g.bullets.push_back({0, 0, 0, 0, 1.0f, 6, 20, true});
    run(g, 1);
    CHECK(near(g.playerHp, 100 - 20 * .8f), "plating reduces damage by 4% per level");
    g = quiet(); g.upLevel[neon::UP_ADRENALINE] = 5;
    CHECK(near(g.fireInterval(), .5f), "adrenaline idle at full health");
    g.playerHp = 30;
    CHECK(near(g.fireInterval(), .3f), "adrenaline speeds up firing at low health");
    g = quiet(); g.upLevel[neon::UP_SURGE] = 2; g.upLevel[neon::UP_BRAINCHIP] = 5; g.playerHp = 50;
    g.orbs.push_back({0, 0, 60, 0});
    run(g, 1);
    CHECK(g.level == 2 && near(g.xp, 60 * 1.4f - 80, .01f) && near(g.playerHp, 70), "brain chip XP and level surge heal");
    g = quiet();
    const float r = g.magnetRadius(); g.upLevel[neon::UP_ORBMAGNET] = 4;
    CHECK(near(g.magnetRadius(), r * 2, .01f), "orb magnet widens the pickup range");
    g = quiet(); g.upLevel[neon::UP_BLADES] = 2; g.tempTimer[neon::UP_BLADES] = 100;
    CHECK(g.bladeCount() == 2, "blade count follows the level");
    float bx, by; g.bladeAngle = 0; g.bladePos(0, bx, by);
    g.enemies.push_back(dummy(neon::TANK, bx, by, 1000));
    run(g, 1);
    CHECK(g.enemies[1].hp < 1000, "orbiting blades cut enemies");
    float left[2];
    for (int lv = 0; lv < 2; lv++) {  // same frame with and without thorns, so the player's own shot cancels out
        g = quiet(); g.upLevel[neon::UP_THORNS] = lv;
        g.enemies.push_back(dummy(neon::TANK, 50 * kPx, 0, 1000));
        run(g, 1);
        left[lv] = g.enemies[1].hp;
    }
    CHECK(near(left[0] - left[1], 4, .01f), "thorns aura damages nearby enemies");
}

static void testAbilities() {
    neon::Game g = quiet();
    CHECK(g.dash() && !g.dash(), "dash starts once and goes on cooldown");
    g.bullets.push_back({0, 0, 0, 0, 1.0f, 60, 20, true});
    run(g, 1);
    CHECK(near(g.playerHp, 100), "dash gives invulnerability");
    run(g, 40);
    CHECK(near(std::hypot(g.playerX, g.playerY), 210 * kPx, .002f) && near(g.dashCd, 10 - 41 * kDt, .01f), "dash covers 210px, 10s cooldown");
    g = quiet(); g.nukeReady = 1;
    CHECK(!g.nuke(), "nuke is locked below level 10");
    g.level = 10;
    g.enemies.push_back(dummy(neon::TANK, 100 * kPx, 0, 1000));
    g.bullets.push_back({100 * kPx, 0, 0, 0, 1.0f, 6, 5, true});
    CHECK(g.nuke() && g.nukeReady == 0 && g.enemies[1].hp < 1000 && g.bullets[0].life == 0, "nuke damages and clears bullets");
}

static void testPickups() {
    neon::Game g = quiet(); g.playerHp = 50;
    g.applyPickup(neon::PK_HEAL);
    CHECK(near(g.playerHp, 80), "heal pickup restores 30%");
    g.applyPickup(neon::PK_COINS);
    CHECK(near(g.shards, 1.1f), "coin pickup adds shards");
    g.applyPickup(neon::PK_PIERCE);
    CHECK(g.upLevel[neon::UP_PIERCE] == 1 && g.tempTimer[neon::UP_PIERCE] == 10, "temp upgrade pickup lasts 10s");
    run(g, 620);
    CHECK(g.upLevel[neon::UP_PIERCE] == 0, "temp upgrade expires");
    g.applyPickup(neon::PK_FREEZE);
    CHECK(g.enemies[0].frozen == 4.0f, "freeze pickup freezes enemies");
    g.playerHp = 50;
    g.pickups.push_back({neon::PK_SHIELD, 0, 0, 14, 0});
    run(g, 1);
    CHECK(g.pickups.empty() && g.tShield > 9, "walking over a pickup applies it");
}

static void testModesAndRelics() {
    neon::Game g(31); g.resize(1920, 1080, 1);
    g.startStory(1);
    CHECK(g.storyLevel == 1 && g.spawnLeft == 12 && !g.boss.active, "story level 1");
    g.spawnLeft = 0; g.update(kDt);
    CHECK(g.storyWon && g.storyStars == 3, "clearing a story level awards stars");
    g.restart();
    CHECK(g.storyLevel == 1 && !g.storyWon, "restart keeps the story level");
    g.startStory(20);
    CHECK(g.boss.active && g.spawnLeft == 0 && near(g.boss.maxHp, std::floor(13500.0f * 1.15f * 1.15f), 1) && g.boss.id == 1, "story boss every 10th level (storyGetBossHp: base * hpMult * chapterMult)");
    g.startDaily(100);
    CHECK(g.dailyMutator == 0 && g.playerHp == 50 && g.upLevel[neon::UP_CALIBER] == 3, "daily glass cannon mutator");
    g.start();
    CHECK(g.storyLevel == 0 && g.dailyMutator == -1 && g.playerHp == 100, "endless start resets the mode");
    g.wave = 10; g.spawnLeft = 0; g.lastEventWave = 0; g.rollWaveEvent();
    CHECK(g.waveEvent == -1, "no random events on boss waves");
    const int rel[2] = {0, 8};  // vitality, explosive rounds
    g.equipRelics(rel, 2); g.start();
    CHECK(g.playerMaxHp == 125 && g.evolved(0) && !g.evolved(1), "relics add bonuses and unlock evolutions");
}

static void testFixedStep() {
    neon::FixedStep fs;
    int calls = 0; bool exact = true;
    auto up = [&](float dt) { calls++; exact = exact && dt == static_cast<float>(neon::FixedStep::kDt); };
    CHECK(fs.advance(1.0 / 60, up) == 1 && fs.advance(.0175, up) == 1 && fs.advance(.0158, up) == 1, "jittery 60Hz frames give one step each");
    fs.reset();
    CHECK(fs.advance(1.0 / 120, up) == 0 && fs.advance(1.0 / 120, up) == 1, "120Hz screens step every other frame");
    fs.reset();
    CHECK(fs.advance(5.0, up) == neon::FixedStep::kMaxStepsPerFrame, "huge dt is capped");
    fs.reset(); calls = 0;
    for (int i = 0; i < 300; i++) fs.advance(1.0 / 30, up);
    CHECK(calls == 600, "30 fps keeps the 60Hz simulation rate");
    fs.reset();
    CHECK(fs.frame(2.0, up) == 1, "a stall runs one normal step without catch-up");
    fs.reset();
    CHECK(fs.frame(.05, up) == 2 && fs.alpha() >= 0 && fs.alpha() <= 1, "slow frame is clamped to 33ms");
    CHECK(exact, "every step uses the fixed dt");
    neon::Game a(8), b(8); neon::FixedStep sa, sb;  // different frame rates, same number of steps => same result
    a.resize(1920, 1080, 1); b.resize(1920, 1080, 1); a.start(); b.start();
    auto run1 = [](neon::Game& g, neon::FixedStep& s, double dt) {
        while (s.frames() < 1200) s.advance(dt, [&](float d) { if (s.frames() < 1200) { if (g.relicPending) g.pickRelic(0); if (g.levelUpPending) g.pickUpgrade(0); g.update(d); } });
    };
    run1(a, sa, 1.0 / 60); run1(b, sb, 1.0 / 30);
    CHECK(a.playerHp == b.playerHp && a.wave == b.wave && a.enemies.size() == b.enemies.size(), "simulation is independent of the frame rate");
}

static void testGameState() {
    neon::StoryState s;
    CHECK(s.unlocked == 1 && s.persistent.maxHp == 100 && s.persistent.next == 80 && s.persistent.critDmg == 2 &&
          s.persistent.nuke.radius == 280 && s.persistent.storyWeaponId == "pistol", "story state defaults");
    s.unlocked = 14; s.stars[1] = 3; s.stars[13] = 2; s.ngPlus = 1; s.ngPlusUnlocked = 2;
    s.persistent.level = 9; s.persistent.xp = 12.5; s.persistent.crit = .21; s.persistent.nuke.unlocked = true;
    s.persistent.storyWeaponId = "railgun"; s.persistent.perks["streak"] = 2; s.persistent.doublePickUsed = true;
    neon::StoryState r;
    CHECK(neon::loadStory(neon::saveStory(s), r), "story save loads");
    CHECK(r.unlocked == 14 && r.levelStars(1) == 3 && r.totalStars() == 5 && r.completedCount() == 2 && r.ngPlus == 1 && r.ngPlusUnlocked == 2, "progress round trip");
    CHECK(r.persistent.level == 9 && r.persistent.xp == 12.5 && r.persistent.crit == .21 && r.persistent.nuke.unlocked &&
          r.persistent.storyWeaponId == "railgun" && r.persistent.perks["streak"] == 2, "story player round trip");
    CHECK(!r.persistent.doublePickUsed, "doublePickUsed is not restored, as in the original");
    neon::StoryState bad;
    CHECK(!neon::loadStory("garbage", bad) && bad.unlocked == 1, "foreign text is rejected");
    CHECK(neon::loadStory("neon_story_v2\nunlocked=999\nstar.2=7\nstar.3=-1\np.level=0\np.xp=-5\np.next=0\np.maxHp=abc\np.crit=nan\n", bad), "damaged save still loads");
    CHECK(bad.unlocked == 200 && bad.levelStars(2) == 3 && bad.completedCount() == 1 && bad.persistent.level == 1 && bad.persistent.xp == 0 &&
          bad.persistent.next == 80 && bad.persistent.maxHp == 100 && bad.persistent.crit == .08, "invalid values are clamped or ignored");
}

static void testQuality() {
    CHECK(neon::deviceQualityLevel(true, 2, 8) == 0 && neon::deviceQualityLevel(true, 6, 8) == 1 && neon::deviceQualityLevel(false, 8, 8) == 2 &&
          neon::deviceQualityLevel(false, 8, 2) == 0, "device quality level");
    CHECK(neon::qualityProfile(1).maxParticles == 160 && neon::qualityProfile(2).starCount == 120, "quality profiles");
    neon::AutoQuality q(neon::qualityProfile(1));
    double now = 100000;
    auto ticks = [&](int n, double ms, bool paused = false) { for (int i = 0; i < n; i++) q.tick(ms, true, paused, now += 1000); };
    ticks(3, 30);
    CHECK(q.tier() == 0, "short lag is tolerated");
    ticks(1, 30);
    CHECK(q.tier() == 1 && q.maxParticles() == 128 && q.resolutionCap() == 2, "sustained lag lowers particles, resolution waits");
    ticks(1, 30, true);
    CHECK(q.resolutionCap() == 0.9 && q.resolution(1.0) == 0.9 && q.resolution(0.5) == 0.5, "resolution applies on pause, never raises");
    ticks(8, 50);
    CHECK(q.tier() == 1, "cooldown after a change");
    ticks(4, 50);
    CHECK(q.tier() == 2 && q.resolutionCap() == 0.8, "severe lag applies resolution immediately");
    ticks(8 + 30, 16);
    CHECK(q.tier() == 2, "no recovery within 60 seconds");
    ticks(30, 16);
    CHECK(q.tier() == 1, "recovers gradually");
    q.setOn(false);
    CHECK(q.tier() == 0 && q.resolutionCap() == 2, "turning it off restores full quality");
    neon::FrameTimeAverage avg;
    for (int i = 0; i < 400; i++) avg.add(1.0 / 30);
    CHECK(avg.ms() > 33 && avg.ms() < 33.4, "frame time average");
    avg.add(5.0);
    CHECK(avg.ms() < 33.4, "stalls are ignored by the average");
}

static void testSpatialGrid() {
    struct C { float x, y, r; };
    std::mt19937 rng(99);
    auto f = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); };
    neon::BulletGrid grid;
    int mismatches = 0, hits = 0;
    for (int round = 0; round < 200; round++) {
        std::vector<C> items(rng() % 81);
        for (auto& c : items) c = {f(-3, 3), f(-2, 2), rng() % 10 ? f(5, 20) * .002f : f(40, 80) * .002f};
        grid.build(items, .14f, 1.0f);
        for (int q = 0; q < 100; q++) {
            float x = f(-3.5f, 3.5f), y = f(-2.5f, 2.5f);
            const float r = f(0, .03f);
            if (q % 2 && !items.empty()) { const C& c = items[rng() % items.size()]; x = c.x + f(-.05f, .05f); y = c.y + f(-.05f, .05f); }  // near an item
            auto overlaps = [&](int i) { return std::hypot(x - items[i].x, y - items[i].y) < r + items[i].r; };
            int linear = -1;
            for (int i = 0; i < (int)items.size(); i++) if (overlaps(i)) { linear = i; break; }
            mismatches += grid.first(x, y, r, overlaps) != linear;
            hits += linear >= 0;
        }
    }
    CHECK(mismatches == 0 && hits > 1000, "spatial grid matches a linear scan");
    neon::Game g(3);
    g.resize(1920, 1080, 2); g.start();
    CHECK(g.bullets.capacity() >= 1024, "bullet pool is preallocated");
}

static void testWeaponUpgrades() {
    int levels[neon::kWeaponCount * 3] = {};
    levels[0 * 3 + 0] = 5; levels[0 * 3 + 2] = 5;  // shotgun pellets + slug
    levels[1 * 3 + 2] = 4;                         // smg_mag
    levels[10 * 3 + 0] = 2; levels[10 * 3 + 1] = 3; levels[5 * 3 + 0] = 99;
    auto fire = [&](int weapon, bool upgraded) {
        neon::Game g = quiet();
        if (upgraded) g.setWeaponUpgrades(levels, neon::kWeaponCount * 3);
        g.setSecondary(weapon);
        g.enemies.push_back(dummy(neon::TANK, 1.2f, 0, 1e6f));  // in weapon range
        run(g, 1);
        std::vector<neon::Bullet> out;
        for (auto& b : g.bullets) if (b.kind == neon::KIND_WEAPON + weapon) out.push_back(b);
        return out;
    };
    const auto a = fire(0, false), b = fire(0, true);
    CHECK(!a.empty() && b.size() == a.size() + 3 && b[0].pierce == a[0].pierce + 3, "shotgun pellets and slug upgrades");
    const auto s0 = fire(10, false), s1 = fire(10, true);
    CHECK(!s0.empty() && !s1.empty() && s1[0].pierce == s0[0].pierce + 3, "sniper pierce upgrade");
    neon::Game g = quiet();
    g.setWeaponUpgrades(levels, neon::kWeaponCount * 3);
    CHECK(g.maxCharges(1) == neon::kWeapons[1].charges + 12 && near(g.weaponDamageUp(10), 1.3f) && g.weaponUp[5][0] == 5, "charges, damage and clamping");
    g.start();
    CHECK(g.weaponUp[0][0] == 5, "upgrades survive a restart");
}

static void testRelicEffects() {
    neon::Game g = quiet();
    const int aegis[] = {14}; g.equipRelics(aegis, 1);
    g.playerHp = 100; g.hurtPlayer(10);
    CHECK(near(g.playerHp, 93), "aegis: flat damage reduction 3");
    g.hurtPlayer(2);
    CHECK(near(g.playerHp, 92), "reduced damage never drops below 1");
    const int mirror[] = {18}; g.equipRelics(mirror, 1);
    g.enemies.push_back(dummy(neon::TANK, 50 * kPx, 0, 100));
    g.hurtPlayer(12);
    CHECK(near(g.enemies.back().hp, 100 - 10 * .3f), "mirror shield reflects 30% of the reduced damage");
    const int god[] = {21}; g.equipRelics(god, 1);
    int dodged = 0;
    for (int i = 0; i < 400; i++) { g.invuln = 0; g.playerHp = 100; dodged += !g.hurtPlayer(5); }
    CHECK(dodged > 60 && dodged < 140, "god mode dodges about a quarter of hits");
    neon::Game c = quiet();
    const int chain[] = {19}; c.equipRelics(chain, 1);
    for (int i = 0; i < 6; i++) { neon::Enemy e = dummy(neon::TANK, 1.0f + i * 100 * kPx, 0, 1000); e.uid = 100 + i; c.enemies.push_back(e); }
    const size_t first = c.enemies.size() - 6;
    c.relicChain(c.enemies[first], 100);
    CHECK(near(c.enemies[first + 1].hp, 1000 - 60 * .75f) && near(c.enemies[first + 4].hp, 1000 - 60 * .75f * .75f * .75f * .75f) && c.enemies[first + 5].hp == 1000,
          "chain master: four jumps with 25% falloff");
}

static void testExpansionEnemies() {
    auto one = [&](int type, float distPx) {
        neon::Game g = quiet(); g.enemies.clear(); g.wave = 200;
        neon::Enemy e = dummy(type, g.playerX + distPx * kPx, g.playerY, 1e6f);
        e.r = neon::kEnemyDefs[type].r; e.speed = neon::kEnemyDefs[type].speed; e.shot = 0; e.timer = 5; e.uid = 7000 + type;
        g.enemies.push_back(e);
        return g;
    };
    auto hostile = [](const neon::Game& g) { int n = 0; for (auto& b : g.bullets) n += b.enemy; return n; };
    neon::Game c = one(neon::CARRIER, 380); run(c, 1);
    CHECK(hostile(c) == 3, "carrier fires a three-way volley");
    neon::Game s = one(neon::SHOCKER, 300); run(s, 1);
    CHECK(hostile(s) == 10, "shocker fires a ring of ten");
    neon::Game p = one(neon::PHANTOM, 600); p.enemies[0].timer = 0; run(p, 1);
    const float pd = std::hypot(p.enemies[0].x - p.playerX, p.enemies[0].y - p.playerY) / kPx;
    CHECK(hostile(p) == 2 && pd > 215 && pd < 345, "phantom blinks near the player and fires twice");
    neon::Game n = one(neon::NOVABOMBER, 90); run(n, 1);
    CHECK(hostile(n) == 8, "nova bomber bursts into eight shards");
    for (auto& e : n.enemies) CHECK(e.type != neon::NOVABOMBER, "nova bomber dies in its own blast");
    neon::Game r = one(neon::REAPER, 250); r.enemies[0].timer = 0; run(r, 1);
    CHECK(r.enemies[0].state == 1, "reaper winds up");
    run(r, 30);
    CHECK(r.enemies[0].state >= 2, "reaper lunges");
    neon::Game j = one(neon::JUGGERNAUT, 400); j.enemies[0].timer = 0; run(j, 1);
    const float x0 = j.enemies[0].x; CHECK(j.enemies[0].state == 1, "juggernaut winds up");
    run(j, 60);  // 0.6 s wind-up, then ~0.4 s of charging at 4.5 x 30 px/s = about 54 px
    CHECK(j.enemies[0].state == 2 && j.enemies[0].x < x0 - 45 * kPx && j.enemies[0].x > x0 - 65 * kPx, "juggernaut charges");
    for (int t = neon::REAPER; t <= neon::NOVABOMBER; t++) { neon::Game g = one(t, 500); run(g, 600); for (auto& e : g.enemies) CHECK(std::isfinite(e.x + e.y), "expansion enemy stays finite"); }
}

int main() {
    testExpansionEnemies();
    testRelicEffects();
    testWeaponUpgrades();
    testSpatialGrid();
    testQuality();
    testGameState();
    testFixedStep();
    testPlayer();
    testWaves();
    testEnemies();
    testBullets();
    testWeapons();
    testCompanions();
    testBoss();
    testOrbs();
    testProgression();
    testPerks();
    testAbilities();
    testPickups();
    testModesAndRelics();
    testDeterminism();
    const int sizes[][2] = {{2400, 1080}, {1280, 720}, {1080, 2400}};
    for (auto& s : sizes) {
        neon::Game g(12345);
        neon::Fx fx;
        g.resize(s[0], s[1], 2.75f);
        g.start();
        fx.reset(g);
        size_t maxParticles = 0;
        int maxLevel = 1, deaths = 0;
        float maxDist = 0;
        CHECK(g.wave == 1 && g.spawnLeft > 0, "wave 1 starts with spawns");
        int maxWave = 1;
        size_t maxEnemies = 0;
        for (int i = 0; i < 60 * 600; i++) {  // 10 simulated minutes @60fps
            const auto j = g.joystick();
            g.touch((j.cx + std::cos(i * .01f) * j.maxTravel) * g.pxPerDp, (j.cy + std::sin(i * .013f) * j.maxTravel) * g.pxPerDp, i ? 1 : 0);
            if (g.relicPending) g.pickRelic(0); if (g.levelUpPending) g.pickUpgrade(i % 3 % g.choiceCount);
            if (g.gameOver) { deaths++; g.start(); fx.reset(g); }
            g.update(1.0f / 60);
            fx.update(1.0f / 60, g);
            if (fx.particles.size() > maxParticles) maxParticles = fx.particles.size();
            if (!std::isfinite(fx.shakeX) || !std::isfinite(fx.damageFlash)) { CHECK(false, "fx non-finite"); break; }
            if (!finite(g)) { CHECK(false, "non-finite state"); break; }
            if (g.wave > maxWave) maxWave = g.wave;
            if (g.level > maxLevel) maxLevel = g.level;
            for (auto& e : g.enemies) maxDist = std::max(maxDist, std::hypot(e.x - g.playerX, e.y - g.playerY));
            if (g.boss.active) maxDist = std::max(maxDist, std::hypot(g.boss.x - g.playerX, g.boss.y - g.playerY));
            if (g.playerHp > g.playerMaxHp + .01f || !std::isfinite(g.xp)) { CHECK(false, "hp/xp invalid"); break; }
            if (g.enemies.size() > maxEnemies) maxEnemies = g.enemies.size();
            if (g.playerHp < 0 || g.playerHp > g.playerMaxHp + .01f) { CHECK(false, "hp out of range"); break; }
        }
        CHECK((int)maxEnemies <= neon::kMaxEnemies, "enemy cap respected");
        CHECK(maxParticles > 0 && maxParticles <= 700, "particles active and capped");
        CHECK(maxDist < 40.0f, "enemies keep chasing from where they are (no recycling as in the original; owner review #4), distances stay finite");
        CHECK(maxLevel > 1, "player levels up from orbs");
        std::printf("lvl=%d deaths=%d maxDist=%.2f ", maxLevel, deaths, maxDist);
        std::printf("%dx%d: maxWave=%d maxEnemies=%zu bullets=%zu\n", s[0], s[1], maxWave, maxEnemies, g.bullets.size());
    }
    // Biomes: switch every 10 waves, cycle after 5 biomes, transition blends over time.
    CHECK(neon::biomeIndexForWave(1) == 0 && neon::biomeIndexForWave(10) == 0, "biome 0 for waves 1-10");
    CHECK(neon::biomeIndexForWave(11) == 1 && neon::biomeIndexForWave(51) == 0, "biome change at 11, cycle at 51");
    {
        neon::Game g(1); neon::Fx fx;
        g.resize(1920, 1080, 2); g.start(); fx.reset(g);
        g.emit(neon::EvType::WaveStart, 0, 0, 0, 1, 1, 1, 11);
        fx.update(.016f, g);
        CHECK(fx.biomeIndex == 1 && fx.biomeBlend < 1 && fx.biomeFlash > 0, "biome transition starts on wave 11");
        for (int i = 0; i < 120; i++) fx.update(.016f, g);
        CHECK(fx.biomeBlend >= 1 && g.events.empty(), "biome transition completes, events consumed");
        g.emit(neon::EvType::BossKill, 0, 0, 52, 1, .3f, .5f);
        fx.update(.016f, g);
        CHECK(fx.particles.size() > 50 && fx.shake > 0, "boss kill makes burst and shake");
    }
    // Progression math
    {
        neon::Game g(3); g.resize(1920, 1080, 2); g.start();
        CHECK(std::abs(g.fireInterval() - .5f) < 1e-4f && g.damageMul() == 1.0f && g.playerMaxHp == 100, "base stats");
        g.upLevel[neon::UP_OVERCLOCK] = 6; g.upLevel[neon::UP_CALIBER] = 20; g.upLevel[neon::UP_MAGNET] = 99;
        CHECK(std::abs(g.fireInterval() - .2f) < 1e-4f, "fire rate capped");
        CHECK(g.damageMul() <= neon::base::DMG_MUL_CAP && g.magnetRadius() <= neon::base::MAGNET * neon::base::MAGNET_MUL_CAP + .01f, "caps");
        g.start();
        g.orbs.push_back({g.playerX, g.playerY, 100.0f, 0});
        g.update(1.0f / 60);
        CHECK(g.levelUpPending && g.choiceCount == 3 && g.level >= 2, "level up opens with 3 choices");
        const int pick = g.choices[0];
        g.pickUpgrade(0);
        CHECK(!g.levelUpPending && g.upLevel[pick] >= 1, "pick applies upgrade and resumes");
        g.orbs.push_back({g.playerX, g.playerY, 600.0f, 0});  // several levels at once queue up
        g.update(1.0f / 60);
        int picks = 0;
        while ((g.levelUpPending || g.weaponPending) && picks < 10) { if (g.weaponPending) g.pickWeapon(-1); else g.pickUpgrade(0); picks++; }
        CHECK(picks >= 3 && !g.levelUpPending, "queued level-ups are offered one after another");
    }
    // New enemies + temp upgrades + game over
    {
        neon::Game g(5); g.resize(1920, 1080, 2); g.start();
        g.wave = 50;
        for (int t : {neon::HEALER, neon::GHOST, neon::ELITE, neon::DASHER, neon::MINELAYER, neon::VORTEX, neon::LANCER, neon::HIVE, neon::BOMBER, neon::BERSERKER}) {
            g.enemies.clear();
            g.enemies.push_back({t, 1.0f, 0.0f, 100, 14, 70, 3, 0, 1, 0, 0});
            g.enemies.back().maxHp = 100; g.enemies.back().uid = 900 + t;
            for (int i = 0; i < 600 && !g.gameOver; i++) g.update(1.0f / 60);
            CHECK(std::isfinite(g.enemies.empty() ? 0.f : g.enemies[0].x), "new enemy stays finite");
        }
        g.start();
        g.upLevel[neon::UP_REGEN] = 3; g.tempTimer[neon::UP_REGEN] = .5f; g.playerHp = 50;
        for (int i = 0; i < 20; i++) g.update(1.0f / 60);
        CHECK(g.playerHp > 50, "regen heals");
        for (int i = 0; i < 60; i++) g.update(1.0f / 60);
        CHECK(g.upLevel[neon::UP_REGEN] == 0, "temp upgrade expires");
        g.playerHp = 0; g.update(1.0f / 60);
        CHECK(g.gameOver, "dying ends the run");
        g.start();
        CHECK(!g.gameOver && g.playerHp == 100, "restart resets the run");
    }
    // Perks: blades hurt, streak stacks, plating reduces damage, blades expire
    {
        neon::Game g(7); g.resize(1920, 1080, 2); g.start(); g.upLevel[neon::UP_BLADES] = 3; g.tempTimer[neon::UP_BLADES] = 1.0f;
        g.enemies.clear(); g.enemies.push_back({neon::CHASER, g.playerX + 84 * 2.0f / 1080, g.playerY, 1000, 14, 0, 3, 0, 1, 0, 0});
        g.enemies.back().maxHp = 1000; g.enemies.back().uid = 5;
        for (int i = 0; i < 30; i++) g.update(1.f / 60);
        CHECK(g.enemies.empty() || g.enemies[0].hp < 1000, "blades damage enemies");
        g.wave = g.bladeStartWave + 3;  // endless: blades fade after 3 waves (perks.js BLADE_WAVES)
        g.update(1.f / 60);
        CHECK(g.upLevel[neon::UP_BLADES] == 0, "blades expire");
        g.streakN = 5; g.upLevel[neon::UP_STREAK] = 2;
        CHECK(g.damageMul() > 1.0f + 5 * .012f * 2 - .001f, "streak boosts damage");
    }
    // Each secondary weapon (with its on-hit effect) runs for 20 s against a crowd
    for (int w = 0; w < neon::kWeaponCount; w++) {
        neon::Game g(500 + w); g.resize(1920, 1080, 2); g.start(); g.wave = 12; g.playerHp = 1e6f; g.playerMaxHp = 1e6f;
        g.setSecondary(w);
        for (int i = 0; i < 1200; i++) g.update(1.f / 60);
        CHECK(finite(g), "weapon effect run stays finite");
    }
    // Relics apply their stats and survive a restart
    {
        neon::Game g(11); g.resize(1920, 1080, 2);
        const int ids[] = {0, 5, 13, 10};  // vitality, damage_amp, sniper_eye, overcharge
        g.equipRelics(ids, 4); g.start();
        CHECK(g.playerMaxHp == neon::base::HP + 25, "vitality raises max HP");
        CHECK(g.damageMul() >= 1.2f, "damage amp raises damage");
        CHECK(g.critChance() > neon::base::CRIT, "sniper eye raises crit");
        g.start();
        CHECK(g.playerMaxHp == neon::base::HP + 25, "relics persist across restart");
        for (int i = 0; i < 600; i++) g.update(1.f / 60);
        CHECK(finite(g), "relic run stays finite");
    }
    // Relics apply their stats and survive a restart
    {
        neon::Game g(11); g.resize(1920, 1080, 2);
        const int ids[] = {0, 5, 13, 10};  // vitality, damage_amp, sniper_eye, overcharge
        g.equipRelics(ids, 4); g.start();
        CHECK(g.playerMaxHp == neon::base::HP + 25, "vitality raises max HP");
        CHECK(g.damageMul() >= 1.2f, "damage amp raises damage");
        CHECK(g.critChance() > neon::base::CRIT, "sniper eye raises crit");
        g.start();
        CHECK(g.playerMaxHp == neon::base::HP + 25, "relics persist across restart");
        for (int i = 0; i < 600; i++) g.update(1.f / 60);
        CHECK(finite(g), "relic run stays finite");
    }
    // Story mode: level 1 is winnable by auto-fire, boss levels spawn the matching boss, restart replays the level
    {
        neon::Game g(21); g.resize(1920, 1080, 2); g.startStory(1); g.playerMaxHp = g.playerHp = 1200;  // an idle player: grunts (touch 5) outdamage the starting HP; 1200 since the companion roams and kites (_compMove) instead of orbiting
        CHECK(g.storyLevel == 1 && g.spawnLeft == 12, "story level 1 has 12 enemies");
        for (int i = 0; i < 60 * 120 && !g.storyWon && !g.gameOver; i++) { if (g.levelUpPending) g.pickUpgrade(0); g.update(1.f / 60); }  // a companion that roams and kills sooner can level the idle player up: pick the card
        CHECK(g.storyWon && g.storyStars >= 1, "story level 1 can be cleared");
        {   // storyPersistent: the player's level / upgrades / max HP carry from a won level into the next one
            const int calibre = g.upLevel[neon::UP_CALIBER], lv = g.level;
            CHECK(g.storyCarry.valid && g.storyCarry.level == lv && g.storyCarry.upLevel[neon::UP_CALIBER] == calibre, "winning a level records the carried player");
            g.startStory(2);
            CHECK(g.level >= lv && g.upLevel[neon::UP_CALIBER] == calibre && g.playerHp == g.playerMaxHp, "next level starts with the carried player");
            g.upLevel[neon::UP_CALIBER] += 2; g.level += 3;
            g.restart();  // a level that is not won leaves the carry untouched
            CHECK(g.upLevel[neon::UP_CALIBER] == calibre && g.storyCarry.upLevel[neon::UP_CALIBER] == calibre, "an unwon level does not change the carry");
            g.startStory(1);
        }
        g.restart(); CHECK(g.storyLevel == 1 && !g.storyWon, "restart replays the same level");
        g.startStory(30); CHECK(g.boss.active && g.boss.id == 2, "level 30 spawns boss #3");
        g.startStory(9); CHECK(g.spawnLeft == (int)((12 + 0) * .7f), "elite level has fewer, tougher enemies");
        g.resetStoryCarry(); g.startStory(1); g.playerHp = g.playerMaxHp = 1e6f; for (int i = 0; i < 300; i++) g.update(1.f / 60);
        bool onlyRoster = true;
        for (auto& e : g.enemies) { bool ok = false; for (int r : neon::kChapterEnemies[0]) ok |= r == e.type; onlyRoster &= ok; }
        CHECK(onlyRoster && !g.enemies.empty(), "chapter 1 only spawns its own roster");
        g.startStory(200); for (int i = 0; i < 600; i++) g.update(1.f / 60);
        CHECK(finite(g), "level 200 stays finite");
        g.start(); CHECK(g.storyLevel == 0, "start() returns to endless");
    }
    // Evolutions: relic + weapon combination turns on the empowered version
    {
        neon::Game g(31); g.resize(1920, 1080, 2); g.start();
        g.setSecondary(5); CHECK(!g.evolved(5), "rocket not evolved without relic");
        const int ids[] = {17}; g.equipRelics(ids, 1);
        CHECK(g.evolved(5) && !g.evolved(0), "nuke core evolves the rocket only");
        g.wave = 12; g.playerHp = g.playerMaxHp = 1e6f;
        for (int i = 0; i < 1200; i++) g.update(1.f / 60);
        CHECK(finite(g), "evolved weapon run stays finite");
        for (int w = 0; w < neon::kEvoCount; w++) {
            neon::Game h(40 + w); h.resize(1920, 1080, 2); h.start(); h.setSecondary(neon::kEvos[w].weapon);
            const int r[] = {neon::kEvos[w].relic}; h.equipRelics(r, 1); h.wave = 14; h.playerHp = h.playerMaxHp = 1e6f;
            for (int i = 0; i < 900; i++) h.update(1.f / 60);
            CHECK(finite(h) && h.evolved(neon::kEvos[w].weapon), "every evolution runs");
        }
    }
    // Nuke: locked before level 10, charges from kills, clears the screen
    {
        neon::Game g(51); g.resize(1920, 1080, 2); g.start();
        CHECK(!g.nuke(), "nuke locked below level 10");
        g.level = 10; g.nukeReady = 1; g.playerHp = g.playerMaxHp = 1e6f; g.update(1.f / 60);
        g.enemies.clear(); g.enemies.push_back({neon::CHASER, g.playerX + .2f, g.playerY, 50, 14, 0, 3, 0, 1, 0, 0});
        const bool fired = g.nuke();
        for (int i = 0; i < 5; i++) g.update(1.f / 60);
        CHECK(fired && g.nukeReady == 0 && (g.enemies.empty() || g.enemies[0].hp < 50), "nuke fires and damages");
        CHECK(!g.nuke(), "nuke needs a charge");
    }
    // Daily mutators and NG+
    for (unsigned sd = 0; sd < 5; sd++) {
        neon::Game g(60 + sd); g.resize(1920, 1080, 2); g.startDaily(20261202 + sd);
        CHECK(g.dailyMutator == (int)((20261202 + sd) % 5), "daily mutator follows the seed");
        g.playerHp = g.playerMaxHp = 1e6f;
        for (int i = 0; i < 900; i++) g.update(1.f / 60);
        CHECK(finite(g), "daily run stays finite");
    }
    {
        neon::Game a(1), b(1); a.resize(1920, 1080, 2); b.resize(1920, 1080, 2);
        a.startStory(5, 0); b.startStory(5, 2);
        CHECK(b.storyHpMul > a.storyHpMul * 1.9f, "NG+ makes enemies tougher");
        neon::Game c(1); c.resize(1920, 1080, 2); c.startStory(5, 1);
        CHECK(std::abs(c.storyHpMul - a.storyHpMul * 2.0f) < 1e-4f && std::abs(c.storyDmgMul - a.storyDmgMul * 1.5f) < 1e-4f &&
              std::abs(c.storySpeedMul - a.storySpeedMul * 1.15f) < 1e-5f && c.storyHpMul == b.storyHpMul, "NG+ multipliers are fixed: HP x2, damage x1.5, speed x1.15 for any NG+ level");
        b.restart(); CHECK(b.ngPlus == 2 && b.storyLevel == 5, "restart keeps NG+");
    }
    // Nuke upgrades raise capacity and only appear once unlocked
    {
        neon::Game g(71); g.resize(1920, 1080, 2); g.start();
        g.upLevel[neon::UP_NUKE_CHARGES] = 2; CHECK(g.nukeMaxReady() == 5, "nuke cells add stored charges");
        bool sawNuke = false;
        for (int t = 0; t < 40; t++) { g.level = 3; g.xp = g.xpNext; g.update(1.f / 60); for (int c = 0; c < g.choiceCount; c++) sawNuke |= g.choices[c] >= neon::UP_NUKE_DMG; while (g.levelUpPending) g.pickUpgrade(0); }
        CHECK(!sawNuke, "nuke cards are not offered before level 10");
    }
    // Thorns hurt adjacent enemies; double pick queues another pick round
    {
        neon::Game g(81); g.resize(1920, 1080, 2); g.start(); g.upLevel[neon::UP_THORNS] = 3; g.playerHp = g.playerMaxHp = 1e6f;
        g.enemies.clear(); g.enemies.push_back({neon::TANK, g.playerX + .02f, g.playerY, 1000, 26, 0, 0, 0, 1, 0, 0});
        g.enemies.back().maxHp = 1000;
        for (int i = 0; i < 30; i++) g.update(1.f / 60);
        CHECK(g.enemies.empty() || g.enemies[0].hp < 1000, "thorns damage adjacent enemies");
    }
    // Unbounded world: the player can walk past the old screen bounds
    {
        neon::Game g(91); g.resize(1920, 1080, 2); g.start(); g.playerHp = g.playerMaxHp = 1e6f;
        g.touch(g.joystick().cx * g.pxPerDp, g.joystick().cy * g.pxPerDp, 0);
        g.touch((g.joystick().cx + g.joystick().maxTravel) * g.pxPerDp, g.joystick().cy * g.pxPerDp, 1);
        for (int i = 0; i < 300; i++) g.update(1.f / 60);
        CHECK(g.playerX > 1.8f, "player moves beyond the old screen bounds");
    }
    // Pickups: every kind applies without breaking the sim; freeze stops enemies; temp upgrades come from drops only
    {
        for (int kd = 0; kd < neon::kPickupKinds; kd++) {
            neon::Game g(100 + kd); g.resize(1920, 1080, 2); g.start(); g.wave = 8; g.playerHp = 60;
            g.pickups.push_back({kd, g.playerX, g.playerY, 14.0f, 0});
            for (int i = 0; i < 300; i++) g.update(1.f / 60);
            CHECK(finite(g), "pickup kind stays finite");
        }
        neon::Game g(7); g.resize(1920, 1080, 2); g.start();
        g.pickups.push_back({neon::PK_PIERCE, g.playerX, g.playerY, 14.0f, 0}); g.update(1.f / 60);
        CHECK(g.upLevel[neon::UP_PIERCE] >= 1, "temp upgrade pickup raises the level");
        bool tempOffered = false;
        for (int t = 0; t < 40; t++) { g.level = 3; g.xp = g.xpNext; g.update(1.f / 60); for (int c = 0; c < g.choiceCount; c++) tempOffered |= neon::kUpgrades[g.choices[c]].temp; while (g.levelUpPending) g.pickUpgrade(0); }
        CHECK(!tempOffered, "temp powers are never offered as level-up cards");
    }
    // Story-only enemy types: every one spawns, behaves, and dies without breaking the sim; none appear in endless
    {
        for (int ty = neon::GRUNT; ty < neon::kEnemyTypeCount; ty++) {
            neon::Game g(300 + ty); g.resize(1920, 1080, 2); g.start(); g.wave = 12; g.playerMaxHp = g.playerHp = 1000;
            for (int i = 0; i < 3; i++) {
                g.enemies.push_back({ty, g.playerX + .5f, g.playerY + .3f * i, 200, 14, 70, 3, 10, 1, 0, 0});
                g.enemies.back().maxHp = 200; g.enemies.back().uid = 950 + i;
            }
            for (int i = 0; i < 600; i++) g.update(1.f / 60);
            CHECK(finite(g), "story enemy type stays finite");
        }
        neon::Game g(9); g.resize(1920, 1080, 2); g.start();
        bool storyOnly = false;
        for (int i = 0; i < 60 * 90; i++) { g.update(1.f / 60); g.playerHp = g.playerMaxHp; for (auto& e : g.enemies) storyOnly |= e.type >= neon::GRUNT; }
        CHECK(!storyOnly, "endless mode never spawns story-only enemies");
    }
    // Sorcerer bolts curve towards the player
    {
        neon::Game g(4); g.resize(1920, 1080, 2); g.start(); g.bullets.clear(); g.enemies.clear();
        neon::Bullet b{g.playerX - .5f, g.playerY + .5f, 0, -.3f, 3, 6, 10, true, neon::KIND_ENEMY}; b.seek = true;
        g.bullets.push_back(b);
        const float d0 = std::hypot(b.x - g.playerX, b.y - g.playerY);
        for (int i = 0; i < 20; i++) g.update(1.f / 60);
        CHECK(g.bullets.empty() || std::hypot(g.bullets[0].x - g.playerX, g.bullets[0].y - g.playerY) < d0 || g.playerHp < g.playerMaxHp, "seeking bolt closes in on the player");
        CHECK(g.bullets.empty() || g.bullets[0].vx > 0, "seeking bolt turned towards the player");
    }
    // Wave events: roll only in endless from wave 4, apply multipliers and the right ids, never on boss waves
    {
        int seen[neon::kWaveEventCount] = {0}; bool bad = false;
        for (int s = 0; s < 400; s++) {
            neon::Game g(1000 + s); g.resize(1920, 1080, 2); g.start();
            g.wave = 4 + s % 5; if (g.wave % 10 == 0) g.wave++;
            g.lastEventWave = 0; g.spawnLeft = 20; g.rollWaveEvent();
            if (g.waveEvent >= 0) {
                seen[g.waveEvent]++;
                const auto& ev = neon::kWaveEvents[g.waveEvent];
                bad |= g.evHp != ev.hp || g.spawnLeft < 0 || g.spawnLeft > 80 || (int)g.enemies.size() > neon::kMaxEnemies;
                if (ev.ring) bad |= g.enemies.size() < 8;
            }
        }
        int kinds = 0; for (int c : seen) kinds += c > 0;
        CHECK(kinds == neon::kWaveEventCount && !bad, "all six wave events occur with sane effects");
        neon::Game g(1); g.resize(1920, 1080, 2); g.start(); g.wave = 10; g.lastEventWave = 0; g.spawnLeft = 20; g.rollWaveEvent();
        CHECK(g.waveEvent < 0, "no event on boss waves");
        neon::Game s(2); s.resize(1920, 1080, 2); s.startStory(3); s.wave = 6; s.rollWaveEvent();
        CHECK(s.waveEvent < 0, "no event in story");
    }
    // Every companion fights for 20 s without breaking the sim
    for (int c = 0; c < neon::kCompanionCount; c++) {
        neon::Game g(300 + c); g.resize(1920, 1080, 2); g.start(); g.companionIndex = c; g.playerHp = 1e6f; g.playerMaxHp = 1e6f;
        for (int i = 0; i < 1200; i++) g.update(1.f / 60);
        CHECK(finite(g), "companion run stays finite");
    }
    // Every boss pattern fires without producing NaNs; dash grants invulnerability and cools down
    {
        for (int id = 0; id < 20; id++) {
            neon::Game g(100 + id); g.resize(1920, 1080, 2); g.start(); g.playerHp = 1e6f; g.playerMaxHp = 1e6f;
            g.boss = neon::Boss{}; g.boss.active = true; g.boss.id = id; g.boss.hp = g.boss.maxHp = 1e7f; g.boss.x = .5f; g.boss.y = .3f; g.boss.shot = .01f;
            size_t most = 0;
            for (int i = 0; i < 600; i++) { g.update(1.f / 60); most = std::max(most, g.bullets.size()); }
            CHECK(most > 0 && finite(g), "boss pattern fires and stays finite");
        }
        neon::Game g(5); g.resize(1920, 1080, 2); g.start();
        CHECK(g.dash() && !g.dash(), "dash triggers once then cools down");
        g.playerHp = 50; g.bullets.push_back({g.playerX, g.playerY, 0, 0, 5, 6, 30, true, neon::KIND_BOSS});
        g.update(1.f / 60);
        CHECK(g.playerHp >= 50, "dash is invulnerable");
    }
    // Special behaviours: mines, hive drones, bomber blast, vortex pull, lancer burst
    {
        neon::Game g(9); g.resize(1920, 1080, 2); g.start(); g.wave = 30; g.playerHp = 1e6f; g.playerMaxHp = 1e6f;
        auto put = [&](int t, float x, float y) { g.enemies.clear(); g.bullets.clear(); g.orbs.clear();
            g.enemies.push_back(g.enemies.empty() ? neon::Enemy{t, x, y, 1e6f, 14, 60, 3, 18, 0.01f, 0, 0} : neon::Enemy{t, x, y, 1e6f, 14, 60, 3, 18, 0.01f, 0, 0});
            g.enemies.back().maxHp = 1e6f; g.enemies.back().uid = 77; g.enemies.back().shot = .01f; };
        put(neon::MINELAYER, 1.0f, 0);
        bool sawMine = false; for (int i = 0; i < 400; i++) { g.update(1.f / 60); for (auto& b : g.bullets) if (b.mine) sawMine = true; }
        CHECK(sawMine, "minelayer plants mines");
        put(neon::HIVE, 1.0f, 0);
        size_t maxDrones = 0; for (int i = 0; i < 900; i++) { g.update(1.f / 60); maxDrones = std::max(maxDrones, g.enemies.size()); }
        CHECK(maxDrones >= 3 && maxDrones <= 8, "hive spawns a limited number of drones");
        put(neon::BOMBER, 0.05f, 0);
        for (int i = 0; i < 5; i++) g.update(1.f / 60);
        bool bomberGone = true; for (auto& e : g.enemies) if (e.type == neon::BOMBER) bomberGone = false;
        CHECK(bomberGone, "bomber explodes on contact");
        put(neon::VORTEX, 0.5f, 0); g.playerX = 0;
        for (int i = 0; i < 120; i++) g.update(1.f / 60);
        CHECK(g.playerX > 0.01f, "vortex pulls the player");
        put(neon::LANCER, 1.0f, 0);
        bool sawLance = false; for (int i = 0; i < 400; i++) { g.update(1.f / 60); for (auto& b : g.bullets) if (b.kind == neon::KIND_LANCER) sawLance = true; }
        CHECK(sawLance, "lancer fires a burst");
    }
    // Determinism: same seed + same inputs => same result.
    neon::Game a(7), b(7);
    a.resize(1920, 1080, 2); b.resize(1920, 1080, 2); a.start(); b.start();
    for (int i = 0; i < 3000; i++) { a.update(1.0f / 60); b.update(1.0f / 60); }
    CHECK(a.enemies.size() == b.enemies.size() && a.wave == b.wave && a.playerHp == b.playerHp, "deterministic with seed");
    std::printf(fails ? "FAILED (%d)\n" : "OK\n", fails);
    return fails ? 1 : 0;
}
