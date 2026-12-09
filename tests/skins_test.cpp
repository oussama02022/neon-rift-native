#include <cassert>
#include <cmath>
#include <cstdio>
#include "Game.h"
using namespace neon;
static bool near(float a, float b) { return std::fabs(a - b) < 1e-3f; }
static Enemy dummy(float x, float hp) { Enemy e{CHASER, x, 0, hp, 15, 0, 0, 0, 0, 0, 0}; e.maxHp = hp; return e; }
int main() {
    Game g; g.resize(1080, 2400, 1.f); g.start();
    const float dmg = g.damageMul(), spd = g.speedMul(), crit = g.critChance(), iv = g.fireInterval(), mag = g.magnetRadius(), hp = g.playerMaxHp;
    // no passive bonuses, shield, phase shift or kill-heal any more
    for (int k = 0; k < 8; k++) { g.setSkin(k); assert(near(g.damageMul(), dmg) && near(g.speedMul(), spd) && near(g.critChance(), crit) && near(g.fireInterval(), iv) && near(g.magnetRadius(), mag) && near(g.playerMaxHp, hp)); assert(!g.skinAbsorbHit()); }
    // owner 78: the frost nova / void collapse / cinder death specials are gone; void drops a timed black hole instead
    g.setSkin(SKIN_FROST); g.enemies = {dummy(g.playerX, 100)}; g.updateSkinAbility(10); assert(g.enemies[0].frozen == 0);
    g.setSkin(SKIN_VOID); g.enemies = {dummy(g.playerX, 500)}; g.blackHoles.clear(); g.updateSkinAbility(20); assert(g.blackHoles.empty());  // owner: no timed black hole any more (bullet proc)
    // frost freeze proc: only the pistol bullet, ~9%, 1.2 s, then 3 s of immunity (no chain lock); inside a sane band over many hits
    g.setSkin(SKIN_FROST); int froze = 0;
    for (int i = 0; i < 1000; i++) {
        g.enemies = {dummy(0, 1e6f)}; Bullet bl{}; bl.kind = KIND_PRIMARY; bl.enemy = false; bl.damage = 1;
        g.weaponProcOnHit(bl, &g.enemies[0]); froze += g.enemies[0].frozen > 0;
    }
    assert(froze > 50 && froze < 140);
    g.enemies = {dummy(0, 1e6f)}; g.enemies[0].frozen = 0; g.enemies[0].freezeImm = 2; Bullet bl2{}; bl2.kind = KIND_PRIMARY;
    for (int i = 0; i < 300; i++) g.weaponProcOnHit(bl2, &g.enemies[0]); assert(g.enemies[0].frozen == 0);
    // owner: spectral ally. One at a time, lives until it dies, shoots a friendly bullet at a hostile in range, never charges at them
    g.setSkin(SKIN_SPECTRAL); g.enemies = {dummy(.3f, 500), dummy(.31f, 500)}; g.allies.clear();
    g.enemies[0].defect = g.enemies[1].defect = true;
    g.updateAllies(.016f); assert(g.allies.size() == 1 && g.enemies.size() == 1 && !g.enemies[0].defect);
    g.enemies = {dummy(g.allies[0].x + .05f, 500)}; g.bullets.clear(); g.allies[0].shot = 0; g.updateAllies(.016f);
    { bool fr = false; for (auto& b : g.bullets) fr |= !b.enemy; assert(fr); }
    for (int i = 0; i < 40 * 60; i++) { g.enemies = {dummy(5, 500)}; g.updateAllies(1.f / 60); } assert(g.allies.size() == 1);  // no timer
    g.allies[0].hp = 0; g.updateAllies(.016f); assert(g.allies.empty());
    std::puts("skins_test OK");
}
