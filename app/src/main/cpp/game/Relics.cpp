// relics.js: in-run drops, the choice of three and the temporary pickups.
#include <algorithm>
#include "Game.h"

namespace neon {

bool Game::pickupRelic(int i) {
    if (i < 0 || i >= kRelicCount || relicOn[i] || relicCount() >= kMaxRelicsPerRun) return false;
    relicOn[i] = true;
    runRelics.push_back(i);
    const float hpBefore = rb[RB_MAXHP];
    addRelicBonus(i, 1);
    if (const float d = rb[RB_MAXHP] - hpBefore; d > 0) { playerMaxHp += d; playerHp = std::min(playerMaxHp, playerHp + d); }
    relicFound = i;
    emit(EvType::LevelUp, playerX, playerY, 40, 1, 1, 1);
    return true;
}

bool Game::offerRelicChoice() {
    if (relicPending || relicOfferT_ > 0 || relicCount() >= kMaxRelicsPerRun) return false;
    bool taken[kRelicCount];
    for (int i = 0; i < kRelicCount; i++) taken[i] = relicOn[i];
    int n = 0;
    while (n < 3) {  // weighted, without replacement
        int total = 0, pick = -1;
        for (int i = 0; i < kRelicCount; i++) if (!taken[i]) total += kRelicWeight[i];
        if (!total) break;
        float x = rnd(0, (float)total);
        for (int i = 0; i < kRelicCount; i++) if (!taken[i]) { pick = i; x -= kRelicWeight[i]; if (x <= 0) break; }
        relicChoices[n++] = pick;
        taken[pick] = true;
    }
    if (!n) return false;
    if (n == 3 && rnd(0, 1) < .5f)  // favour a relic that evolves the current secondary weapon
        for (const EvoDef& e : kEvos) if (e.weapon == secondaryIndex_ && !taken[e.relic]) { relicChoices[2] = e.relic; break; }
    if (n == 1) return pickupRelic(relicChoices[0]);
    relicChoiceCount = n;
    relicOfferT_ = .6f;
    return true;
}

void Game::pickRelic(int slot) {
    if (!relicPending || slot < 0 || slot >= relicChoiceCount) return;
    relicPending = false;
    invuln = std::max(invuln, 1.5f);
    pickupRelic(relicChoices[slot]);
}

void Game::relicDropFromEnemy(int type) {
    if (type != ELITE || relicCount() >= kMaxRelicsPerRun || rnd(0, 1) > kRelicEliteDropChance) return;
    int total = 0;
    for (int i = 0; i < kRelicCount; i++) if (!relicOn[i]) total += kRelicWeight[i];
    if (!total) return;
    float x = rnd(0, (float)total);
    for (int i = 0; i < kRelicCount; i++) if (!relicOn[i] && (x -= kRelicWeight[i]) <= 0) { pickupRelic(i); return; }
}

void Game::relicsEndRun() {
    for (int i : runRelics) { addRelicBonus(i, -1); relicOn[i] = false; }
    runRelics.clear();
    relicPending = false; relicChoiceCount = 0; relicOfferT_ = 0; relicFound = -1;
}

}  // namespace neon
