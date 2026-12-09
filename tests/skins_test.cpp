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
    g.setSkin(SKIN_INFERNO); assert(near(g.damageMul(), dmg + .12f));
    g.setSkin(SKIN_SPECTRAL); assert(near(g.speedMul(), spd + .12f));
    g.setSkin(SKIN_CRIMSON); assert(near(g.critChance(), crit + .05f));
    g.setSkin(SKIN_FROST); assert(g.fireInterval() < iv);
    g.setSkin(SKIN_VOID); assert(g.magnetRadius() > mag);
    g.setSkin(SKIN_EMERALD); assert(near(g.playerMaxHp, hp + 15)); g.start(); assert(near(g.playerMaxHp, hp + 15) && near(g.playerHp, hp + 15));
    // aegis: one hit absorbed, recharges after 18 s
    assert(g.skinAbsorbHit() && g.invuln >= .6f && !g.skinAbsorbHit());
    g.updateSkinAbility(17.9f); assert(!g.skinShield); g.updateSkinAbility(.2f); assert(g.skinShield);
    g.setSkin(SKIN_SPECTRAL); assert(near(g.playerMaxHp, hp));
    assert(g.skinAbsorbHit() && g.skinBoost > 1 && !g.skinAbsorbHit() && near(g.speedMul(), (spd + .12f) * 1.25f));
    g.setSkin(SKIN_CRIMSON); g.playerHp = 10; Enemy e = dummy(0, 0); g.skinOnKill(&e); g.skinOnKill(nullptr); assert(near(g.playerHp, 16));
    // owner 78: the frost nova / void collapse / cinder death specials are gone; void drops a timed black hole instead
    g.setSkin(SKIN_FROST); g.enemies = {dummy(g.playerX, 100)}; g.updateSkinAbility(10); assert(g.enemies[0].frozen == 0);
    g.setSkin(SKIN_VOID); g.enemies = {dummy(g.playerX, 500)}; g.blackHoles.clear(); g.updateSkinAbility(12.9f); assert(g.blackHoles.empty()); g.updateSkinAbility(.2f); assert(g.blackHoles.size() == 1);
    assert(near(g.blackHoles[0].x, g.enemies[0].x));
    // frost freeze proc: only the pistol bullet, ~9%, 1.2 s, then 3 s of immunity (no chain lock); inside a sane band over many hits
    g.setSkin(SKIN_FROST); int froze = 0;
    for (int i = 0; i < 1000; i++) {
        g.enemies = {dummy(0, 1e6f)}; Bullet bl{}; bl.kind = KIND_PRIMARY; bl.enemy = false; bl.damage = 1;
        g.weaponProcOnHit(bl, &g.enemies[0]); froze += g.enemies[0].frozen > 0;
    }
    assert(froze > 50 && froze < 140);
    g.enemies = {dummy(0, 1e6f)}; g.enemies[0].frozen = 0; g.enemies[0].freezeImm = 2; Bullet bl2{}; bl2.kind = KIND_PRIMARY;
    for (int i = 0; i < 300; i++) g.weaponProcOnHit(bl2, &g.enemies[0]); assert(g.enemies[0].frozen == 0);
    // owner 78: spectral ally. A defecting enemy becomes an ally (max 2), hurts the nearest hostile, and expires after 20 s
    g.setSkin(SKIN_SPECTRAL); g.enemies = {dummy(.3f, 500), dummy(.31f, 500), dummy(.32f, 500), dummy(.9f, 500)}; g.allies.clear();
    for (int i = 0; i < 3; i++) g.enemies[i].defect = true;
    g.updateAllies(.016f); assert(g.allies.size() == 2 && g.enemies.size() == 2 && !g.enemies[0].defect);
    g.enemies = {dummy(g.allies[0].x, 500)}; const float hp0 = g.enemies[0].hp; g.updateAllies(.1f); assert(g.enemies[0].hp < hp0);
    for (int i = 0; i < 25 * 60; i++) { g.enemies = {dummy(5, 500)}; g.updateAllies(1.f / 60); } assert(g.allies.empty());
    std::puts("skins_test OK");
}
