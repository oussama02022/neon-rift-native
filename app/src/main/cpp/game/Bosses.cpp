// Game unit: boss spawn, movement, attack patterns, special attacks and elite guards.
// Ported from js/entities/boss.js (bossSpawn, bossUpdate, bossUpdateMovement, bossExecuteAttack, bossSpecialAttack, bossShootBullet,
// bossSpawnEliteGuards, bossGuardUpdate). Built via #include at the end of Game.cpp.
// Units: positions/speeds in the JS are pixels; here world units = px * 2 / height (k). `setTimeout` calls become Boss::delayed entries.
#include "Game.h"
#include "GameInternal.h"

namespace neon {

namespace {

constexpr float kTau = 2 * 3.14159265358979f;
constexpr float kPiB = 3.14159265358979f;


// BOSSES[] in config.js: pattern, speed, bulletDmg (touchDmg is 7 for all of them)
struct BossDef { int pat; float speed, bulletDmg; };
constexpr BossDef kBossDefs[20] = {
    {P_RADIAL, 35, 12}, {P_BURST_RAPID, 40, 12}, {P_PINWHEEL, 38, 13}, {P_WALL, 32, 11}, {P_CROSS, 42, 13},
    {P_SHOCKWAVE, 38, 12}, {P_TWIN_SPIRAL, 36, 14}, {P_SPIRAL_IN, 40, 14}, {P_LASER_LINES, 34, 14}, {P_MINIONS, 30, 13},
    {P_PINWHEEL, 42, 13}, {P_WALL, 28, 13}, {P_TELEPORT, 44, 14}, {P_SHOCKWAVE, 34, 13}, {P_BURST_RAPID, 40, 15},
    {P_HOMING, 38, 15}, {P_TELEPORT, 42, 14}, {P_LASER_LINES, 40, 15}, {P_HOMING, 36, 15}, {P_FINAL, 45, 15}};
// ENDLESS_BOSS_ORDER
constexpr int kEndlessOrder[20] = {0, 1, 3, 2, 4, 5, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19};

// Boss::Delayed kinds (the setTimeout closures of boss.js)

}  // namespace

// ------------------------------------------------------------------ spawn
void Game::spawnBoss(int forcedIdx) {
    int idx;
    if (forcedIdx >= 0 && forcedIdx < 20) {
        idx = forcedIdx;
    } else {
        const int cycle = wave / 10 - 1;
        idx = kEndlessOrder[((cycle % 20) + 20) % 20];
    }
    seenBosses |= 1ull << idx;
    const BossDef& def = kBossDefs[idx];
    int rank = idx + 1;
    for (int i = 0; i < 20; i++) if (kEndlessOrder[i] == idx) rank = i + 1;
    const float bossScale = (1 + (rank - 1) * .15f) * (1 + (level - 1) * .035f);
    const float hp = (600 + wave * 90) * 1.25f * bossScale;
    const float a = rnd(0, kTau), reach = std::max(width, height) * .55f * 2.0f / height;

    boss = Boss{};
    boss.active = true;
    boss.x = playerX + std::cos(a) * reach;
    boss.y = playerY + std::sin(a) * reach;
    boss.hp = boss.maxHp = hp;
    boss.r = 50.0f + std::min(20, idx + 1);
    boss.speed = def.speed * (1 + (level - 1) * .02f);
    boss.shot = 2;
    boss.id = idx;
    boss.phase = 1;
    boss.pat = def.pat;
    boss.rank = rank;
    boss.bulletDmg = def.bulletDmg;
    boss.touchDmg = 7;
    boss.specialT = std::max(3.8f, 6.2f - rank * .1f);
    boss.entrance = 2.5f;
    boss.strafeDir = rnd(0, 1) < .5f ? 1 : -1;
    boss.prevPX = playerX;
    boss.prevPY = playerY;
    boss.ready = true;
    boss.delayed.push_back({.8f, DL_GUARDS, 0, 0, 0});  // guards appear 800ms after the boss
}

// ------------------------------------------------------------------ shooting helpers (bossShootBullet & co)
void Game::bossShoot(float angle, float speedPx) {
    const float k = 2.0f / height;
    const float spdMul = 1 + (boss.phase - 1) * .2f;
    const float dmg = boss.bulletDmg * (1 + (boss.phase - 1) * .3f);
    const float sp = std::min(speedPx * spdMul, 400.0f) * k;
    Bullet nb{boss.x + std::cos(angle) * boss.r * .7f * k, boss.y + std::sin(angle) * boss.r * .7f * k,
              std::cos(angle) * sp, std::sin(angle) * sp, 3.5f, 6, dmg, true, KIND_BOSS};
    nb.bStyle = boss.story ? 0 : boss.id % 20 + 1;
    bullets.push_back(nb);
    playCue(CUE_BOSS_SHOOT);
}

void Game::bossRadial(int count) {
    for (int i = 0; i < count; i++) bossShoot((kTau / count) * i + boss.angle * .3f, 260);
}

void Game::bossPredictive(int count, float spread) {
    count = std::min(count, 5);
    spread = std::max(spread, .2f);  // gaps the player can slip through
    const float px = playerX + boss.pvx * .15f, py = playerY + boss.pvy * .15f;
    const float base = std::atan2(py - boss.y, px - boss.x);
    for (int i = 0; i < count; i++) bossShoot(base + (i - (count - 1) / 2.0f) * spread, 340);
}

void Game::bossAimedVolley() { bossPredictive(5, .2f); }

void Game::bossHoming(int count) {
    const float k = 2.0f / height, base = std::atan2(playerY - boss.y, playerX - boss.x);
    for (int i = 0; i < count; i++) {
        const float aa = base + rnd(-.4f, .4f);
        Bullet b{boss.x + std::cos(aa) * boss.r * .7f * k, boss.y + std::sin(aa) * boss.r * .7f * k,
                 std::cos(aa) * 220 * k, std::sin(aa) * 220 * k, 4.5f, 7, boss.bulletDmg * 1.2f, true, KIND_BOSS};
        b.homing = .5f;
        b.bStyle = boss.story ? 0 : boss.id % 20 + 1;
        bullets.push_back(b);
    }
}

// ------------------------------------------------------------------ delayed actions (setTimeout)
void Game::bossRunDelayed(const Boss::Delayed& d) {
    if (boss.hp <= 0) return;  // every closure in boss.js starts with `if (e.hp > 0)`
    switch (d.kind) {
        case DL_RADIAL: bossRadial(d.n); break;
        case DL_RING_SPIRAL:
            for (int i = 0; i < d.n; i++) bossShoot(boss.spiral + (kTau * i / d.n) + d.a, d.b);
            break;
        case DL_SHOOT: bossShoot(d.a, d.b); break;
        case DL_EXPLODE: explode(boss.x, boss.y, d.a, d.b); break;  // bulletExplode(e.x, e.y, radius, dmg): also hits enemies near the boss
        case DL_TELE_VOLLEY:
            bossPredictive(d.n == 3 ? 9 : 7, .11f);
            bossRadial(d.n == 3 ? 24 : 16);
            break;
        case DL_BURST_AIM:
            if (boss.postTeleport <= 0) bossPredictive(d.n, .12f);
            break;
        case DL_LASER:
            if (boss.postTeleport <= 0) bossShoot(d.a, d.b);
            break;
        case DL_SPEED_DIV: boss.speed /= d.a; break;
        case DL_SWARM: {  // enemySpawn('swarm'): a group of 3 + wave/10 around one angle
            const float a = rnd(0, kTau);
            for (int i = 0; i < 3 + wave / 10 && (int)enemies.size() < kMaxEnemies; i++) spawnOne(SWARM, a + rnd(-.5f, .5f), rnd(-40, 40));
            break;
        }
        case DL_GUARDS: bossSpawnGuards(); break;
        case DL_LANCE_START:  // boss 8: after 300ms ten fast shots along the original aim
            for (int j = 0; j < 10; j++) boss.delayed.push_back({j * .04f, DL_SHOOT, d.a, 500, 0});
            break;
        default: storyRunDelayed(d); break;  // storyBoss.js closures (StoryBosses.cpp)
    }
}

// ------------------------------------------------------------------ special attacks (bossSpecialAttack, one per boss id)
void Game::bossSpecial() {
    playCue(CUE_BOSS_PHASE);
    Boss& b = boss;
    const float k = 2.0f / height;
    auto at = [&](float t, int kind, float a = 0, float bb = 0, int n = 0) { b.delayed.push_back({t, kind, a, bb, n}); };
    const float baseA = std::atan2(playerY - b.y, playerX - b.x);
    switch (b.id) {
        case 0:
            bossRadial(16);
            at(.4f, DL_RING_SPIRAL, .2f, 300, 16);
            break;
        case 1:
            b.chargeActive = true; b.chargeT = .8f; b.chargeX = playerX; b.chargeY = playerY;
            break;
        case 2: {
            const float start = b.spiral;
            for (int i = 0; i < 24; i++) at(i * .06f, DL_SHOOT, start + i * .3f, 320);
            break;
        }
        case 3:
            for (int i = 0; i < 24; i++) bossShoot((kTau / 24) * i, 380);
            at(.3f, DL_EXPLODE, 200, 40);
            break;
        case 4: {
            const float ta = rnd(0, kTau), tr = rnd(240, 320) * k;
            b.x = playerX + std::cos(ta) * tr; b.y = playerY + std::sin(ta) * tr;
            emit(EvType::Teleport, b.x, b.y, b.r * k, .66f, .42f, 1.0f);
            b.postTeleport = 2.0f;
            break;
        }
        case 5: bossRadial(30); break;
        case 6:  // fire patches around the boss are part of D (firePatches); the shots are ours
            for (int i = 0; i < 20; i++) bossShoot((kTau / 20) * i, 280);
            break;
        case 7: bossRadial(18); break;
        case 8:
            for (int i = -2; i <= 2; i++) bossShoot(baseA + i * .1f, 400);
            at(.3f, DL_LANCE_START, baseA);
            break;
        case 9:
            for (int i = 0; i < 6; i++) at(i * .1f, DL_SWARM);
            break;
        case 10: {
            const float start = b.spiral;
            for (int i = 0; i < 20; i++) { at(i * .04f, DL_SHOOT, start + i * .4f, 360); at(i * .04f, DL_SHOOT, start + i * .4f + kPiB, 360); }
            break;
        }
        case 11:
            for (int i = 0; i < 3; i++) at(i * .25f, DL_EXPLODE, 180.0f + i * 60, 30);
            break;
        case 12: {
            const float ta = rnd(0, kTau), tr = rnd(200, 300) * k;
            b.x = playerX + std::cos(ta) * tr; b.y = playerY + std::sin(ta) * tr;
            emit(EvType::Teleport, b.x, b.y, b.r * k, .88f, .88f, 1.0f);
            b.postTeleport = 2.0f;
            break;
        }
        case 13:
            bossRadial(24);
            b.speed *= 1.5f;
            at(2.0f, DL_SPEED_DIV, 1.5f);
            break;
        case 14:
            bossRadial(30);
            at(.25f, DL_RADIAL, 0, 0, 24);
            at(.5f, DL_RADIAL, 0, 0, 18);
            break;
        case 15: bossHoming(12); break;
        case 16: bossRadial(16); break;
        case 17:
            for (int i = 0; i < 12; i++)
                for (int q = 0; q < 4; q++) at(i * .06f, DL_SHOOT, baseA + q * kPiB / 2, 500);
            break;
        case 18: {
            const float pullA = std::atan2(b.y - playerY, b.x - playerX);
            playerX += std::cos(pullA) * 120 * k;
            playerY += std::sin(pullA) * 120 * k;
            at(.4f, DL_RADIAL, 0, 0, 20);
            break;
        }
        case 19:  // 'chaos': swaps the pattern for 200ms, which no attack can read in time -> only the faster next shot survives
            b.shot = .01f;
            break;
        default: break;
    }
}

// ------------------------------------------------------------------ one attack (bossExecuteAttack)
void Game::bossAttack() {
    Boss& b = boss;
    b.attackMotion = 8;
    const int ph = b.phase;
    const float aggr = b.aggression;
    auto at = [&](float t, int kind, float a = 0, float bb = 0, int n = 0) { b.delayed.push_back({t, kind, a, bb, n}); };
    switch (b.pat) {
        case P_RADIAL: bossRadial(ph == 3 ? 16 : ph == 2 ? 12 : 8); b.shot = 1.9f / aggr; break;
        case P_AIMED3: bossPredictive(ph == 3 ? 7 : ph == 2 ? 5 : 3, .15f); b.shot = 1.7f / aggr; break;
        case P_SPIRAL: {
            b.shot = .12f / aggr;
            b.spiral += .4f;
            const int arms = ph == 3 ? 3 : 2;
            for (int i = 0; i < arms; i++) bossShoot(b.spiral + (i * kTau / arms), 250);
            break;
        }
        case P_SHOTGUN: {
            const int count = ph == 3 ? 10 : ph == 2 ? 8 : 6;
            const float base = std::atan2(playerY - b.y, playerX - b.x);
            for (int i = 0; i < count; i++) bossShoot(base + rnd(-.6f, .6f), 320);
            b.shot = 2.4f / aggr;
            break;
        }
        case P_CROSS: {
            const float base = std::atan2(playerY - b.y, playerX - b.x);
            for (int i = 0; i < 4; i++) bossShoot(base + i * kPiB / 2, 320);
            bossRadial((ph == 3 ? 12 : ph == 2 ? 8 : 4) + 4);
            bossPredictive(ph == 3 ? 7 : ph == 2 ? 5 : 3, .14f);
            b.shot = 1.5f / aggr;
            break;
        }
        case P_RING: bossRadial(ph == 3 ? 26 : ph == 2 ? 22 : 18); b.shot = 2.8f / aggr; break;
        case P_RADIAL12: bossRadial(12); at(.3f, DL_RADIAL, 0, 0, 12); b.shot = 1.6f / aggr; break;
        case P_HOMING: bossHoming(ph == 3 ? 12 : ph == 2 ? 9 : 6); bossRadial(ph == 3 ? 16 : 10); b.shot = 1.5f / aggr; break;
        case P_AIMED5: bossPredictive(ph == 3 ? 9 : ph == 2 ? 7 : 5, .1f); b.shot = 1.5f / aggr; break;
        case P_MINIONS:  // no ordinary enemies with the boss: the guards only
            bossRadial(ph == 3 ? 20 : ph == 2 ? 16 : 12);
            bossPredictive(ph == 3 ? 7 : 5, .12f);
            b.shot = 2.4f / aggr;
            break;
        case P_TELEPORT: {
            const float k = 2.0f / height, ta = rnd(0, kTau), tr = rnd(200, 280) * k;
            emit(EvType::Teleport, b.x, b.y, b.r * k, 1, 1, 1);
            b.x = playerX + std::cos(ta) * tr;
            b.y = playerY + std::sin(ta) * tr;
            emit(EvType::Teleport, b.x, b.y, b.r * k, 1, .4f, .9f);
            b.postTeleport = 1.2f;
            for (int i = 0; i < (ph == 3 ? 3 : 2); i++) at(.5f + i * .45f, DL_TELE_VOLLEY, 0, 0, ph);
            b.shot = 2.5f / aggr;
            break;
        }
        case P_FINAL:  // switches the pattern for 50ms, which no attack can read in time -> only the cooldown
            b.shot = 1.2f / aggr;
            break;
        case P_BURST_RAPID: {
            const int count = ph == 3 ? 8 : ph == 2 ? 6 : 4;
            for (int i = 0; i < 3; i++) at(i * .15f, DL_BURST_AIM, 0, 0, count);
            b.shot = 2.6f / aggr;
            break;
        }
        case P_PINWHEEL: {
            const int arms = ph == 3 ? 5 : 4;
            b.spiral += .7f;
            for (int i = 0; i < arms; i++) bossShoot(b.spiral + (i * kTau / arms), 330);
            b.shot = .4f / aggr;
            break;
        }
        case P_WALL: {  // wall with a guaranteed gap (4 shots removed ~ 0.6 rad) at a random place
            const int count = ph == 3 ? 20 : ph == 2 ? 16 : 12;
            const int gapAt = 2 + (int)std::floor(rnd(0, 1) * (count - 4));
            for (int i = 0; i < count; i++) {
                if (i >= gapAt && i < gapAt + 4) continue;
                bossShoot(b.angle + (i - (count - 1) / 2.0f) * .15f, 260);
            }
            b.shot = 2.0f / aggr;
            break;
        }
        case P_SPIRAL_IN: {
            b.spiral -= .5f;
            const int arms = ph == 3 ? 4 : 3;
            for (int i = 0; i < arms; i++) bossShoot(b.spiral + (i * kTau / arms) + kPiB, 280);
            b.shot = .15f / aggr;
            break;
        }
        case P_SHOCKWAVE: {
            const int count = ph == 3 ? 24 : ph == 2 ? 20 : 16;
            const float spd = ph == 3 ? 280 : ph == 2 ? 260 : 240;
            for (int i = 0; i < count; i++) bossShoot((kTau / count) * i, spd);
            b.shot = 3.2f / aggr;
            break;
        }
        case P_LASER_LINES: {
            const float base = std::atan2(playerY - b.y, playerX - b.x);
            for (int i = 0; i < 4; i++)
                for (int j = 0; j < 6; j++) at(j * .04f, DL_LASER, base + i * (kPiB / 2) + .12f, 400);
            b.shot = 2.8f / aggr;
            break;
        }
        case P_TWIN_SPIRAL: {
            b.spiral += .35f;
            for (int i = 0; i < 2; i++) { bossShoot(b.spiral + i * kPiB, 260); bossShoot(b.spiral + i * kPiB + .5f, 260); }
            b.shot = .15f / aggr;
            break;
        }
        default: break;
    }
}

// ------------------------------------------------------------------ elite guards
void Game::bossSpawnGuards() {
    if (!boss.active) return;
    const float k = 2.0f / height;
    static const int types[3] = {COMMANDER, ELITE, TANK};
    const float base = rnd(0, kTau);
    for (int i = 0; i < 10; i++) {  // two rings around the boss: 6 inner + 4 outer
        const EnemyDef& d = kEnemyDefs[types[i % 3]];
        const bool inner = i < 6;
        const int ringN = inner ? 6 : 4, ringI = inner ? i : i - 6;
        const float orbit = inner ? 150.0f : 230.0f;
        const float ang = base + (kTau / ringN) * ringI + (inner ? 0 : kPiB / ringN);
        Enemy g{};
        g.type = types[i % 3];
        g.x = boss.x + std::cos(ang) * orbit * k;
        g.y = boss.y + std::sin(ang) * orbit * k;
        g.r = d.r * .85f;
        g.hp = g.maxHp = std::min((d.hp + wave * d.hpW) * 3.0f * .5f, boss.maxHp * .08f);  // owner: guards were tougher than the boss itself
        g.speed = d.speed * 1.1f;
        g.touch = d.touch * 3.0f;
        g.bullet = d.bullet * 3.0f;
        g.shot = rnd(.5f, 2.0f);
        g.phase = rnd(0, kTau);
        g.uid = nextUid_++;
        g.guard = true;
        g.guardIndex = i;
        g.orbitActive = true;
        g.orbitAngle = ang;
        g.orbitRadius = orbit;
        g.orbitSpeed = (inner ? .5f : -.4f) + rnd(0, .1f);
        enemies.push_back(g);
    }
}

void Game::updateGuard(Enemy& g, float dt) {
    guardMove(g, dt);
    aiGuard(g, dt);  // enemyAI.js wrapGuards
    if (g.type == TANK && g.hp > 0 && dt > 0) guardCannon(g, dt);  // tankCannon.js wrapGuard
}

void Game::guardMove(Enemy& g, float dt) {
    const float k = 2.0f / height;
    if (!boss.active || boss.hp <= 0) g.orbitActive = false;
    const float dx = playerX - g.x, dy = playerY - g.y, d = std::max(.0001f, std::hypot(dx, dy));
    if (d < (g.r + 16 + 15) * k && !(dashT > 0 || dashGrace > 0)) {  // melee range: hit, never move (owner: not during the dash)
        if (g.touchCd <= 0) {
            ai.touchHit = true;
            hurtPlayer(g.touch);
            g.touchCd = .6f;
            hitTimer = .12f;
            emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
        }
        return;
    }
    if (g.orbitActive && boss.active && boss.hp > 0) {
        g.orbitAngle += dt * g.orbitSpeed;
        const float tx = boss.x + std::cos(g.orbitAngle) * g.orbitRadius * k, ty = boss.y + std::sin(g.orbitAngle) * g.orbitRadius * k;
        const float tdx = tx - g.x, tdy = ty - g.y, td = std::hypot(tdx, tdy);
        if (td > 3 * k) {
            const float ms = g.speed * 1.5f * k;
            g.x += tdx / td * ms * dt;
            g.y += tdy / td * ms * dt;
        }
        if (d < 250 * k) g.orbitActive = false;
    } else {
        if (d > 30 * k) { g.x += dx / d * g.speed * k * dt; g.y += dy / d * g.speed * k * dt; }
        if (boss.active && boss.hp > 0 && d > 400 * k) g.orbitActive = true;
    }
}

// ------------------------------------------------------------------ per-frame update (bossUpdate / bossUpdateMovement)
void Game::updateBoss(float dt) {
    if (boss.active) { bossRumbleT -= dt; if (bossRumbleT <= 0) { bossRumbleT = boss.phase >= 2 ? .75f : 1.05f; emit(EvType::Cue, boss.x, boss.y, 0, 1, 1, 1, CUE_BOSS_RUMBLE); } }
    boss.phaseFlash = std::max(0.0f, boss.phaseFlash - dt);
    aiTick(dt);  // enemyAI.js: player reader + hit detection (runs from bulletsUpdate in the original)
    for (float& t : sandstorm) t -= dt;  // sandstorm special: the 0.6x speed ends after 2 s even if the boss is gone
    sandstorm.erase(std::remove_if(sandstorm.begin(), sandstorm.end(), [](float t) { return t <= 0; }), sandstorm.end());
    // homing boss shots keep steering after the boss is gone: na = cur + diff * homing * dt * 3
    for (auto& b : bullets) {
        if (b.homing <= 0 || !b.enemy || b.life <= 0) continue;
        const float cur = std::atan2(b.vy, b.vx), want = std::atan2(playerY - b.y, playerX - b.x);
        const float diff = std::atan2(std::sin(want - cur), std::cos(want - cur));
        const float na = cur + diff * b.homing * dt * 3, sp = std::hypot(b.vx, b.vy);
        b.vx = std::cos(na) * sp;
        b.vy = std::sin(na) * sp;
    }
    if (!boss.active) return;

    // setTimeout replacements run on the wall clock, so they also tick while the boss is frozen
    if (!boss.delayed.empty()) {
        std::vector<Boss::Delayed> due, rest;
        for (auto& d : boss.delayed) { Boss::Delayed n = d; n.t -= dt; (n.t <= 0 ? due : rest).push_back(n); }
        boss.delayed.swap(rest);
        for (auto& d : due) bossRunDelayed(d);
    }
    if (boss.frozen > 0) { boss.frozen -= dt; return; }

    const float k = 2.0f / height;
    if (!boss.ready) {  // boss created by another path (story levels): same machine, defaults from its id
        boss.ready = true;
        boss.pat = kBossDefs[boss.id % 20].pat;
        boss.bulletDmg = kBossDefs[boss.id % 20].bulletDmg;
        boss.rank = boss.id + 1;
        boss.specialT = std::max(3.8f, 6.2f - boss.rank * .1f);
        boss.entrance = 2.5f;
        boss.prevPX = playerX;
        boss.prevPY = playerY;
    }
    struct AiScope {
        Game& g; float dt; AiBossCtx c;
        AiScope(Game& g_, float dt_) : g(g_), dt(dt_), c(g_.aiBossPre(dt_)) {}
        ~AiScope() { g.aiBossPost(c, dt); }
    } aiScope(*this, dt);  // enemyAI.js wrapBoss: picks the pattern before, retargets/steers/sidesteps after
    if (boss.story) { updateStoryBoss(dt); return; }  // storyBossUpdate replaces bossUpdate for chapter bosses
    boss.clock += dt;
    if (dt > 0) { boss.pvx = (playerX - boss.prevPX) / dt; boss.pvy = (playerY - boss.prevPY) / dt; }
    boss.prevPX = playerX;
    boss.prevPY = playerY;

    const float dx = playerX - boss.x, dy = playerY - boss.y;
    const float d = std::max(.001f, std::hypot(dx, dy)), a = std::atan2(dy, dx), dpx = d / k;
    boss.angle = a;
    boss.touchCd = std::max(0.0f, boss.touchCd - dt);
    if (dpx < boss.r + 16 && boss.touchCd <= 0 && !(dashT > 0 || dashGrace > 0)) {  // touching the boss (owner: the dash passes through)
        ai.touchHit = true;
        hurtPlayer(boss.touchDmg);
        boss.touchCd = .6f;
        hitTimer = .15f;
        emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
    }

    if (boss.postTeleport > 0) {  // just blinked: back off for a moment, no attacks
        boss.postTeleport -= dt;
        boss.telegraph = 0;
        if (dpx < 250) { boss.x -= std::cos(a) * boss.speed * .4f * k * dt; boss.y -= std::sin(a) * boss.speed * .4f * k * dt; }
        if (boss.postTeleport <= 0) boss.shot = .8f;
        return;
    }
    if (boss.entrance > 0) {  // entrance: no movement, no attacks
        boss.entrance -= dt;
        return;
    }

    const float hpRatio = boss.hp / boss.maxHp;
    const int newPhase = hpRatio > .66f ? 1 : (hpRatio > .33f ? 2 : 3);
    if (newPhase > boss.phase) {
        boss.phase = newPhase;
        playCue(CUE_BOSS_PHASE);
        boss.phaseFlash = .8f;  // phaseFlashUntil = now + 800
        boss.aggression = 1 + (newPhase - 1) * .5f;
    }

    if (boss.telegraph > 0) {  // wind-up before an attack
        boss.telegraph -= dt;
        boss.attackMotion = std::sin(boss.clock * 25.0f) * 3;
        if (boss.telegraph <= 0) bossAttack();
        return;
    }

    boss.specialT -= dt;
    if (boss.specialT <= 0) {
        boss.specialT = (5 + rnd(0, 3)) / boss.aggression;
        bossSpecial();
    }

    if (boss.chargeActive) {  // boss 1's dash at where the player was
        const float ta = std::atan2(boss.chargeY - boss.y, boss.chargeX - boss.x);
        boss.x += std::cos(ta) * boss.speed * 6 * k * dt;
        boss.y += std::sin(ta) * boss.speed * 6 * k * dt;
        boss.chargeT -= dt;
        if (boss.chargeT <= 0) boss.chargeActive = false;
        return;
    }

    // movement
    const float chase = boss.speed * boss.aggression * k;
    if (hpRatio < .3f && dpx < 200) {  // nearly dead: retreat
        boss.x -= std::cos(a) * chase * 1.3f * dt;
        boss.y -= std::sin(a) * chase * 1.3f * dt;
        return;
    }
    boss.strafeT -= dt;
    if (boss.strafeT <= 0) {
        boss.strafeT = 1.5f + rnd(0, 1.5f);
        boss.strafeDir = rnd(0, 1) < .5f ? 1 : -1;
    }
    const float ideal = 240, diff = dpx - ideal;
    if (std::fabs(diff) > 40) {
        if (dpx > ideal + 40) { boss.x += std::cos(a) * chase * dt; boss.y += std::sin(a) * chase * dt; }
        else if (dpx < ideal - 40) { boss.x -= std::cos(a) * chase * .7f * dt; boss.y -= std::sin(a) * chase * .7f * dt; }
    }
    const float perp = a + kPiB / 2, strafe = chase * .6f;
    boss.x += std::cos(perp) * boss.strafeDir * strafe * dt;
    boss.y += std::sin(perp) * boss.strafeDir * strafe * dt;
    if (boss.attackMotion > 0) {  // lunge after a shot
        boss.x += std::cos(a) * boss.attackMotion * dt * 20 * k;
        boss.y += std::sin(a) * boss.attackMotion * dt * 20 * k;
        boss.attackMotion *= .85f;
        if (boss.attackMotion < .1f) boss.attackMotion = 0;
    }

    boss.shot -= dt;
    if (boss.shot <= 0 && boss.telegraph <= 0) boss.telegraph = .35f;
}

}  // namespace neon
