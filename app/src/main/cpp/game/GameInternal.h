// Helpers shared by the Game*.cpp units (internal; not part of the public Game API).
#pragma once

#include <algorithm>
#include <cmath>

#include "Game.h"

namespace neon {

inline bool isStoryType(int t) { return t >= GRUNT && t <= HEALER2; }  // isStoryEnemy: the types of STORY_ENEMY_TYPES

// boss.js attack patterns (index = Boss::pat)
enum BossPat { P_RADIAL, P_AIMED3, P_SPIRAL, P_SHOTGUN, P_CROSS, P_RING, P_RADIAL12, P_HOMING, P_AIMED5, P_MINIONS, P_TELEPORT, P_FINAL,
               P_BURST_RAPID, P_PINWHEEL, P_WALL, P_SPIRAL_IN, P_SHOCKWAVE, P_LASER_LINES, P_TWIN_SPIRAL };

inline bool shieldActive(int companionIndex) { return kCompanions[companionIndex].behavior == 4; }

}  // namespace neon
