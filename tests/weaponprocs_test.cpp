#include <cassert>
#include <cmath>
#include <cstdio>
#define private public
#include "Game.h"
#undef private
using namespace neon;
static Enemy dummy(float x) { Enemy e{CHASER, x, 0, 1000, 15, .5f, 0, 0, 0, 0, 0}; e.maxHp = 1000; return e; }
static void hit(Game& g, const Bullet& b, Enemy* e) { for (int i = 0; i < 400; i++) g.weaponProcOnHit(b, e); }
int main() {
    Game g; g.resize(1080, 2400, 1.f); g.start();
    Bullet b{0, 0, 1, 0, 1, 4, 20, false, KIND_PRIMARY};
    auto reset = [&](int skin) { g.skin = skin; g.enemies.clear(); g.blackHoles.clear(); g.enemies.push_back(dummy(0)); };
    reset(0); hit(g, b, &g.enemies[0]); assert(!g.enemies[0].wp.active() && g.enemies[0].frozen == 0);
    reset(1); hit(g, b, &g.enemies[0]); assert(g.enemies[0].wp.dps == 5);  // crimson now burns (3 s)
    reset(6); g.compStrikes_.clear(); hit(g, b, &g.enemies[0]); assert(!g.compStrikes_.empty());  // inferno: meteor strike
    reset(2); hit(g, b, &g.enemies[0]); assert(g.enemies[0].frozen > 1.1f && g.enemies[0].speed == .5f);  // owner 78: frost FREEZES (1.2 s)
    reset(2); g.enemies[0].guard = true; hit(g, b, &g.enemies[0]); assert(g.enemies[0].frozen > 1.1f);  // guards freeze like normal enemies
    reset(4); g.enemies.push_back(dummy(.05f)); g.enemies.push_back(dummy(.1f)); g.enemies.push_back(dummy(.15f)); for (auto& en : g.enemies) hit(g, b, &en);  // owner 78: golden converts, max 2 alive
    { int n = 0; for (auto& en : g.enemies) n += en.goldConv; assert(n == 2); }
    reset(4); g.enemies[0].guard = true; hit(g, b, &g.enemies[0]); assert(g.enemies[0].goldConv);  // guards can be converted
    reset(5); hit(g, b, &g.enemies[0]); assert(!g.blackHoles.empty());  // owner: void opens a rift on the enemy the bullet hit
    reset(5); g.enemies[0].guard = true; hit(g, b, &g.enemies[0]); assert(!g.blackHoles.empty());  // guards are normal enemies
    reset(7); g.allies.clear(); hit(g, b, &g.enemies[0]); assert(g.enemies[0].defect);  // owner: spectral charms the enemy that was hit
    g.updateAllies(1.f / 60); assert(g.allies.size() == 1 && g.enemies.empty());
    reset(7); hit(g, b, &g.enemies[0]); g.updateAllies(1.f / 60); assert(g.allies.size() == 1 && !g.enemies[0].defect);  // only one ally at a time
    std::puts("weaponprocs_test OK");
}
