// Story boss table (STORY_BOSSES in js/core/storyConfig.js). `pat` is a BossPat id (GameInternal.h), special id = index.
#pragma once

namespace neon {

struct StoryBossDef {
    const char* id;
    unsigned color;     // 0xRRGGBB
    const char* shape;  // storyBoss.js texture name (drawing is part B)
    int pat;
    float hpMult, speed, bulletDmg;
};
extern const StoryBossDef kStoryBosses[20];

}  // namespace neon
