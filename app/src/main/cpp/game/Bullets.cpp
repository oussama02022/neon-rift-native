// Bullet movement, collisions and explosions (part A).
// Included by Game.cpp (not listed in the build files yet, see CONVERSION_PLAN.md section 6).
#include "Game.h"

#include <algorithm>
#include <cmath>

namespace neon {

void Game::explode(float x, float y, float radiusPx, float damage) {
    const float r = radiusPx * 2.0f / height;
    for (auto& e : enemies) if (e.hp > 0 && std::hypot(e.x - x, e.y - y) < r + e.r * 2.0f / height) e.hp -= damage;
    if (boss.active && std::hypot(boss.x - x, boss.y - y) < r + boss.r * 2.0f / height) boss.hp -= damage * .35f;
    emit(EvType::Explosion, x, y, radiusPx, 1.0f, .55f, .2f);
}

void Game::updateBullets(float dt) {
    const int homing = upLevel[UP_HOMING];
    for (auto& b : bullets) {
        if (homing > 0 && !b.enemy && b.life > 0) {  // steer towards the nearest enemy
            int best = -1;
            float bd = 1e9f;
            for (int i = 0; i < (int)enemies.size(); i++) {
                const float dx = enemies[i].x - b.x, dy = enemies[i].y - b.y, dd = dx * dx + dy * dy;
                if (enemies[i].hp > 0 && dd < bd) { bd = dd; best = i; }
            }
            if (best >= 0) {
                const float speed = std::hypot(b.vx, b.vy), cur = std::atan2(b.vy, b.vx);
                const float want = std::atan2(enemies[best].y - b.y, enemies[best].x - b.x);
                const float maxTurn = (2.0f + homing) * dt;
                const float diff = std::clamp(std::remainder(want - cur, 2 * kPi), -maxTurn, maxTurn);
                b.vx = std::cos(cur + diff) * speed;
                b.vy = std::sin(cur + diff) * speed;
            }
        }
        b.x += b.vx * dt; b.y += b.vy * dt; b.life -= dt;
    }
    const float taken = damageTakenMul();
    for (auto& b : bullets) {
        if (b.life <= 0) continue;
        if (b.enemy) {
            if (b.mine && b.arm > 0) { b.arm -= dt; continue; }  // still arming
            if (std::hypot(b.x - playerX, b.y - playerY) < (b.r + 16) * 2 / height) {
                playerHp = std::max(0.0f, playerHp - b.damage * taken);
                if (b.mine) emit(EvType::Explosion, b.x, b.y, 40, 1.0f, .7f, 0);
                b.life = 0;
                hitTimer = .12f;
                emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
            }
        } else {
            for (auto& e : enemies)
                if (e.hp > 0 && e.uid != b.lastUid && std::hypot(b.x - e.x, b.y - e.y) < (b.r + e.r) * 2 / height) {
                    e.hp -= b.damage;
                    emit(EvType::EnemyHit, b.x, b.y, b.r, kEnemyDefs[e.type].cr, kEnemyDefs[e.type].cg, kEnemyDefs[e.type].cb);
                    const int ex = upLevel[UP_EXPLOSIVE];
                    if (ex > 0) explode(b.x, b.y, 55.0f + 8.0f * ex, b.damage * (.3f + .1f * ex));
                    if (b.pierce > 0) { b.pierce--; b.lastUid = e.uid; }
                    else b.life = 0;
                    break;
                }
            if (b.life > 0 && boss.active && std::hypot(b.x - boss.x, b.y - boss.y) < (b.r + boss.r) * 2 / height) {
                boss.hp -= b.damage * (secondaryIndex_ == 0 ? 1.0f : .35f);
                b.life = 0;
                emit(EvType::BossHit, b.x, b.y, b.r, 1.0f, .3f, .55f);
            }
        }
    }
}

}  // namespace neon
