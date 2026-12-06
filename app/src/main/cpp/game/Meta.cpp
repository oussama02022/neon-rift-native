// meta.js permanent upgrades (shop): effects, caps and the head-start. Levels are pushed by the app (setMeta).
#include "Game.h"

#include <algorithm>
#include <cmath>

namespace neon {

void Game::setMeta(const int* levels, int n) {
    static const int kMax[kMetaCount] = {10, 10, 10, 10, 10, 5, 3, 5, 1, 10, 10, 10, 10, 10, 10, 8, 8, 10, 8};
    for (int i = 0; i < kMetaCount; i++) metaLvl[i] = i < n ? std::max(0, std::min(levels[i], kMax[i])) : 0;
}

float Game::metaEff(int id) const {
    const float l = (float)metaLvl[id];
    switch (id) {
        case M_VITALITY: return l * 10;
        case M_PRECISION: return l * .0375f;
        case M_AGILITY: return l * .0225f;
        case M_WISDOM: return l * .03f;       // metaGetXpBonus
        case M_MAGNET: return l * .05f;
        case M_HEADSTART: return l;
        case M_NUKESTART: return l;
        case M_DROPLUCK: return std::min(5.0f, l) * .06f;
        case M_LOOTXP: return l * .04f;
        case M_LOOTSHARD: return l * .05f;
        case M_LOOTHEAL: return l * .01f;
        case M_LOOTRARE: return l * .02f;
        case M_LOOTNUKE: return l * .06f;
        case M_RANGE: return l * .03f;        // metaGetRangeMul - 1
        case M_BULLETSPEED: return l * .02f;
        case M_FIRERATE: return l * .015f;
        case M_CRIT: return l * .004f;
        case M_ARMOR: return std::min(.10f, l * .01f);
        default: return 0;
    }
}

float Game::shardKillMul() const {
    static const float kDiff[3] = {1.0f, 1.4f, 2.0f};
    const float relic = 1.0f + rb[RB_SHARD], midas = skin == 4 ? 1.25f : 1.0f;  // skin 4 = golden
    const float ng = storyLevel > 0 && ngPlus > 0 ? 1.5f : 1.0f;
    const float diff = chal.active ? 1.0f : kDiff[std::max(0, std::min(difficulty, 2))];
    return metaShardMul() * relic * midas * ng * diff;
}

}  // namespace neon
