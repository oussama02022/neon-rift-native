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
