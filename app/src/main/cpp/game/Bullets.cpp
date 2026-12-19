// Game unit: bullets, explosions, bullet-vs-target collisions. Moved verbatim from Game.cpp (A1). Built via #include at the end of Game.cpp.
#include "Game.h"
#include "GameInternal.h"

namespace neon {

void Game::explode(float x, float y, float radiusPx, float damage) {
    const float r = radiusPx * 2.0f / height;
    for (auto& e : enemies) {  // bulletExplode (bullet.js): up to 40% less damage towards the edge
        const float d = std::hypot(e.x - x, e.y - y);
        if (e.hp > 0 && d < r + e.r * 2.0f / height) e.hp -= damage * (1.0f - std::min(1.0f, d / r) * .4f);
    }
    if (boss.active && std::hypot(boss.x - x, boss.y - y) < r + boss.r * 2.0f / height) boss.hp -= damage * .35f;
    emit(EvType::Explosion, x, y, radiusPx, 1.0f, .55f, .2f);
}

// bulletChainFromBullet (bullet.js): jump to the nearest unhit enemy within 200 px, 25% weaker each jump.
void Game::relicChain(const Enemy& first, float damage) {
    const int jumps = rb[RB_CHAINJUMPS] > 0 ? (int)rb[RB_CHAINJUMPS] : 3;
    std::vector<int> hit{first.uid};
    float x = first.x, y = first.y, falloff = 1;
    for (int j = 0; j < jumps; j++) {
        Enemy* next = nullptr;
        float best = 200 * 2.0f / height;
        for (auto& o : enemies) {
            const float d = std::hypot(o.x - x, o.y - y);
            if (o.hp > 0 && d < best && std::find(hit.begin(), hit.end(), o.uid) == hit.end()) { best = d; next = &o; }
        }
        if (!next) break;
        falloff *= .75f;
        next->hp -= damage * .6f * falloff;
        emit(EvType::EnemyHit, next->x, next->y, 8, 1.0f, .9f, .43f);
        hit.push_back(next->uid); x = next->x; y = next->y;
    }
}

void Game::updateBullets(float dt) {
    const int homing = upLevel[UP_HOMING];
    for (auto& b : bullets) {
        if (b.seek && b.enemy && b.life > 0) {  // homing bolt: turn towards the player at a limited rate
            const float sp2 = std::hypot(b.vx, b.vy), cur = std::atan2(b.vy, b.vx);
            float diff = std::atan2(playerY - b.y, playerX - b.x) - cur;
            while (diff > kPi) diff -= 2 * kPi;
            while (diff < -kPi) diff += 2 * kPi;
            const float na = cur + std::clamp(diff, -1.8f * dt, 1.8f * dt);
            b.vx = std::cos(na) * sp2; b.vy = std::sin(na) * sp2;
        }
        if (b.pHoming > 0 && !b.enemy && b.life > 0) {  // bullet.js homingStrength towards the nearest enemy
            int best = -1; float bd = 1e9f;
            for (int i = 0; i < (int)enemies.size(); i++) {
                const float dx = enemies[i].x - b.x, dy = enemies[i].y - b.y, dd = dx * dx + dy * dy;
                if (enemies[i].hp > 0 && dd < bd) { bd = dd; best = i; }
            }
            if (best >= 0) {
                const float speed = std::hypot(b.vx, b.vy), cur = std::atan2(b.vy, b.vx);
                const float na = cur + std::remainder(std::atan2(enemies[best].y - b.y, enemies[best].x - b.x) - cur, 2 * kPi) * b.pHoming * dt * 4;
                b.vx = std::cos(na) * speed; b.vy = std::sin(na) * speed;
            }
        }
        const bool swarm = b.kind == KIND_WEAPON + 8;
        if ((homing > 0 || swarm || rb[RB_HOMING] > 0) && !b.enemy && b.life > 0) {  // steer towards the nearest enemy
            int best = -1;
            float bd = 1e9f;
            if (b.lockUid >= 0) for (int i = 0; i < (int)enemies.size(); i++) if (enemies[i].uid == b.lockUid && enemies[i].hp > 0) { best = i; break; }  // owner: stay on the locked target
            if (best < 0)
                for (int i = 0; i < (int)enemies.size(); i++) {
                    const float dx = enemies[i].x - b.x, dy = enemies[i].y - b.y, dd = dx * dx + dy * dy;
                    if (enemies[i].hp > 0 && dd < bd) { bd = dd; best = i; }
                }
            if (best >= 0) b.lockUid = enemies[best].uid;
            if (best >= 0) {
                const float speed = std::hypot(b.vx, b.vy), cur = std::atan2(b.vy, b.vx);
                const float want = std::atan2(enemies[best].y - b.y, enemies[best].x - b.x);
                const float off = std::remainder(want - cur, 2 * kPi);
                // owner: a bolt that overshot swings round in a wide smooth arc (turn rate grows with the angle to the target) instead of orbiting
                const float maxTurn = homing > 0 || swarm ? (2.0f + (swarm ? 4.0f : (float)homing)) * (1.0f + 1.6f * std::min(1.0f, std::fabs(off) / kPi)) * dt : 0.0f;
                float diff = std::clamp(off, -maxTurn, maxTurn);
                if (rb[RB_HOMING] > 0) diff += (off - diff) * std::min(1.0f, rb[RB_HOMING] * dt * 4);  // relic homing (bullet.js)
                b.vx = std::cos(cur + diff) * speed;
                b.vy = std::sin(cur + diff) * speed;
            }
        }
        if (b.kind == KIND_WEAPON + 2 && !b.enemy && b.life > 0) {  // flame trail: a fire patch every 0.15 s while flying
            b.fireCd -= dt;
            if (b.fireCd <= 0) {
                b.fireCd = .15f;
                if (evolved(2)) spawnFirePatch(b.x, b.y, 90, 3.5f, 15);  // inferno_breath numbers
                else spawnFirePatch(b.x, b.y, 55 * (1 + .12f * weaponUp[2][1]), 1.8f * (1 + .20f * weaponUp[2][0]), 5 * (1 + .20f * weaponUp[2][2]));
            }
        }
        if (!b.enemy && b.spiral != 0 && b.life > 0) {  // corkscrew flight: the heading oscillates around the straight line
            b.sAge += dt;  // owner: integrating cos(life) from a random phase left a constant heading error, so rockets flew off to the side
            const float wob = b.spiral * std::max(0.0f, 1.0f - b.sAge / .35f);  // the wobble dies out so the missile can home in
            const float speed = std::hypot(b.vx, b.vy), na = std::atan2(b.vy, b.vx) + std::cos(b.sAge * 14.0f) * wob * dt;
            b.vx = std::cos(na) * speed; b.vy = std::sin(na) * speed;
        }
        // meta upgrades rocket_guidance (+0.15) / swarm_homing (+0.1) add homing strength: na = cur + diff * strength * dt * 4 (bullet.js)
        if (!b.enemy && b.life > 0 && b.kind == KIND_WEAPON + 5 && b.spiral > 0) {
            // owner: guided missile. It follows its locked target (else the nearest enemy, else the boss) with a turn rate that grows when it
            // overshoots and when it is close, so it can always bring the target into its path and hit it instead of flying past.
            float tx = 0, ty = 0; bool have = false;
            if (b.lockUid >= 0) for (const auto& e : enemies) if (e.uid == b.lockUid && e.hp > 0) { tx = e.x; ty = e.y; have = true; break; }
            if (!have && b.lockUid == -2 && boss.active) { tx = boss.x; ty = boss.y; have = true; }
            if (!have) {
                float bd = 1e9f; int bu = -1;
                for (const auto& e : enemies) { const float dx = e.x - b.x, dy = e.y - b.y, dd = dx * dx + dy * dy; if (e.hp > 0 && dd < bd) { bd = dd; bu = e.uid; tx = e.x; ty = e.y; have = true; } }
                if (bu >= 0) b.lockUid = bu;
                else if (boss.active) { tx = boss.x; ty = boss.y; have = true; b.lockUid = -2; }
            }
            if (have) {
                const float speed = std::hypot(b.vx, b.vy), cur = std::atan2(b.vy, b.vx);
                const float off = std::remainder(std::atan2(ty - b.y, tx - b.x) - cur, 2 * kPi);
                const float dist = std::hypot(tx - b.x, ty - b.y) * height * .5f;  // px
                const float rate = 7.0f + 9.0f * std::min(1.0f, std::fabs(off) / (kPi * .5f)) + (dist < 140.0f ? 10.0f : 0.0f) + 6.0f * weaponUp[5][2];
                const float diff = std::clamp(off, -rate * dt, rate * dt);
                b.vx = std::cos(cur + diff) * speed; b.vy = std::sin(cur + diff) * speed;
            }
        }
        if (!b.enemy && b.life > 0 && b.kind == KIND_WEAPON + 8) {
            const float hs = .1f * weaponUp[8][1];
            int best = -1; float bd = 1e9f;
            for (int i = 0; i < (int)enemies.size(); i++) {
                const float dx = enemies[i].x - b.x, dy = enemies[i].y - b.y, dd = dx * dx + dy * dy;
                if (enemies[i].hp > 0 && dd < bd) { bd = dd; best = i; }
            }
            if (hs > 0 && best >= 0) {
                const float speed = std::hypot(b.vx, b.vy), cur = std::atan2(b.vy, b.vx);
                const float na = cur + std::remainder(std::atan2(enemies[best].y - b.y, enemies[best].x - b.x) - cur, 2 * kPi) * hs * dt * 4;
                b.vx = std::cos(na) * speed; b.vy = std::sin(na) * speed;
            }
        }
        b.x += b.vx * dt; b.y += b.vy * dt; b.life -= dt;
        if (b.enemy && !b.mine && !b.shell && b.life > 0 && std::hypot(b.x - playerX, b.y - playerY) > std::hypot((float)width, (float)height) * 1.3f / height) b.life = 0;  // owner: enemy bolts fade once far outside the screen instead of drifting on
    }
    const float damageMul = 1.0f  /* companions.js has no aegis damage reduction: only _compShield deletes bullets */;
    const float cell = 70 * 2.0f / height;  // CONFIG.GRID_SIZE
    enemyGrid_.build(enemies, cell, 2.0f / height);
    // black hole / singularity evolutions move enemies from inside weaponHit: the grid must follow them
    auto hitWith = [&](Bullet& b, float x, float y, int uid) {
        if (b.exR > 0 && !b.enemy) { explode(b.x, b.y, b.exR, b.exDmg); b.exR = 0; }  // mortar shell blast on first hit
        const int w = b.kind - KIND_WEAPON;
        const bool pulls = (w == 9 || w == 11) && evolved(w);
        weaponHit(b, x, y, uid);
        if (pulls) enemyGrid_.build(enemies, cell, 2.0f / height);
    };
    for (auto& b : bullets) {
        if (b.life <= 0) {
            if (b.exR > 0 && !b.enemy) { explode(b.x, b.y, b.exR, b.exDmg); b.exR = 0; }  // mortar shell reached its target
            if (b.shell && b.enemy) { tankShellImpact(b, true); b.shell = false; }  // ran out of range: blast (tankShellImpact in tankCannon.js)
            continue;
        }
        if (b.enemy) {
            if (b.mine && b.arm > 0) { b.arm -= dt; continue; }  // still arming
            if (!(dashT > 0 || dashGrace > 0) && std::hypot(b.x - playerX, b.y - playerY) < (b.r + 16) * 2 / height) {  // owner: bullets pass through a dashing player
                hurtPlayer(b.damage * damageMul);
                if (b.shell) { tankShellImpact(b, false); b.shell = false; }
                if (b.mine) emit(EvType::Explosion, b.x, b.y, 40, 1.0f, .7f, 0);
                b.life = 0;
                hitTimer = .12f;
                emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
            } else if (!b.mine && b.life > 0) {  // owner 78: enemies now shoot the nearest of player / companion / ally, so those can be hit too
                if (compDeadT <= 0 && compHp > 0 && compPlaced && std::hypot(b.x - compX, b.y - compY) < (b.r + 14) * 2 / height) {
                    compHp -= b.damage * .7f; compHitFlash = .3f; compSinceHit = 0; b.life = 0;
                    if (b.shell) { tankShellImpact(b, false); b.shell = false; }
                    emit(EvType::Cue, compX, compY, 0, 1, 1, 1, CUE_COMP_HIT);
                    if (compHp <= 0) { compHp = 0; compDeadT = 20; compFireAnim = 0; emit(EvType::Cue, compX, compY, 0, 1, 1, 1, CUE_COMP_DOWN); }
                } else {
                    for (Enemy& al : allies) {
                        if (al.hp <= 0 || std::hypot(b.x - al.x, b.y - al.y) >= (b.r + al.r) * 2 / height) continue;
                        al.hp -= b.damage * 1.0f; b.life = 0;
                        if (b.shell) { tankShellImpact(b, false); b.shell = false; }
                        emit(EvType::EnemyHit, al.x, al.y, 4, 1.0f, .62f, .26f, 0, EV_SILENT);
                        break;
                    }
                }
            }
        } else {
            const int hit = enemyGrid_.first(b.x, b.y, b.r * 2 / height, [&](int i) {
                const Enemy& e = enemies[i];
                return e.hp > 0 && e.uid != b.lastUid && std::hypot(b.x - e.x, b.y - e.y) < (b.r + e.r) * 2 / height;
            });
            if (hit >= 0) {
                Enemy& e = enemies[hit];
                if (rb[RB_INSTAKILL] > 0 && rnd(0, 1) < rb[RB_INSTAKILL]) e.hp = 0;  // death mark
                else e.hp -= b.damage;
                emit(EvType::EnemyHit, b.x, b.y, b.r, kEnemyDefs[e.type].cr, kEnemyDefs[e.type].cg, kEnemyDefs[e.type].cb, b.kind, b.crit ? EV_CRIT : 0);  // a = bullet kind (per-weapon impact effects)
                if (!b.enemy && rnd(0, 1) < rb[RB_EXPLOSIVE] && upLevel[UP_EXPLOSIVE] == 0) explode(b.x, b.y, 80, b.damage * .5f);
                if (rnd(0, 1) < rb[RB_FREEZE]) e.frozen = std::max(e.frozen, 1.5f);
                if (rb[RB_CHAIN] > 0 && rnd(0, 1) < rb[RB_CHAIN]) relicChain(e, b.damage);
                if (rnd(0, 1) < rb[RB_LIFESTEAL]) playerHp = std::min(playerMaxHp, playerHp + 2.0f);
                const int ex = upLevel[UP_EXPLOSIVE];
                if (ex > 0) explode(b.x, b.y, 55.0f + 8.0f * ex, b.damage * (.3f + .1f * ex));
                if (b.burnD > 0 && e.hp > 0) {  // companionApplyBurn
                    if (e.burnT <= 0) e.burnTick = .5f;
                    e.burnT = 3.0f; e.burnD = std::max(e.burnD, b.burnD);
                }
                weaponProcOnHit(b, &e);
                if (!b.enemy && synergyOn) synergyOnHit(b, e);
                hitWith(b, e.x, e.y, e.uid);
                if (b.pierce > 0) { b.pierce--; b.lastUid = e.uid; }
                else b.life = 0;
            }
            if (b.life > 0 && boss.active && std::hypot(b.x - boss.x, b.y - boss.y) < (b.r + boss.r) * 2 / height) {
                boss.hp -= b.damage * (b.kind >= KIND_WEAPON ? .35f : 1.0f);
                weaponProcOnHit(b, nullptr);
                hitWith(b, boss.x, boss.y, -2);
                b.life = 0;
                emit(EvType::BossHit, b.x, b.y, b.r, 1.0f, .3f, .55f);
            }
        }
    }
}

}  // namespace neon
