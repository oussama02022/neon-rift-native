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
    g.setSkin(SKIN_FROST); g.enemies = {dummy(g.playerX, 100)}; g.updateSkinAbility(10); assert(g.enemies[0].frozen >= 1.5f);
    g.setSkin(SKIN_VOID); g.enemies = {dummy(g.playerX, 500)}; g.updateSkinAbility(9); assert(near(g.enemies[0].hp, 500 - base::DMG * g.damageMul() * 3));
    g.setSkin(SKIN_INFERNO); int booms = 0;
    for (int i = 0; i < 500; i++) { g.enemies = {dummy(0, 500)}; g.skinBoomCd = 0; g.skinOnKill(&e); booms += g.enemies[0].hp < 500; }
    assert(booms > 60 && booms < 140);
    std::puts("skins_test OK");
}
