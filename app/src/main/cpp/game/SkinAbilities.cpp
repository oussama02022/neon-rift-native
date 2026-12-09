// skinAbilities.js: bloodthirst, aegis shield, phase shift (frost nova / cinder death removed, void collapse -> timed black hole: owner 78)
// (golden "midas" only raises the shard reward: MetaStore.kt). Distances in px.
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
        case SKIN_EMERALD:
            if (!skinShield && (skinT += dt) >= 18) { skinShield = true; skinT = 0; emit(EvType::Cue, playerX, playerY, 0, 1, 1, 1, CUE_SKIN_SHIELD); emit(EvType::Heal, playerX, playerY, 20, .30f, 1.0f, .72f); }
            break;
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
    if (skin == SKIN_EMERALD && skinShield) {
        skinShield = false; skinT = 0;
        invuln = std::max(invuln, .6f);
        emit(EvType::Cue, playerX, playerY, 0, 1, 1, 1, CUE_SKIN_BLOCK);
        emit(EvType::Heal, playerX, playerY, 24, .30f, 1.0f, .72f);
        return true;
    }
    if (skin == SKIN_SPECTRAL && skinPhaseCd <= 0) {
        skinPhaseCd = 10; skinBoost = 1.5f;
        invuln = std::max(invuln, 1.5f);
        emit(EvType::Cue, playerX, playerY, 0, 1, 1, 1, CUE_SKIN_PHASE);
        emit(EvType::Teleport, playerX, playerY, 24, .88f, .88f, 1.0f);
        return true;
    }
    return false;
}

void Game::skinOnKill(const Enemy* e) {
    if (skin == SKIN_CRIMSON) playerHp = std::min(playerMaxHp, playerHp + (e ? 1.0f : 5.0f));
}

}  // namespace neon
