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
    return std::min(base::DMG_MUL_CAP + rb[RB_DAMAGE], 1.0f + base::DMG_STEP * eff(UP_CALIBER) + rb[RB_DAMAGE] + skinBonus().damage + metaPlayer(M_PRECISION)) * streak * berserk;
}
float Game::speedMul() const { return std::min(base::SPEED_MUL_CAP, 1.0f + base::SPEED_STEP * eff(UP_REACTOR) + rb[RB_SPEED] + skinBonus().speed + metaPlayer(M_AGILITY)) * (skinBoost > 0 ? 1.25f : 1.0f) * std::pow(0.6f, (float)sandstorm.size()); }  // sandstorm: p.speedMul *= 0.6
float Game::fireInterval() const {
    const float sps = std::min(5.0f, base::RATE_BASE_SPS + base::RATE_SPS_STEP * eff(UP_OVERCLOCK));
    float iv = 1.0f / (sps * (1.0f + rb[RB_RATE] + skinBonus().fireRate + metaEff(M_FIRERATE)));
    if (tOverdrive > 0) iv = std::max(.09f, iv / 1.6f);  // overdrive pickup
    iv = std::max(base::RATE_MIN, iv);                   // playerRate(): BASE.RATE_MIN floor
    // adrenaline (perks.js playerRate wrapper): applied after that floor, with its own floor GAME_LIMITS.MIN_FIRE_INTERVAL
    if (upLevel[UP_ADRENALINE] > 0 && playerMaxHp > 0 && playerHp / playerMaxHp < .4f)
        iv = std::max(kMinFireInterval, iv * (1.0f - .08f * eff(UP_ADRENALINE)));
    return iv;
}
float Game::magnetRadius() const {
    const float r = base::MAGNET * std::min(base::MAGNET_MUL_CAP, 1.0f + base::MAGNET_STEP * eff(UP_MAGNET) + skinBonus().magnet + metaPlayer(M_MAGNET));
    return std::min(base::MAGNET * base::MAGNET_MUL_CAP, r * (1.0f + .25f * eff(UP_ORBMAGNET) + rb[RB_MAGNET]));
}
float Game::critChance() const { return std::min(base::CRIT_CAP, base::CRIT + base::CRIT_STEP * eff(UP_CRIT) + rb[RB_CRIT] + skinBonus().crit + metaEff(M_CRIT)); }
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
    xp += v * (1.0f + skinBonus().xp) * (1.0f + metaEff(M_WISDOM)) * (1.0f + rb[RB_XP]) * (1.0f + .3f * eff(UP_XPBOOST)) * (1.0f + .08f * eff(UP_BRAINCHIP));
    while (xp >= xpNext) {
        xp -= xpNext;
        xpNext = level < base::XP_LINEAR_AFTER ? std::floor(xpNext * base::XP_MULT) : xpNext + base::XP_LINEAR_STEP;
        level++;
        if (level == 10 && nukeReady < 1) { nukeReady = 1; playCue(CUE_NUKE_READY); }  // owner: the nuke arrives with level 10: exactly one charge
        pendingLevels_++;
        if (upLevel[UP_SURGE] > 0) playerHp = std::min(playerMaxHp, playerHp + playerMaxHp * .10f * eff(UP_SURGE));
    }
    if (pendingLevels_ > 0 && !levelUpPending) openLevelUp();
}

// levelup.js getRarityWeights(): RARITY weights common 55 / rare 28 / epic 13 / legendary 4. The luck perk moves
// LUCK_SHIFT_PER_LEVEL (4%) of the total per luck power out of common (never below weight 1), spread over the others by weight.
void Game::rarityWeights(float luckPower, float out[4]) {
    static const float w0[4] = {55, 28, 13, 4};
    for (int i = 0; i < 4; i++) out[i] = w0[i];
    if (luckPower <= 0) return;
    const float total = w0[0] + w0[1] + w0[2] + w0[3], hiTotal = total - w0[0];
    const float moved = std::min(total * .04f * luckPower, w0[0] - 1.0f);
    if (hiTotal > 0 && moved > 0) {
        out[0] -= moved;
        for (int i = 1; i < 4; i++) out[i] += moved * w0[i] / hiTotal;
    }
}

bool Game::rollChoices() {
    int pool[kUpgradeCount], n = 0;
    for (int i = 0; i < kUpgradeCount; i++) {  // levelupIsAvailable: temp powers only drop from enemies; "duration" is retired
        if (kUpgrades[i].temp || i == UP_DURATION || upLevel[i] >= kUpgrades[i].maxLevel) continue;
        if (i >= UP_NUKE_DMG && i < UP_THORNS && !nukeUnlocked()) continue;
        if (i == UP_DOUBLEPICK && (level < 15 || level % 15 != 0)) continue;
        pool[n++] = i;
    }
    if (n == 0) return false;
    choiceCount = std::min(3, n);
    int fresh[kUpgradeCount], m = 0;  // _pickOptions: avoid the last 6 cards shown, unless too few remain
    for (int i = 0; i < n; i++) if (std::find(recentUp_.begin(), recentUp_.end(), pool[i]) == recentUp_.end()) fresh[m++] = pool[i];
    if (m >= choiceCount) { n = m; std::copy(fresh, fresh + m, pool); }
    for (int k = 0; k < choiceCount; k++) {
        const int j = k + (int)rnd(0, (float)(n - k)) % (n - k);
        std::swap(pool[k], pool[j]);
        choices[k] = pool[k];
    }
    float rw[4];
    rarityWeights(eff(UP_LUCK), rw);  // rollRarity(): weighted pick, luck already applied
    const float rwTotal = rw[0] + rw[1] + rw[2] + rw[3];
    for (int k = 0; k < choiceCount; k++) {
        float t = rnd(0, rwTotal);
        int rolled = 0;
        for (int i = 0; i < 4; i++) { t -= rw[i]; if (t <= 0) { rolled = i; break; } }
        choiceRarity[k] = choices[k] == UP_DOUBLEPICK ? 3 : rolled;
        recentUp_.push_back(choices[k]);
        if ((int)recentUp_.size() > kRecentUpgrades) recentUp_.erase(recentUp_.begin());
    }
    if (level % 5 == 0 && choiceCount > 0 && choiceRarity[0] == 0) choiceRarity[0] = 1;  // every 5th level: the first card is at least rare
    return true;
}

void Game::openLevelUp() {
    pendingLevels_--;
    if (isWeaponLevel(level - pendingLevels_)) {  // levelup.js openLevelUp: the weapon choice replaces the cards
        openWeaponOffer();
        if (weaponPending) { emit(EvType::LevelUp, playerX, playerY, 16, 1.0f, .82f, .40f, level - pendingLevels_); return; }
    }
    if (!rollChoices()) { playerHp = playerMaxHp; return; }  // everything maxed: just heal
    levelUpPending = true;
    emit(EvType::LevelUp, playerX, playerY, 16, 1.0f, .82f, .40f, level);
}

// levelup.js _renderRerollButton: the luck reroll (luck level 4) comes first and does not use up the normal free one;
// after both, one more for a rewarded ad. Flags reset when the level-up screen closes.
int Game::rerollState() const {
    if (upLevel[UP_LUCK] >= kLuckFreeRerollLevel && !rerollLuckUsed_) return REROLL_LUCK;
    if (!rerollUsed_) return REROLL_FREE;
    return rerollAdUsed_ ? REROLL_USED : REROLL_AD;
}

bool Game::rerollLevelUp(bool adWatched) {
    if (!levelUpPending) return false;
    switch (rerollState()) {
        case REROLL_LUCK: rerollLuckUsed_ = true; break;
        case REROLL_FREE: rerollUsed_ = true; break;
        case REROLL_AD: if (!adWatched) return false; rerollAdUsed_ = true; break;
        default: return false;
    }
    recentUp_.clear();
    return rollChoices();
}

void Game::pickUpgrade(int slot) {
    if (!levelUpPending || slot < 0 || slot >= choiceCount) return;
    const int id = choices[slot];
    upLevel[id]++;
    if (id == UP_DOUBLEPICK) pendingLevels_++;  // grants one more pick round right away
    if (rarityScales(id)) upBonus[id] += kRarityMult[choiceRarity[slot]] - 1.0f;
    if (id == UP_BLADES) { tempTimer[id] = kBladeSeconds; bladeStartWave = wave; }
    else if (kUpgrades[id].temp) tempTimer[id] = kTempBaseDuration + kTempDurationStep * upLevel[UP_DURATION];
    if (id == UP_ARMOR) {
        playerMaxHp = std::min(base::HP_CAP + rb[RB_MAXHP] + skinBonus().maxHp, baseHp() + rb[RB_MAXHP] + skinBonus().maxHp + base::HP_STEP * eff(UP_ARMOR));
        playerHp = std::min(playerMaxHp, playerHp + std::round(base::HP_STEP * kRarityMult[choiceRarity[slot]]));
    }
    if (id >= UP_NUKE_DMG && id <= UP_NUKE_CHARGES) playCue(CUE_POWER);  // levelup.js: nuke upgrades
    levelUpPending = false;
    choiceCount = 0;
    if (id != UP_DOUBLEPICK) rerollUsed_ = rerollAdUsed_ = rerollLuckUsed_ = false;  // closeLevelUp (a double pick reopens without closing)
    if (pendingLevels_ > 0) openLevelUp();
}

}  // namespace neon
