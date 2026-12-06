#pragma once
#include "Canvas2D.h"

namespace art {
// Player ships (core/skinRenderers.js, 8 skins: default crimson frost emerald golden void inferno spectral) with extra HD detail.
// Drawn around (0,0), nose toward +x, ~+-44 units; `unitScale` = pixels per unit (cell/128).
void drawShip(Canvas2D& cx, int skin, float unitScale);
}  // namespace art
