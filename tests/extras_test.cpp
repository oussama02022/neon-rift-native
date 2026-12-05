#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "Game.h"
using namespace neon;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); std::exit(1); } } while (0)
static Game fresh(int seed) { Game g(seed); g.resize(1080, 2400, 1.f); g.start(); g.enemies.clear(); g.pickups.clear(); return g; }
int main() {
    int seen[6] = {};
    for (int s = 1; s < 400; s++) {
        Game g = fresh(s);
        g.wave = 4; g.extrasOnWave();
        if (g.extraEvent < 0) continue;
        CHECK(g.extraEvent <= XE_AMBUSH);  // meteor from wave 6, hunt from wave 8
        g.extrasOnWave();                  // never two events in a row
        CHECK(g.extraEvent == -1);
        g = fresh(s); g.wave = 27; g.extrasOnWave();
        const int ev = g.extraEvent;
        if (ev < 0) continue;
        seen[ev]++;
        if (ev == XE_SUPPLY) CHECK(g.pickups.size() == 3);
        if (ev == XE_AMBUSH) CHECK(g.enemies.size() == 14);
        if (ev == XE_HUNT) CHECK(g.enemies.size() == 3 && g.enemies[0].xDrop);
        if (ev == XE_METEOR) { for (int i = 0; i < 90; i++) g.update(1.f / 60); CHECK(!g.meteors.empty()); }
    }
    for (int i = 0; i < 6; i++) CHECK(seen[i] > 0);
    Game g = fresh(3);
    g.wave = 5; g.extrasOnWave(); CHECK(g.extraEvent == -1);  // boss-style waves are skipped
    g.goldTimer = 0; g.update(1.f / 60);
    int gi = -1;
    for (int i = 0; i < (int)g.enemies.size(); i++) if (g.enemies[i].golden) gi = i;
    CHECK(gi >= 0 && g.enemies[gi].maxHp == 140 + 5 * 16 && g.enemies[gi].touch == 0 && g.goldTimer >= 150);
    const float shards = g.shards;
    g.enemies[gi].hp = 0; g.update(1.f / 60);
    CHECK(g.shards >= shards + 5.25f - 1e-3f && g.pickups.size() >= 3);
    g = fresh(4); g.wave = 5; g.goldTimer = 0; g.update(1.f / 60);
    for (auto& e : g.enemies) if (e.golden) e.goldLife = .01f;
    g.update(1.f / 60);
    for (auto& e : g.enemies) CHECK(!e.golden);  // escaped
    std::puts("extras_test OK");
}
