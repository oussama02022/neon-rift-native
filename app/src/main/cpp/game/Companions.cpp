// Companion orbit and attacks (part D).
// Included by Game.cpp (not listed in the build files yet, see CONVERSION_PLAN.md section 6).
#include "Game.h"

#include <algorithm>
#include <cmath>

namespace neon {

void Game::updateCompanion(float dt) {
    const CompanionDef& comp = kCompanions[companionIndex];
    companionAngle += dt * 1.2f;
    const float cx = playerX + std::cos(companionAngle) * comp.orbit * 2 / height;
    const float cy = playerY + std::sin(companionAngle) * comp.orbit * 2 / height;
    companionTimer_ -= dt;
    if (companionTimer_ > 0) return;

    int target = -1;
    float td = 1e9f;
    const float range = comp.range * 2 / height;
    for (int i = 0; i < (int)enemies.size(); i++) {
        const float dx = enemies[i].x - cx, dy = enemies[i].y - cy, d = dx * dx + dy * dy;
        if (enemies[i].hp > 0 && d < td && d < range * range) { td = d; target = i; }
    }
    if (target >= 0 && comp.damage > 0) {
        const Enemy& t = enemies[target];
        const float dx = t.x - cx, dy = t.y - cy, d = std::max(.001f, std::hypot(dx, dy));
        const float v = 780 * 2 / height;
        bullets.push_back({cx, cy, dx / d * v, dy / d * v, 1.5f, 4, comp.damage, false, KIND_COMPANION});
        if (comp.behavior == 8) {  // tesla: chain to nearby enemies
            for (int j = 0; j < (int)enemies.size(); j++)
                if (j != target && enemies[j].hp > 0 &&
                    std::hypot(enemies[j].x - t.x, enemies[j].y - t.y) < 180 * 2 / height)
                    enemies[j].hp -= comp.damage * .65f;
        }
        if (comp.behavior == 9) {  // phoenix: area burst
            for (auto& e : enemies)
                if (e.hp > 0 && std::hypot(e.x - t.x, e.y - t.y) < 115 * 2 / height) e.hp -= comp.damage * .8f;
        }
        companionTimer_ = comp.interval;
    } else if (comp.behavior == 3 && playerHp < playerMaxHp) {  // medic
        playerHp = std::min(playerMaxHp, playerHp + 4);
        companionTimer_ = comp.interval;
    }
}

}  // namespace neon
