// skinAbilities.js: bloodthirst, frost nova, aegis shield, void collapse, cinder death, phase shift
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
        case SKIN_FROST:
            if ((skinT += dt) < 10) break;
            skinT = 0;
            for (auto& e : enemies) if (e.hp > 0 && inRange(e.x, e.y, e.r, 230)) e.frozen = std::max(e.frozen, 1.5f);
            if (boss.active && boss.hp > 0 && inRange(boss.x, boss.y, boss.r, 230)) boss.frozen = std::max(boss.frozen, 1.5f);
            emit(EvType::Explosion, playerX, playerY, 230, .63f, .85f, 1.0f);
            break;
        case SKIN_VOID: {
            if ((skinT += dt) < 9) break;
            skinT = 0;
            for (auto& o : orbs) { o.x = playerX; o.y = playerY; }
            const float dmg = base::DMG * damageMul() * 3;
            for (auto& e : enemies) if (e.hp > 0 && inRange(e.x, e.y, e.r, 170)) e.hp -= dmg;
            if (boss.active && boss.hp > 0 && inRange(boss.x, boss.y, boss.r, 170)) boss.hp -= dmg;
            emit(EvType::Explosion, playerX, playerY, 170, .61f, .42f, 1.0f, 0, EV_SILENT);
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
    else if (skin == SKIN_INFERNO && skinBoomCd <= 0 && rnd(0, 1) < .2f) {
        skinBoomCd = .12f;
        const float x = e ? e->x : boss.x, y = e ? e->y : boss.y, k = 2.0f / height, dmg = base::DMG * damageMul() * 2.5f;
        for (auto& o : enemies) if (&o != e && o.hp > 0 && std::hypot(o.x - x, o.y - y) < (95 + o.r) * k) o.hp -= dmg;
        if (e && boss.active && boss.hp > 0 && std::hypot(boss.x - x, boss.y - y) < (95 + boss.r) * k) boss.hp -= dmg;
        emit(EvType::Explosion, x, y, 95, 1.0f, .62f, .26f);
    }
}

}  // namespace neon
