// Boss behaviour (part C).
// Included by Game.cpp (not listed in the build files yet, see CONVERSION_PLAN.md section 6).
#include "Game.h"

#include <algorithm>
#include <cmath>

namespace neon {

void Game::updateBoss(float dt) {
    if (!boss.active) return;
    const float k = 2.0f / height;  // px -> world
    const float dx = playerX - boss.x, dy = playerY - boss.y;
    const float d = std::max(.001f, std::hypot(dx, dy)), a = std::atan2(dy, dx), dpx = d / k;
    boss.phase = boss.hp > boss.maxHp * .66f ? 1 : (boss.hp > boss.maxHp * .33f ? 2 : 3);
    const float speed = boss.speed * (1 + (boss.phase - 1) * .25f) * k;
    if (dpx > 280) { boss.x += std::cos(a) * speed * dt; boss.y += std::sin(a) * speed * dt; }
    else if (dpx < 220) { boss.x -= std::cos(a) * speed * .6f * dt; boss.y -= std::sin(a) * speed * .6f * dt; }
    boss.shot -= dt;
    boss.touchCd = std::max(0.0f, boss.touchCd - dt);
    if (boss.shot <= 0) {
        boss.shot = boss.phase == 3 ? .8f : (boss.phase == 2 ? 1.25f : 1.8f);
        const int n = boss.phase == 3 ? 16 : (boss.phase == 2 ? 12 : 8);
        boss.spiral += .23f;
        for (int i = 0; i < n; i++) {
            const float aa = boss.spiral + 2 * kPi * i / n, sp = (220 + boss.phase * 35) * k;
            bullets.push_back({boss.x, boss.y, std::cos(aa) * sp, std::sin(aa) * sp, 3, 6, 12, true, KIND_BOSS});
        }
        const float aim = std::atan2(playerY - boss.y, playerX - boss.x), sp = 330 * k;
        for (int i = 0; i < boss.phase * 2 + 1; i++) {
            const float aa = aim + (i - boss.phase) * .13f;
            bullets.push_back({boss.x, boss.y, std::cos(aa) * sp, std::sin(aa) * sp, 3, 6, 12, true, KIND_BOSS});
        }
    }
    if (d < (boss.r + 16) * k && boss.touchCd <= 0) {
        playerHp = std::max(0.0f, playerHp - 7 * damageTakenMul());
        boss.touchCd = .6f;
        hitTimer = .15f;
        emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
    }
}

}  // namespace neon
