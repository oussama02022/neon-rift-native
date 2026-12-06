// Canvas2D + enemy art: every enemy draws something inside its cell, fills are anti-aliased, clip/gradients behave.
#include <cstdio>
#include <vector>
#include "ArtAtlas.h"
#include "Canvas2D.h"
#include "EnemyArt.h"
using namespace art;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
int main() {
    { Canvas2D c(32, 32); c.fillStyle = "#ff0000"; c.beginPath(); c.arc(16, 16, 8.5f, 0, 6.2832f); c.fill();
      const auto& p = c.pixels(); CHECK(p[(16 * 32 + 16) * 4 + 3] > .99f); CHECK(p[(2 * 32 + 2) * 4 + 3] == 0);
      const float edge = p[(16 * 32 + 24) * 4 + 3]; CHECK(edge > 0.01f && edge < 1); }
    { Canvas2D c(32, 32); c.save(); c.beginPath(); c.rect(0, 0, 16, 32); c.clip(); c.fillStyle = "#00ff00"; c.fillRect(0, 0, 32, 32); c.restore();
      CHECK(c.pixels()[(10 * 32 + 4) * 4 + 3] > .99f); CHECK(c.pixels()[(10 * 32 + 28) * 4 + 3] == 0); }
    { Canvas2D c(32, 32); auto g = c.createLinearGradient(0, 0, 32, 0); g->addColorStop(0, "#000000"); g->addColorStop(1, "#ffffff"); c.fillStyle = g; c.fillRect(0, 0, 32, 32);
      CHECK(c.pixels()[(5 * 32 + 2) * 4] < c.pixels()[(5 * 32 + 29) * 4]); }
    { Canvas2D c(32, 32); c.strokeStyle = "#ffffff"; c.lineWidth = 4; c.beginPath(); c.moveTo(4, 16); c.lineTo(28, 16); c.stroke(); CHECK(c.pixels()[(16 * 32 + 16) * 4 + 3] > .99f); CHECK(c.pixels()[(8 * 32 + 16) * 4 + 3] == 0); }
    { static const char* col = "#52f7ff"; for (int i = 0; i < 14; i++) { Canvas2D c(128, 128); c.translate(64, 64); drawEnemy(c, i, col, 128 / 180.f);
        float sum = 0; for (int k = 3; k < 128 * 128 * 4; k += 4) sum += c.pixels()[k]; CHECK(sum > 200.f);
        for (int x = 0; x < 128; x++) { CHECK(c.pixels()[(x) * 4 + 3] < .05f); } } }
    { std::vector<uint8_t> a(1408 * 1408 * 4, 0); renderAtlasCells(a.data(), 128, 11, false); size_t nz = 0; for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) nz += a[((size_t)y * 1408 + x) * 4 + 3] > 0; CHECK(nz > 300); for (int i = 0; i < 55; i++) { if (i > 14 && i < 47) continue; int mx = 0, bx0 = (i % 11) * 128, by0 = (i / 11) * 128;  // no art may touch the cell border (tight +-60 / +-50 unit cells)
            for (int k = 0; k < 128; k++) for (int e : {0, 127}) { mx = std::max(mx, (int)a[((size_t)(by0 + e) * 1408 + bx0 + k) * 4 + 3]); mx = std::max(mx, (int)a[((size_t)(by0 + k) * 1408 + bx0 + e) * 4 + 3]); }
            CHECK(mx <= 6); }
        for (int i : {14, 47, 50, 54}) { size_t n2 = 0; int cx = (i % 11) * 128, cy = (i / 11) * 128; for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) n2 += a[((size_t)(cy + y) * 1408 + cx + x) * 4 + 3] > 0; CHECK(n2 > 500); } }
    std::printf(fails ? "art_test FAILED\n" : "art_test OK\n");
    return fails ? 1 : 0;
}
