#include <cassert>
#include <cmath>
#include <cstdio>
#include "Game.h"
using namespace neon;
static Enemy dummy(float x) { Enemy e{CHASER, x, 0, 1000, 15, .5f, 0, 0, 0, 0, 0}; e.maxHp = 1000; return e; }
static void hit(Game& g, const Bullet& b, Enemy* e) { for (int i = 0; i < 400; i++) g.weaponProcOnHit(b, e); }
int main() {
    Game g; g.resize(1080, 2400, 1.f); g.start();
    Bullet b{0, 0, 1, 0, 1, 4, 20, false, KIND_PRIMARY};
    auto reset = [&](int skin) { g.skin = skin; g.enemies.clear(); g.blackHoles.clear(); g.enemies.push_back(dummy(0)); };
    reset(0); hit(g, b, &g.enemies[0]); assert(!g.enemies[0].wp.active() && g.enemies[0].frozen == 0);
    reset(1); hit(g, b, &g.enemies[0]); assert(g.enemies[0].wp.dps == 5);
    for (int i = 0; i < 200; i++) g.updateWeaponProcs(1.f / 60);
    assert(std::fabs(g.enemies[0].hp - 987.5f) < 2.6f && !g.enemies[0].wp.active());  // 2.5 s at 5 dps
    reset(2); hit(g, b, &g.enemies[0]); assert(g.enemies[0].frozen > 1.1f && g.enemies[0].speed == .5f);  // owner 78: frost FREEZES (1.2 s)
    reset(2); g.enemies[0].guard = true; hit(g, b, &g.enemies[0]); assert(g.enemies[0].frozen == 0 && std::fabs(g.enemies[0].speed - .4125f) < 1e-5f);  // bosses/guards: half slow only
    for (int i = 0; i < 200; i++) g.updateWeaponProcs(1.f / 60);
    assert(g.enemies[0].speed == .5f);
    reset(4); g.enemies.push_back(dummy(.05f)); g.enemies.push_back(dummy(.1f)); g.enemies.push_back(dummy(.15f)); for (auto& en : g.enemies) hit(g, b, &en);  // owner 78: golden converts, max 2 alive
    { int n = 0; for (auto& en : g.enemies) n += en.goldConv; assert(n == 2); }
    reset(4); g.enemies[0].guard = true; hit(g, b, &g.enemies[0]); assert(!g.enemies[0].goldConv);
    reset(5); hit(g, b, &g.enemies[0]); assert(g.blackHoles.empty());  // owner 78: void no longer pulls from the pistol (timed black hole instead)
    reset(7); hit(g, b, &g.enemies[0]); assert(g.enemies[0].frozen > .3f);
    reset(7); g.enemies[0].guard = true; hit(g, b, &g.enemies[0]); assert(g.enemies[0].frozen == 0);
    reset(7); Bullet w = b; w.kind = KIND_WEAPON + 1; hit(g, w, &g.enemies[0]); assert(g.enemies[0].frozen == 0);
    std::puts("weaponprocs_test OK");
}
