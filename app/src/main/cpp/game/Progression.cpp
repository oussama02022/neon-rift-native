// Game unit: XP, levels, upgrade choices and derived stats. Moved verbatim from Game.cpp (A1). Built via #include at the end of Game.cpp.
#include "Game.h"
#include "GameInternal.h"

namespace neon {

namespace {
constexpr float kMinFireInterval = .07f;  // GAME_LIMITS.MIN_FIRE_INTERVAL (floor used by the adrenaline perk)
}  // namespace

float Game::damageMul() const {
    const float streak = streakN > 0 ? 1.0f + streakN * .012f * eff(UP_STREAK) : 1.0f;
    const float berserk = 1.0f + rb[RB_BERSERK] * (1.0f - std::clamp(playerHp / playerMaxHp, 0.0f, 1.0f));
    return std::min(base::DMG_MUL_CAP + rb[RB_DAMAGE], 1.0f + base::DMG_STEP * eff(UP_CALIBER) + rb[RB_DAMAGE]) * streak * berserk;
}
float Game::speedMul() const { return std::min(base::SPEED_MUL_CAP, 1.0f + base::SPEED_STEP * eff(UP_REACTOR) + rb[RB_SPEED]); }
float Game::fireInterval() const {
    const float sps = std::min(5.0f, base::RATE_BASE_SPS + base::RATE_SPS_STEP * eff(UP_OVERCLOCK));
    float iv = 1.0f / (sps * (1.0f + rb[RB_RATE]));
    if (tOverdrive > 0) iv = std::max(.09f, iv / 1.6f);  // overdrive pickup
    iv = std::max(base::RATE_MIN, iv);                   // playerRate(): BASE.RATE_MIN floor
    // adrenaline (perks.js playerRate wrapper): applied after that floor, with its own floor GAME_LIMITS.MIN_FIRE_INTERVAL
    if (upLevel[UP_ADRENALINE] > 0 && playerMaxHp > 0 && playerHp / playerMaxHp < .4f)
        iv = std::max(kMinFireInterval, iv * (1.0f - .08f * eff(UP_ADRENALINE)));
    return iv;
}
float Game::magnetRadius() const {
    if (tMagnet > 0) return 6000.0f;  // magnet pickup: everything flies to the player
    const float r = base::MAGNET * std::min(base::MAGNET_MUL_CAP, 1.0f + base::MAGNET_STEP * eff(UP_MAGNET));
    return std::min(base::MAGNET * base::MAGNET_MUL_CAP, r * (1.0f + .25f * eff(UP_ORBMAGNET) + rb[RB_MAGNET]));
}
float Game::critChance() const { return std::min(base::CRIT_CAP, base::CRIT + base::CRIT_STEP * eff(UP_CRIT) + rb[RB_CRIT]); }
float Game::critMul() const { return std::min(base::CRITDMG_CAP, base::CRITDMG + base::CRITDMG_STEP * eff(UP_CRITDMG) + rb[RB_CRITDMG]); }

// perks.js _orbMagnetUpdate, level 5: every 20 s a 1 s pulse pulls every orb on screen to the player at 700 px/s.
// (Level 3's pull of rare/heal orbs has no native counterpart: this port has only XP orbs and heals are ground pickups.)
void Game::updateOrbMagnetPulse(float dt) {
    if (upLevel[UP_ORBMAGNET] < 5) return;
    const float k = 2.0f / height;
    if (omActive > 0) {
        omActive -= dt;
        const float hw = (width * .5f + 16) * k, hh = (height * .5f + 16) * k;
        for (auto& o : orbs) {
            const float dx = playerX - o.x, dy = playerY - o.y;
            if (std::abs(dx) > hw || std::abs(dy) > hh) continue;  // isVisible(o.x, o.y, 16)
            const float d = std::hypot(dx, dy);
            if (d < 1.0f * k) continue;
            const float step = std::min(d, 700.0f * k * dt);
            o.x += dx / d * step;
            o.y += dy / d * step;
        }
    } else {
        omCd -= dt;
        if (omCd <= 0) {
            omCd = 20.0f;
            omActive = 1.0f;
            emit(EvType::Heal, playerX, playerY, 40, 1.0f, .36f, .84f);  // burstParticles(p.x, p.y, '#ff5cd6', 16, 200)
        }
    }
}

void Game::gainXp(float v) {
    xp += v * (1.0f + rb[RB_XP]) * (1.0f + .3f * eff(UP_XPBOOST)) * (1.0f + .08f * eff(UP_BRAINCHIP));
    while (xp >= xpNext) {
        xp -= xpNext;
        xpNext = level < base::XP_LINEAR_AFTER ? std::floor(xpNext * base::XP_MULT) : xpNext + base::XP_LINEAR_STEP;
        level++;
        pendingLevels_++;
        if (upLevel[UP_SURGE] > 0) playerHp = std::min(playerMaxHp, playerHp + playerMaxHp * .10f * eff(UP_SURGE));
    }
    if (pendingLevels_ > 0 && !levelUpPending) openLevelUp();
}

void Game::openLevelUp() {
    pendingLevels_--;
    int pool[kUpgradeCount], n = 0;
    for (int i = 0; i < kUpgradeCount; i++) if (!kUpgrades[i].temp && upLevel[i] < kUpgrades[i].maxLevel && (i < UP_NUKE_DMG || i >= UP_THORNS || nukeUnlocked())) pool[n++] = i;  // temp powers only drop from enemies
    if (n == 0) { playerHp = playerMaxHp; return; }  // everything maxed: just heal
    choiceCount = std::min(3, n);
    for (int k = 0; k < choiceCount; k++) {
        const int j = k + (int)rnd(0, (float)(n - k)) % (n - k);
        std::swap(pool[k], pool[j]);
        choices[k] = pool[k];
    }
    for (int k = 0; k < choiceCount; k++) {  // rarity roll: common 55 / rare 28 / epic 13 / legendary 4
        const float luck = std::min(35.0f, 6.0f * eff(UP_LUCK));  // luck moves weight from common to higher rarities
        const float r = rnd(0, 100) + luck * .8f;
        choiceRarity[k] = choices[k] == UP_DOUBLEPICK ? 3 : kUpgrades[choices[k]].temp ? 0 : (r < 55 ? 0 : r < 83 ? 1 : r < 96 ? 2 : 3);
    }
    if (level % 5 == 0 && choiceCount > 0 && choiceRarity[0] == 0 && !kUpgrades[choices[0]].temp) choiceRarity[0] = 1;  // every 5th level guarantees a rare card
    levelUpPending = true;
    emit(EvType::LevelUp, playerX, playerY, 16, 1.0f, .82f, .40f, level);
}

void Game::pickUpgrade(int slot) {
    if (!levelUpPending || slot < 0 || slot >= choiceCount) return;
    const int id = choices[slot];
    upLevel[id]++;
    if (id == UP_DOUBLEPICK) pendingLevels_++;  // grants one more pick round right away
    upBonus[id] += kRarityMult[choiceRarity[slot]] - 1.0f;
    if (id == UP_BLADES) { tempTimer[id] = kBladeSeconds; bladeStartWave = wave; }
    else if (kUpgrades[id].temp) tempTimer[id] = kTempBaseDuration + kTempDurationStep * upLevel[UP_DURATION];
    if (id == UP_ARMOR) {
        playerMaxHp = std::min(base::HP_CAP + rb[RB_MAXHP], base::HP + rb[RB_MAXHP] + base::HP_STEP * eff(UP_ARMOR));
        playerHp = std::min(playerMaxHp, playerHp + base::HP_STEP);
    }
    levelUpPending = false;
    choiceCount = 0;
    if (pendingLevels_ > 0) openLevelUp();
}

}  // namespace neon
