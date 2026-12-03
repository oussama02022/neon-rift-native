// Helpers shared by the Game*.cpp units (internal; not part of the public Game API).
#pragma once

#include <algorithm>
#include <cmath>

#include "Game.h"

namespace neon {

inline bool shieldActive(int companionIndex) { return kCompanions[companionIndex].behavior == 4; }

}  // namespace neon
