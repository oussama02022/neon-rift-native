// Helpers shared by the Game*.cpp units (internal; not part of the public Game API).
#pragma once

#include <algorithm>
#include <cmath>

#include "Game.h"

namespace neon {

inline bool isStoryType(int t) { return t >= GRUNT && t <= HEALER2; }  // isStoryEnemy: the types of STORY_ENEMY_TYPES

// setTimeout replacements (Boss::delayed kinds)
enum DelayedKind { DL_RADIAL, DL_RING_SPIRAL, DL_SHOOT, DL_EXPLODE, DL_TELE_VOLLEY, DL_BURST_AIM, DL_LASER, DL_SPEED_DIV,
                   DL_SWARM, DL_GUARDS, DL_LANCE_START,
                   // storyBoss.js closures (StoryBosses.cpp)
                   DS_RADIAL = 100, DS_AIMED, DS_SHOOT, DS_LASER, DS_BURST, DS_TELE_VOLLEY, DS_ERUPT, DS_DIM_SHIFT, DS_INFERNO, DS_PAT };

// boss.js attack patterns (index = Boss::pat)
enum BossPat { P_RADIAL, P_AIMED3, P_SPIRAL, P_SHOTGUN, P_CROSS, P_RING, P_RADIAL12, P_HOMING, P_AIMED5, P_MINIONS, P_TELEPORT, P_FINAL,
               P_BURST_RAPID, P_PINWHEEL, P_WALL, P_SPIRAL_IN, P_SHOCKWAVE, P_LASER_LINES, P_TWIN_SPIRAL };

inline bool shieldActive(int companionIndex) { return kCompanions[companionIndex].behavior == 4; }

}  // namespace neon
