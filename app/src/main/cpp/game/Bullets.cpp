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
        const bool swarm = b.kind == KIND_WEAPON + 8;
        if ((homing > 0 || swarm || rb[RB_HOMING] > 0) && !b.enemy && b.life > 0) {  // steer towards the nearest enemy
            int best = -1;
            float bd = 1e9f;
            for (int i = 0; i < (int)enemies.size(); i++) {
                const float dx = enemies[i].x - b.x, dy = enemies[i].y - b.y, dd = dx * dx + dy * dy;
                if (enemies[i].hp > 0 && dd < bd) { bd = dd; best = i; }
            }
            if (best >= 0) {
                const float speed = std::hypot(b.vx, b.vy), cur = std::atan2(b.vy, b.vx);
                const float want = std::atan2(enemies[best].y - b.y, enemies[best].x - b.x);
                const float maxTurn = (2.0f + (swarm ? 4.0f : (float)homing) + rb[RB_HOMING] * 8.0f) * dt;
                const float diff = std::clamp(std::remainder(want - cur, 2 * kPi), -maxTurn, maxTurn);
                b.vx = std::cos(cur + diff) * speed;
                b.vy = std::sin(cur + diff) * speed;
            }
        }
        b.x += b.vx * dt; b.y += b.vy * dt; b.life -= dt;
    }
    const float damageMul = shieldActive(companionIndex) ? .45f : 1.0f;
    const float cell = 70 * 2.0f / height;  // CONFIG.GRID_SIZE
    enemyGrid_.build(enemies, cell, 2.0f / height);
    // black hole / singularity evolutions move enemies from inside weaponHit: the grid must follow them
    auto hitWith = [&](Bullet& b, float x, float y, int uid) {
        const int w = b.kind - KIND_WEAPON;
        const bool pulls = (w == 9 || w == 11) && evolved(w);
        weaponHit(b, x, y, uid);
        if (pulls) enemyGrid_.build(enemies, cell, 2.0f / height);
    };
    for (auto& b : bullets) {
        if (b.life <= 0) continue;
        if (b.enemy) {
            if (b.mine && b.arm > 0) { b.arm -= dt; continue; }  // still arming
            if (std::hypot(b.x - playerX, b.y - playerY) < (b.r + 16) * 2 / height) {
                playerHp = std::max(0.0f, playerHp - b.damage * damageMul);
                if (b.mine) emit(EvType::Explosion, b.x, b.y, 40, 1.0f, .7f, 0);
                b.life = 0;
                hitTimer = .12f;
                emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
            }
        } else {
            const int hit = enemyGrid_.first(b.x, b.y, b.r * 2 / height, [&](int i) {
                const Enemy& e = enemies[i];
                return e.hp > 0 && e.uid != b.lastUid && std::hypot(b.x - e.x, b.y - e.y) < (b.r + e.r) * 2 / height;
            });
            if (hit >= 0) {
                Enemy& e = enemies[hit];
                e.hp -= b.damage;
                emit(EvType::EnemyHit, b.x, b.y, b.r, kEnemyDefs[e.type].cr, kEnemyDefs[e.type].cg, kEnemyDefs[e.type].cb, 0, b.crit ? EV_CRIT : 0);
                if (!b.enemy && rnd(0, 1) < rb[RB_EXPLOSIVE] * .4f) explode(b.x, b.y, 60, b.damage * .5f);
                if (rnd(0, 1) < rb[RB_FREEZE]) e.slow = 2.0f;
                if (rb[RB_CHAIN] > 0 && rnd(0, 1) < rb[RB_CHAIN]) {  // chain master: arc to the nearest other enemy
                    for (auto& o : enemies) if (o.uid != e.uid && o.hp > 0 && std::hypot(o.x - e.x, o.y - e.y) < 160 * 2.0f / height) { o.hp -= b.damage * .6f; break; }
                }
                if (rnd(0, 1) < rb[RB_LIFESTEAL]) playerHp = std::min(playerMaxHp, playerHp + 2.0f);
                const int ex = upLevel[UP_EXPLOSIVE];
                if (ex > 0) explode(b.x, b.y, 55.0f + 8.0f * ex, b.damage * (.3f + .1f * ex));
                hitWith(b, e.x, e.y, e.uid);
                if (b.pierce > 0) { b.pierce--; b.lastUid = e.uid; }
                else b.life = 0;
            }
            if (b.life > 0 && boss.active && std::hypot(b.x - boss.x, b.y - boss.y) < (b.r + boss.r) * 2 / height) {
                boss.hp -= b.damage * (b.kind >= KIND_WEAPON ? .35f : 1.0f);
                hitWith(b, boss.x, boss.y, -2);
                b.life = 0;
                emit(EvType::BossHit, b.x, b.y, b.r, 1.0f, .3f, .55f);
            }
        }
    }
}

}  // namespace neon
