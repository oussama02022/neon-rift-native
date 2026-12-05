#include <cassert>
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <string>
#include <vector>
#define private public  // gainXp drives the level-up screen
#include "Game.h"
using namespace neon;
int main() {
    Game g; g.resize(1080, 2400, 1.f); g.start();
    auto pick = [&](int id, int rar) { g.levelUpPending = true; g.choiceCount = 1; g.choices[0] = id; g.choiceRarity[0] = rar; g.pickUpgrade(0); };
    pick(UP_CALIBER, 3);  // legendary permanent: +10%
    assert(std::fabs(g.damageMul() - (1 + base::DMG_STEP * 1.10f)) < 1e-4f);
    pick(UP_MULTISHOT, 3);  // not rarity scaled
    assert(g.multiShot() == 1);
    // level-up pool: never "duration"; double pick only on levels 15, 30, ... (story: endless gives those levels to the weapon choice)
    bool dp = false;
    for (int run = 0; run < 400; run++) {
        g.startStory(1); g.gainXp(g.xpNext);
        while (g.levelUpPending && g.level < 31) {
            for (int i = 0; i < g.choiceCount; i++) {
                assert(g.choices[i] != UP_DURATION);
                if (g.choices[i] == UP_DOUBLEPICK) { assert(g.level % 15 == 0); dp = true; }
            }
            if (g.level % 5 == 0) assert(g.choiceRarity[0] >= 1);
            g.pickUpgrade(0);
            assert(!g.weaponPending);
            if (!g.levelUpPending) g.gainXp(g.xpNext);
        }
    }
    assert(dp);
    // endless: levels 5, 10, 15... open the weapon choice instead of cards
    g.start();
    for (int lv = 2; lv <= 11; lv++) {
        g.gainXp(g.xpNext);
        assert(g.level == lv && g.weaponPending == (lv % 5 == 0) && g.levelUpPending == (lv % 5 != 0));
        if (g.weaponPending) g.pickWeapon(0); else g.pickUpgrade(0);
    }
    // rerolls: one free, then one for an ad; luck 4 adds a first free one; closing the screen resets them
    g.start(); g.gainXp(g.xpNext);
    assert(g.rerollState() == Game::REROLL_FREE && g.rerollLevelUp() && g.levelUpPending);
    assert(g.rerollState() == Game::REROLL_AD && !g.rerollLevelUp() && g.rerollLevelUp(true) && g.rerollState() == Game::REROLL_USED && !g.rerollLevelUp(true));
    g.upLevel[UP_LUCK] = 4; assert(g.rerollState() == Game::REROLL_LUCK && g.rerollLevelUp() && g.rerollState() == Game::REROLL_USED);
    g.pickUpgrade(0); g.upLevel[UP_LUCK] = 0; assert(g.rerollState() == Game::REROLL_FREE && !g.rerollLevelUp());
    std::puts("rarity_test OK");
}
