// Stat multipliers, XP, levels and upgrade picks (part D).
// Included by Game.cpp (not listed in the build files yet, see CONVERSION_PLAN.md section 6).
#include "Game.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace neon {

namespace {
bool shieldActive(int companionIndex) { return kCompanions[companionIndex].behavior == 4; }
}  // namespace

// ------------------------------------------------------------------ progression
float Game::damageMul() const { return std::min(base::DMG_MUL_CAP, 1.0f + base::DMG_STEP * upLevel[UP_CALIBER]); }
float Game::speedMul() const { return std::min(base::SPEED_MUL_CAP, 1.0f + base::SPEED_STEP * upLevel[UP_REACTOR]); }
float Game::fireInterval() const {
    const float sps = std::min(5.0f, base::RATE_BASE_SPS + base::RATE_SPS_STEP * upLevel[UP_OVERCLOCK]);
    float interval = std::max(base::RATE_MIN, 1.0f / sps);
    const int adr = upLevel[UP_ADRENALINE];  // perk: below 40% HP the gun fires faster
    if (adr > 0 && playerMaxHp > 0 && playerHp / playerMaxHp < perk::ADRENALINE_HP)
        interval = std::max(perk::MIN_FIRE_INTERVAL, interval * (1.0f - perk::ADRENALINE_RATE * adr));
    return interval;
}
float Game::magnetRadius() const {
    float r = base::MAGNET * std::min(base::MAGNET_MUL_CAP, 1.0f + base::MAGNET_STEP * upLevel[UP_MAGNET]);
    const int om = upLevel[UP_ORBMAGNET];  // perk: extra range on top, never above the hard cap
    if (om > 0) r = std::max(r, std::min(r * (1.0f + perk::ORBMAGNET_STEP * om), base::MAGNET * base::MAGNET_MUL_CAP));
    return r;
}
float Game::critChance() const { return std::min(base::CRIT_CAP, base::CRIT + base::CRIT_STEP * upLevel[UP_CRIT]); }
float Game::critMul() const { return std::min(base::CRITDMG_CAP, base::CRITDMG + base::CRITDMG_STEP * upLevel[UP_CRITDMG]); }
float Game::streakMul() const {
    const int l = upLevel[UP_STREAK];
    return (l > 0 && streakCount > 0) ? 1.0f + streakCount * perk::STREAK_DMG * l : 1.0f;
}
float Game::damageTakenMul() const {
    const float plating = std::min(perk::PLATING_STEP * upLevel[UP_PLATING], perk::DMG_REDUCTION_CAP);
    return (shieldActive(companionIndex) ? .45f : 1.0f) * (1.0f - plating);
}

void Game::gainXp(float v) {
    // brainchip perk (+8%/level) stacks multiplicatively with the temporary xpboost power
    xp += v * (1.0f + perk::BRAINCHIP_XP * upLevel[UP_BRAINCHIP]) * (1.0f + .3f * upLevel[UP_XPBOOST]);
    int gained = 0;
    while (xp >= xpNext) {
        xp -= xpNext;
        xpNext = level < base::XP_LINEAR_AFTER ? std::floor(xpNext * base::XP_MULT) : xpNext + base::XP_LINEAR_STEP;
        level++;
        pendingLevels_++;
        gained++;
    }
    if (gained > 0 && upLevel[UP_SURGE] > 0) {  // surge perk: heal a slice of max HP per level gained
        playerHp = std::min(playerMaxHp, playerHp + playerMaxHp * perk::SURGE_HEAL * upLevel[UP_SURGE] * gained);
        emit(EvType::Heal, playerX, playerY, 40, .30f, 1.0f, .72f);
    }
    if (pendingLevels_ > 0 && !levelUpPending) openLevelUp();
}

void Game::openLevelUp() {
    pendingLevels_--;
    int pool[kUpgradeCount], n = 0;
    for (int i = 0; i < kUpgradeCount; i++) if (upLevel[i] < kUpgrades[i].maxLevel) pool[n++] = i;
    if (n == 0) { playerHp = playerMaxHp; return; }  // everything maxed: just heal
    choiceCount = std::min(3, n);
    for (int k = 0; k < choiceCount; k++) {
        const int j = k + (int)rnd(0, (float)(n - k)) % (n - k);
        std::swap(pool[k], pool[j]);
        choices[k] = pool[k];
    }
    levelUpPending = true;
    emit(EvType::LevelUp, playerX, playerY, 16, 1.0f, .82f, .40f, level);
}

void Game::pickUpgrade(int slot) {
    if (!levelUpPending || slot < 0 || slot >= choiceCount) return;
    const int id = choices[slot];
    upLevel[id]++;
    if (kUpgrades[id].temp) tempTimer[id] = kTempBaseDuration + kTempDurationStep * upLevel[UP_DURATION];
    if (id == UP_ARMOR) {
        playerMaxHp = std::min(base::HP_CAP, base::HP + base::HP_STEP * upLevel[UP_ARMOR]);
        playerHp = std::min(playerMaxHp, playerHp + base::HP_STEP);
    }
    levelUpPending = false;
    choiceCount = 0;
    if (pendingLevels_ > 0) openLevelUp();
}

}  // namespace neon
