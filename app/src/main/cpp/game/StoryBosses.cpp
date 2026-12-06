// Part C7: js/entities/storyBoss.js (+ storySpawnBoss of story.js) — the 20 chapter bosses of story mode.
// Own state machine (not boss.js): phases at 66%/33%, a special every 5-8 s, one attack pattern, chase distance 220-280 px.
// Positions are world units (px * k); distances/speeds below are the JS values in px. setTimeout -> Boss::delayed (DS_* kinds).
// Not ported (no consumer in the original): state.timeSlowUntil (time_slow) and state._empUntil (emp_blast) are written but never read in JS.
// UI only (toasts, particles, camera shake, sfx) is not ported; the events that matter for visuals are emitted.
#include "Game.h"
#include "GameInternal.h"
#include "StoryBoss.h"

namespace neon {

namespace {
constexpr float kTauB = 2 * 3.14159265358979f, kPiB = 3.14159265358979f;
}

// STORY_BOSSES (id, color, shape, pattern, special = index, hpMult, speed, bulletDmg)
const StoryBossDef kStoryBosses[20] = {
    {"guardian1", 0x7dd3a0, "octagon", P_RADIAL, 1.0f, 75, 22},          {"sandking", 0xffd166, "pyramid", P_BURST_RAPID, 1.15f, 70, 24},
    {"forestlord", 0x4dffb8, "tree", P_PINWHEEL, 1.3f, 65, 26},         {"icedragon", 0xa0d8ff, "dragon", P_WALL, 1.5f, 80, 28},
    {"toxinbeast", 0x7dffb0, "beast", P_SPIRAL_IN, 1.7f, 75, 30},       {"crystalgiant", 0xc77dff, "crystal", P_CROSS, 1.9f, 70, 32},
    {"cityghost", 0xa0a0a0, "wraith", P_TELEPORT, 2.1f, 85, 34},        {"volcanolord", 0xff5c33, "volcano", P_SHOCKWAVE, 2.3f, 70, 36},
    {"ruinguardian", 0xffd166, "pillar", P_HOMING, 2.5f, 75, 38},       {"earthcolossus", 0xc77d4d, "colossus", P_LASER_LINES, 2.8f, 65, 40},
    {"shadowking", 0x6600cc, "crown", P_MINIONS, 3.0f, 80, 42},         {"abysslord", 0x0066ff, "wave", P_TWIN_SPIRAL, 3.3f, 75, 44},
    {"starsovereign", 0x8800ff, "star_big", P_PINWHEEL, 3.6f, 85, 46},  {"neonlord", 0x52f7ff, "circuit", P_SHOCKWAVE, 3.9f, 90, 48},
    {"ghostmaster", 0xe0e0ff, "skull", P_TELEPORT, 4.2f, 85, 50},       {"dimensionwalker", 0xff00ff, "portal", P_BURST_RAPID, 4.5f, 90, 52},
    {"theagent", 0x00ff00, "binary", P_WALL, 4.9f, 95, 55},             {"demonlord", 0xff0000, "demon", P_LASER_LINES, 5.3f, 90, 58},
    {"voidboundary", 0x000000, "void", P_TWIN_SPIRAL, 5.8f, 85, 62},    {"heartofrift", 0xffffff, "heart", P_FINAL, 7.0f, 100, 68}};

// storySpawnBoss: hp = storyGetBossHp(level) * ng.hp, speed = def.speed * ng.speed, damage = storyGetBossDmg(level) (no ng damage)
void Game::spawnStoryBoss(int level) {
    const int idx = std::min(level / 10 - 1, 19);
    seenStoryBosses |= 1ull << std::max(0, idx);
    const StoryBossDef& def = kStoryBosses[std::max(0, idx)];
    const int chapter = (level + 9) / 10;
    const float chapterMult = 1 + (chapter - 1) * 0.15f;
    const float hpBase = std::floor((7500.0f + (chapter - 1) * 6000.0f) * def.hpMult * chapterMult);
    const float dmg = std::floor((20.0f + (chapter - 1) * 4.0f) * (def.bulletDmg / 22.0f));
    const float ngHp = ngPlus > 0 ? 2.0f : 1.0f, ngSpeed = ngPlus > 0 ? 1.15f : 1.0f;  // getNGPlusMultipliers
    const float a = rnd(0, 2 * kPiB), reach = std::max(width, height) * 0.55f * 2.0f / height;
    boss = Boss{};
    boss.active = true;
    boss.story = true;
    boss.ready = true;
    boss.id = std::max(0, idx);
    boss.x = playerX + std::cos(a) * reach;
    boss.y = playerY + std::sin(a) * reach;
    boss.r = 60;
    boss.hp = boss.maxHp = hpBase * ngHp;
    boss.speed = def.speed * ngSpeed;
    boss.shot = 2;
    boss.pat = def.pat;
    boss.touchDmg = std::floor(dmg * 0.4f);  // set by the original but never used: story bosses do no contact damage
    boss.bulletDmg = std::floor(dmg);
    boss.phase = 1;
    boss.specialT = 4;
    boss.teleT = 4;
    boss.delayed.push_back({0.8f, DL_GUARDS, 0, 0, 0});  // setTimeout(bossSpawnEliteGuards, 800)
}

// ---- shooting helpers (storyBossShoot / Radial / Aimed / Shotgun / Cross / Homing)
void Game::storyBossShoot(float angle, float speedPx) {
    const float k = 2.0f / height;
    const float spdMul = 1 + (boss.phase - 1) * 0.2f, dmg = (boss.bulletDmg > 0 ? boss.bulletDmg : 15.0f) * (1 + (boss.phase - 1) * 0.3f);
    const float v = std::min(speedPx * spdMul, 400.0f) * k;
    bullets.push_back({boss.x + std::cos(angle) * boss.r * 0.7f * k, boss.y + std::sin(angle) * boss.r * 0.7f * k, std::cos(angle) * v, std::sin(angle) * v,
                       3.5f, 7.0f, dmg, true, KIND_BOSS});
    playCue(CUE_BOSS_SHOOT);
}
void Game::storyBossRadial(int count) {
    for (int i = 0; i < count; i++) storyBossShoot(kTauB / count * i + boss.angle * 0.3f, 260);
}
void Game::storyBossAimed(int count, float spread) {
    count = std::min(count, 5);
    spread = std::max(spread, 0.2f);  // gaps you can pass through
    const float baseA = std::atan2(playerY - boss.y, playerX - boss.x);
    for (int i = 0; i < count; i++) storyBossShoot(baseA + (i - (count - 1) / 2.0f) * spread, 340);
}
void Game::storyBossShotgun(int count, float spread) {
    const float baseA = std::atan2(playerY - boss.y, playerX - boss.x);
    for (int i = 0; i < count; i++) storyBossShoot(baseA + (rnd(0, 1) - 0.5f) * spread * 2, 320);
}
void Game::storyBossCross() {
    const float baseA = std::atan2(playerY - boss.y, playerX - boss.x);
    for (float off : {0.0f, kPiB / 2, kPiB, 3 * kPiB / 2}) storyBossShoot(baseA + off, 320);
}
void Game::storyBossHoming(int count) {
    const float k = 2.0f / height, baseA = std::atan2(playerY - boss.y, playerX - boss.x);
    for (int i = 0; i < count; i++) {
        const float aa = baseA + (rnd(0, 1) - 0.5f) * 0.8f, v = 220 * k;
        Bullet b{boss.x + std::cos(aa) * boss.r * 0.7f * k, boss.y + std::sin(aa) * boss.r * 0.7f * k, std::cos(aa) * v, std::sin(aa) * v,
                 4.5f, 8.0f, (boss.bulletDmg > 0 ? boss.bulletDmg : 15.0f) * 1.2f, true, KIND_BOSS};
        b.homing = 0.5f;
        bullets.push_back(b);
    }
}

// the delayed closures of storyBoss.js (all start with `if (e.hp > 0)` except the pattern/speed restores)
void Game::storyRunDelayed(const Boss::Delayed& d) {
    const float k = 2.0f / height;
    switch (d.kind) {
        case DS_RADIAL: storyBossRadial(d.n); break;
        case DS_AIMED: storyBossAimed(d.n, d.a); break;
        case DS_SHOOT: storyBossShoot(d.a, d.b); break;
        case DS_LASER: if (boss.postTeleport <= 0) storyBossShoot(d.a, 400); break;
        case DS_BURST: if (boss.postTeleport <= 0) storyBossAimed(d.n, 0.12f); break;
        case DS_TELE_VOLLEY: storyBossAimed(boss.phase == 3 ? 9 : 7, 0.11f); storyBossRadial(boss.phase == 3 ? 24 : 16); break;
        case DS_ERUPT: explode(boss.x + (rnd(0, 1) - 0.5f) * 400 * k, boss.y + (rnd(0, 1) - 0.5f) * 400 * k, 180, 35); break;  // bulletExplode
        case DS_DIM_SHIFT: {
            const float ta = rnd(0, 1) * kTauB, tr = (200 + rnd(0, 1) * 100) * k;
            boss.x = playerX + std::cos(ta) * tr;
            boss.y = playerY + std::sin(ta) * tr;
            boss.postTeleport = 2.0f;
            emit(EvType::Teleport, boss.x, boss.y, boss.r, 1, 0, 1);
            break;
        }
        case DS_INFERNO: for (int i = 0; i < 8; i++) storyBossShoot(rnd(0, 1) * kTauB, 260); break;
        case DS_PAT: boss.pat = (int)d.a; break;  // restores run even... (guarded by hp>0 in bossRunDelayed)
        default: break;
    }
}

// storyBossSpecialAttack: one special per boss (index = special id)
void Game::storyBossSpecial() {
    const float k = 2.0f / height;
    auto at = [&](float t, int kind, float a = 0, float b = 0, int n = 0) { boss.delayed.push_back({t, kind, a, b, n}); };
    emit(EvType::Explosion, boss.x, boss.y, boss.r * 1.4f, 1, 1, 1, 0, EV_SILENT);
    playCue(CUE_BOSS_PHASE);
    switch (boss.id) {
        case 0: storyBossRadial(16); at(0.4f, DS_RADIAL, 0, 0, 16); break;                                  // shield_burst
        case 1:                                                                                              // sandstorm
            for (int i = 0; i < 20; i++) storyBossShoot(kTauB / 20 * i + rnd(0, 1) * 0.3f, 220);
            sandstorm.push_back(2.0f);
            break;
        case 2: storyBossRadial(12); invuln = 0.5f; break;                                                   // root_snare
        case 3: {                                                                                            // freeze_breath
            const float baseA = std::atan2(playerY - boss.y, playerX - boss.x);
            for (int i = -3; i <= 3; i++) storyBossShoot(baseA + i * 0.15f, 300);
            break;
        }
        case 4: for (int i = 0; i < 24; i++) storyBossShoot(kTauB / 24 * i, 240); break;                    // poison_cloud
        case 5: for (int i = 0; i < 18; i++) storyBossShoot(kTauB / 18 * i + rnd(0, 1) * 0.2f, 380); break;  // crystal_shards
        case 6: {                                                                                            // phantom_clone
            const float ta = rnd(0, 1) * kTauB;
            boss.x = playerX + std::cos(ta) * 250 * k;
            boss.y = playerY + std::sin(ta) * 250 * k;
            boss.postTeleport = 2.0f;
            break;
        }
        case 7: for (int i = 0; i < 3; i++) at(i * 0.4f, DS_ERUPT); break;                                   // eruption
        case 8: storyBossRadial(16); break;                                                                  // time_slow (the slow itself has no consumer)
        case 9: {                                                                                            // quake
            storyBossRadial(20);
            const float pa = std::atan2(playerY - boss.y, playerX - boss.x);
            playerX += std::cos(pa) * 60 * k;
            playerY += std::sin(pa) * 60 * k;
            break;
        }
        case 10: break;                                                                                      // darkness: no regular enemies with the boss
        case 11: for (int i = 0; i < 30; i++) storyBossShoot(kTauB / 30 * i, 280); break;                   // tidal_wave
        case 12: {                                                                                           // gravity_pull
            const float pa = std::atan2(boss.y - playerY, boss.x - playerX);
            const float pd = std::min(150.0f, std::hypot(boss.x - playerX, boss.y - playerY) / k);
            playerX += std::cos(pa) * pd * 0.6f * k;
            playerY += std::sin(pa) * pd * 0.6f * k;
            at(0.4f, DS_RADIAL, 0, 0, 18);
            break;
        }
        case 13: storyBossRadial(20); break;                                                                 // emp_blast (the EMP flag has no consumer)
        case 14:                                                                                             // soul_drain
            playerHp = std::max(1.0f, playerHp - 15);
            boss.hp = std::min(boss.maxHp, boss.hp + 30);
            break;
        case 15: for (int i = 0; i < 3; i++) at(i * 0.3f, DS_DIM_SHIFT); break;                              // dimension_shift
        case 16: storyBossRadial(12); invuln = 0.8f; break;                                                  // code_lock
        case 17: for (int i = 0; i < 3; i++) at(i * 0.2f, DS_INFERNO); break;                                // inferno
        case 18: {                                                                                           // black_hole
            const float pa = std::atan2(boss.y - playerY, boss.x - playerX);
            playerX += std::cos(pa) * 120 * k;
            playerY += std::sin(pa) * 120 * k;
            at(0.5f, DS_RADIAL, 0, 0, 24);
            break;
        }
        case 19: {                                                                                           // reality_break
            static const int options[8] = {P_RADIAL, P_AIMED3, P_CROSS, P_SPIRAL, P_HOMING, P_RING, P_PINWHEEL, P_SHOCKWAVE};
            const int old = boss.pat;
            boss.pat = options[(int)rnd(0, 8) % 8];
            boss.shot = 0.01f;
            at(0.2f, DS_PAT, (float)old);
            break;
        }
        default: break;
    }
}

// storyBossUpdate
void Game::updateStoryBoss(float dt) {
    Boss& e = boss;
    const float k = 2.0f / height;
    const float dx = playerX - e.x, dy = playerY - e.y;
    const float dpx = std::hypot(dx, dy) / k, a = std::atan2(dy, dx);
    e.angle = a;

    if (e.postTeleport > 0) {  // just teleported: telegraph cancelled, backs off slowly
        e.postTeleport -= dt;
        if (e.telegraph > 0) e.telegraph = 0;
        if (dpx < 250) { e.x -= std::cos(a) * e.speed * 0.4f * k * dt; e.y -= std::sin(a) * e.speed * 0.4f * k * dt; }
        if (e.postTeleport <= 0) e.shot = 0.8f;
        return;
    }

    const float hpRatio = e.hp / e.maxHp;
    const int newPhase = hpRatio > 0.66f ? 1 : (hpRatio > 0.33f ? 2 : 3);
    if (newPhase > e.phase) {
        e.phase = newPhase;
        e.phaseFlash = .8f;
        emit(EvType::Explosion, e.x, e.y, e.r * 2, 1, 1, 1, 0, EV_SILENT);
        playCue(CUE_BOSS_PHASE);
    }

    e.specialT -= dt;
    if (e.specialT <= 0) {
        e.specialT = (5 + rnd(0, 1) * 3) / (e.phase == 3 ? 1.5f : 1.0f);
        storyBossSpecial();
    }

    const float chaseSpeed = e.speed * (1 + (e.phase - 1) * 0.25f) * k;
    if (dpx > 280) { e.x += std::cos(a) * chaseSpeed * dt; e.y += std::sin(a) * chaseSpeed * dt; }
    else if (dpx < 220) { e.x -= std::cos(a) * chaseSpeed * 0.6f * dt; e.y -= std::sin(a) * chaseSpeed * 0.6f * dt; }

    e.shot -= dt;
    const int ph = e.phase;
    auto at = [&](float t, int kind, float aa = 0, float bb = 0, int n = 0) { e.delayed.push_back({t, kind, aa, bb, n}); };
    switch (e.pat) {
        case P_RADIAL: if (e.shot <= 0) { e.shot = 1.9f; storyBossRadial(ph == 3 ? 16 : (ph == 2 ? 12 : 8)); } break;
        case P_AIMED3: if (e.shot <= 0) { e.shot = 1.7f; storyBossAimed(ph == 3 ? 7 : (ph == 2 ? 5 : 3), 0.15f); } break;
        case P_SPIRAL:
            if (e.shot <= 0) {
                e.shot = 0.12f;
                e.spiral += 0.4f;
                const int arms = ph == 3 ? 3 : 2;
                for (int i = 0; i < arms; i++) storyBossShoot(e.spiral + i * kTauB / arms, 250);
            }
            break;
        case P_SHOTGUN: if (e.shot <= 0) { e.shot = 2.4f; storyBossShotgun(ph == 3 ? 10 : (ph == 2 ? 8 : 6), 0.6f); } break;
        case P_CROSS:
            if (e.shot <= 0) {
                e.shot = 1.5f;
                storyBossCross();
                const int ex = ph == 3 ? 12 : (ph == 2 ? 8 : 4);
                storyBossRadial(ex + 4);
                storyBossAimed(ph == 3 ? 7 : (ph == 2 ? 5 : 3), 0.14f);
            }
            break;
        case P_RING: if (e.shot <= 0) { e.shot = 2.8f; storyBossRadial(ph == 3 ? 26 : (ph == 2 ? 22 : 18)); } break;
        case P_RADIAL12: if (e.shot <= 0) { e.shot = 1.6f; storyBossRadial(12); at(0.3f, DS_RADIAL, 0, 0, 12); } break;
        case P_HOMING: if (e.shot <= 0) { e.shot = 1.5f; storyBossHoming(ph == 3 ? 12 : (ph == 2 ? 9 : 6)); storyBossRadial(ph == 3 ? 16 : 10); } break;
        case P_AIMED5: if (e.shot <= 0) { e.shot = 1.5f; storyBossAimed(ph == 3 ? 9 : (ph == 2 ? 7 : 5), 0.1f); } break;
        case P_MINIONS: if (e.shot <= 0) { e.shot = 2.4f; storyBossRadial(ph == 3 ? 20 : (ph == 2 ? 16 : 12)); storyBossAimed(ph == 3 ? 7 : 5, 0.12f); } break;
        case P_TELEPORT:
            e.teleT = (e.teleT != 0 ? e.teleT : 4.0f) - dt;
            if (e.teleT <= 0) {
                e.teleT = ph == 3 ? 2.5f : (ph == 2 ? 3.5f : 4.5f);
                emit(EvType::Teleport, e.x, e.y, e.r, 1, 1, 1);
                const float ta = rnd(0, 1) * kTauB, tr = (220 + rnd(0, 1) * 100) * k;
                e.x = playerX + std::cos(ta) * tr;
                e.y = playerY + std::sin(ta) * tr;
                emit(EvType::Teleport, e.x, e.y, e.r, 1, 1, 1);
                e.postTeleport = 1.2f;
                const int tb = ph == 3 ? 3 : 2;
                for (int i = 0; i < tb; i++) at(0.5f + i * 0.45f, DS_TELE_VOLLEY);
            }
            break;
        case P_FINAL:
            if (e.shot <= 0) {
                e.shot = 1.2f;
                static const int patterns[5] = {P_RADIAL, P_AIMED3, P_CROSS, P_SPIRAL, P_HOMING};
                const int old = e.pat;
                e.pat = patterns[(int)rnd(0, 5) % 5];
                e.shot = 0.01f;
                at(0.05f, DS_PAT, (float)old);
            }
            break;
        case P_BURST_RAPID:
            if (e.shot <= 0) {
                e.shot = 2.6f;
                const int count = ph == 3 ? 8 : (ph == 2 ? 6 : 4);
                for (int i = 0; i < 3; i++) at(i * 0.15f, DS_BURST, 0, 0, count);
            }
            break;
        case P_PINWHEEL:
            if (e.shot <= 0) {
                e.shot = 0.4f;
                const int arms = ph == 3 ? 5 : 4;
                e.spiral += 0.7f;
                for (int i = 0; i < arms; i++) storyBossShoot(e.spiral + i * kTauB / arms, 330);
            }
            break;
        case P_WALL:
            if (e.shot <= 0) {
                e.shot = 2.0f;
                const int count = ph == 3 ? 20 : (ph == 2 ? 16 : 12);  // wall with a guaranteed gap of 4 missing bullets
                const int gapAt = 2 + (int)std::floor(rnd(0, 1) * (count - 4));
                for (int i = 0; i < count; i++) {
                    if (i >= gapAt && i < gapAt + 4) continue;
                    storyBossShoot(e.angle + (i - (count - 1) / 2.0f) * 0.15f, 260);
                }
            }
            break;
        case P_SPIRAL_IN:
            if (e.shot <= 0) {
                e.shot = 0.15f;
                e.spiral -= 0.5f;
                const int arms = ph == 3 ? 4 : 3;
                for (int i = 0; i < arms; i++) storyBossShoot(e.spiral + i * kTauB / arms + kPiB, 300);
            }
            break;
        case P_SHOCKWAVE:
            if (e.shot <= 0) {
                e.shot = 3.2f;
                const int count = ph == 3 ? 24 : (ph == 2 ? 20 : 16);
                const float spd = ph == 3 ? 280.0f : (ph == 2 ? 260.0f : 240.0f);
                for (int i = 0; i < count; i++) storyBossShoot(kTauB / count * i, spd);
            }
            break;
        case P_LASER_LINES:
            if (e.shot <= 0) {
                e.shot = 2.8f;
                const float baseA = std::atan2(playerY - e.y, playerX - e.x);
                for (int i = 0; i < 4; i++)
                    for (int j = 0; j < 6; j++) at(j * 0.04f, DS_LASER, baseA + i * (kPiB / 2) + 0.12f);
            }
            break;
        case P_TWIN_SPIRAL:
            if (e.shot <= 0) {
                e.shot = 0.15f;
                e.spiral += 0.35f;
                for (int i = 0; i < 2; i++) {
                    const float aa = e.spiral + i * kPiB;
                    storyBossShoot(aa, 260);
                    storyBossShoot(aa + 0.5f, 260);
                }
            }
            break;
        default: break;
    }
}

}  // namespace neon
