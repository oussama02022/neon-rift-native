// Primary and secondary player weapons (part D).
// Included by Game.cpp (not listed in the build files yet, see CONVERSION_PLAN.md section 6).
#include "Game.h"

#include <algorithm>
#include <cmath>

namespace neon {

void Game::updatePlayerWeapons(float dt, float aspect) {
    fireTimer_ -= dt;
    secondaryTimer_ -= dt;
    hitTimer = std::max(0.0f, hitTimer - dt);

    updateCompanion(dt);

    if (!(fireTimer_ <= 0 && (!enemies.empty() || boss.active))) return;

    int best = -1;
    float bd = 1e9f;
    for (int i = 0; i < (int)enemies.size(); i++) {
        const float dx = enemies[i].x - playerX, dy = enemies[i].y - playerY;
        if (std::abs(dx) > aspect + .2f || std::abs(dy) > 1.2f) continue;
        const float d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = i; }
    }
    const float sp = 650 * 2.0f / height;
    auto fireAt = [&](float tx, float ty) {
        const float aim = std::atan2(ty - playerY, tx - playerX);
        const int n = 1 + multiShot();
        for (int k = 0; k < n; k++) {
            const float a = aim + ((float)k - (n - 1) * .5f) * .14f;
            const bool crit = rnd(0, 1) < critChance();
            const float dmg = base::DMG * damageMul() * streakMul() * (1 + base::BULLET_SIZE_DMG_BONUS * upLevel[UP_GIANT]) * (crit ? critMul() : 1.0f);
            bullets.push_back({playerX + std::cos(a) * .04f, playerY + std::sin(a) * .04f, std::cos(a) * sp, std::sin(a) * sp,
                               1.2f, 4 * bulletSizeMul(), dmg, false, KIND_PRIMARY, crit, upLevel[UP_PIERCE]});
        }
        emit(EvType::Shot, playerX, playerY, 0, .32f, .95f, 1.0f, KIND_PRIMARY);
        fireTimer_ = fireInterval();
    };
    if (best >= 0) fireAt(enemies[best].x, enemies[best].y);
    else if (boss.active) fireAt(boss.x, boss.y);

    if (secondaryTimer_ <= 0 && secondaryCharges_ > 0 && (best >= 0 || boss.active)) {
        const WeaponDef& w = kWeapons[secondaryIndex_];
        const float tx = best >= 0 ? enemies[best].x : boss.x, ty = best >= 0 ? enemies[best].y : boss.y;
        const float aim = std::atan2(ty - playerY, tx - playerX);
        const int count = w.pellets;
        for (int k = 0; k < count; k++) {
            const float a = aim + (count == 1 ? 0 : ((float)k - (count - 1) * .5f) * w.spread / (count - 1));
            const float v = w.speed * 2.0f / height;
            const bool crit = rnd(0, 1) < critChance();
            bullets.push_back({playerX, playerY, std::cos(a) * v, std::sin(a) * v, w.life, w.radius * bulletSizeMul(),
                               w.damage * damageMul() * streakMul() * (crit ? critMul() : 1.0f), false, KIND_WEAPON + secondaryIndex_, crit, upLevel[UP_PIERCE]});
        }
        emit(EvType::Shot, playerX, playerY, 0, 1, 1, 1, KIND_WEAPON + secondaryIndex_);
        secondaryCharges_--;
        secondaryTimer_ = w.interval;
        if (secondaryCharges_ <= 0) {
            secondaryIndex_ = (secondaryIndex_ + 1) % kWeaponCount;
            secondaryCharges_ = kWeapons[secondaryIndex_].charges;
            secondaryTimer_ = kWeapons[secondaryIndex_].chargeTime;
        }
    }
}

}  // namespace neon
