#pragma once
#include "Canvas2D.h"

namespace art {
// enemyRealistic.js bodies (core types 0..13 in the order of EnemyType). Draws centred at (0,0), +x forward, body radius = 30 units.
// `unit` = pixels per drawing unit (the caller picks it so 30 units = the enemy radius).
void drawEnemy(Canvas2D& cx, int type, const char* colorHex, float unitScale, bool variant = false);
}  // namespace art
