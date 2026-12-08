#include "ArtAtlas.h"

#include <cstring>
#include <vector>

#include "Canvas2D.h"
#include "EnemyArt.h"
#include "ShipArt.h"

namespace art {
namespace {
void blit(uint8_t* atlas, int atlasW, int cx, int cy, const std::vector<uint8_t>& src, int cell) {
    for (int y = 0; y < cell; y++) std::memcpy(atlas + ((size_t)(cy * cell + y) * atlasW + cx * cell) * 4, &src[(size_t)y * cell * 4], (size_t)cell * 4);
}
}  // namespace

void renderAtlasCells(uint8_t* rgba, int cell, int cellsPerRow, bool premultiplied) {
    const int atlasW = cell * cellsPerRow;
    // enemy_0..13 (EnemyType order). Colours = ENEMY_TYPES[*].color. 30 art units = enemy radius r; a cell spans +-3r = 90 units.
    static const char* kEnemyColor[14] = {"#52f7ff", "#4dffb8", "#52f7ff", "#c77dff", "#ff9f43", "#ff5c33", "#ffd166", "#ff7a00", "#ff4d6d", "#9b6cff", "#7dffb0", "#ffffff", "#ff00ff", "#ff6ec7"};
    std::vector<uint8_t> buf((size_t)cell * cell * 4);
    for (int i = 0; i < 14; i++) {
        Canvas2D c(cell, cell);
        c.translate(cell * .5f, cell * .5f);
        drawEnemy(c, i, kEnemyColor[i], cell / 120.0f);
        c.toRGBA8(buf.data(), premultiplied);
        blit(rgba, atlasW, i % cellsPerRow, i / cellsPerRow, buf, cell);
    }
    // player (14 = fallback ship): +-64 units per cell. The skin_* cells (47..54) now come from the designed PNG sprites (tools/make_ship_sprites.py).
    for (int k = -1; k < 0; k++) {
        const int idx = k < 0 ? 14 : 47 + k;
        Canvas2D c(cell, cell);
        c.translate(cell * .5f, cell * .5f);
        drawShip(c, k < 0 ? 0 : k, cell / 100.0f);
        c.toRGBA8(buf.data(), premultiplied);
        blit(rgba, atlasW, idx % cellsPerRow, idx / cellsPerRow, buf, cell);
    }
}
}  // namespace art
