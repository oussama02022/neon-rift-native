// owner 78: only the requested ship abilities remain (void: timed black hole; others are bullet procs in WeaponProcs.cpp). Distances in px.
#include <algorithm>
#include <cmath>
#include "Game.h"

namespace neon {

void Game::setSkin(int i) {
    const float before = skinBonus().maxHp;
    skin = i >= 0 && i < kSkinCount ? i : 0;
    const float d = skinBonus().maxHp - before;
    if (d != 0) { playerMaxHp += d; playerHp = std::max(0.0f, std::min(playerMaxHp, playerHp + d)); }
    resetSkinAbility();
}

void Game::updateSkinAbility(float dt) {
    skinBoost = std::max(0.0f, skinBoost - dt);
    skinBoomCd = std::max(0.0f, skinBoomCd - dt);
    skinPhaseCd = std::max(0.0f, skinPhaseCd - dt);
    const float k = 2.0f / height;
    auto inRange = [&](float x, float y, float r, float rangePx) { return std::hypot(x - playerX, y - playerY) < (rangePx + r) * k; };
    switch (skin) {
        case SKIN_VOID: {  // owner 78: every 13 s a small black hole (like the rift weapon, ~half its size) on the nearest enemy, or ahead of the ship
            if ((skinT += dt) < 13) break;
            skinT = 0;
            float bx = playerX + std::cos(shipAngle()) * 160 * k, by = playerY + std::sin(shipAngle()) * 160 * k, best = 1e9f;
            for (auto& e : enemies) { const float d = std::hypot(e.x - playerX, e.y - playerY); if (e.hp > 0 && d < best) { best = d; bx = e.x; by = e.y; } }
            spawnBlackHole(bx, by, 170, 300, 3.0f, 6);
            emit(EvType::Cue, playerX, playerY, 0, 1, 1, 1, CUE_SKIN_PULSE);
            break;
        }
        default: break;
    }
}

bool Game::skinAbsorbHit() {
    return false;
}

void Game::skinOnKill(const Enemy* e) {
    (void)e;  // owner 78: no kill-heal any more
}

}  // namespace neon
