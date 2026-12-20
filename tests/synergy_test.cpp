// Synergies (docs/SYNERGY_PLAN.md S1+S2): tags, the six reactions, cooldown, cap, gating.
#include <cassert>
#include <cstdio>
#include "Game.h"
using namespace neon;

static Enemy* spawn(Game& g, float x, float y) {
    g.enemies.clear();
    Enemy e{}; e.type = GRUNT; e.x = x; e.y = y; e.hp = e.maxHp = 1000; e.r = 14; e.uid = 900 + (int)g.enemies.size();
    g.enemies.push_back(e);
    return &g.enemies[0];
}
static Bullet mk(int kind, float dmg) { Bullet b{}; b.kind = kind; b.damage = dmg; b.life = 1; return b; }

int main() {
    Game g(7); g.resize(2400, 1080, 2.75f); g.start();
    // gating: off by default
    assert(!g.synergyOn && !g.synergyActive());
    g.synergyOn = true; assert(g.synergyActive());
    g.storyLevel = 1; assert(!g.synergyActive()); g.storyLevel = 0;
    // tags: rift + void ship = 2 gravity
    g.setSecondary(11); g.skin = 5; g.synergyRefresh();
    assert(g.synCount[5] == 2);
    // 1. shatter: frozen + blast hit
    g.synBudget_ = 6;
    Enemy* e = spawn(g, 0, 0); e->frozen = 2;
    g.synergyOnHit(mk(KIND_WEAPON + 9, 100), *e);
    assert(e->hp < 1000 && e->frozen == 0 && e->synCd > 0);
    // cooldown: a second hit inside the cooldown does nothing
    const float hp1 = e->hp; e->frozen = 2; g.synergyOnHit(mk(KIND_WEAPON + 9, 100), *e); assert(e->hp == hp1);
    // cap: huge damage is limited to 25% of max HP
    e = spawn(g, 0, 0); e->frozen = 2; g.synergyOnHit(mk(KIND_WEAPON + 9, 1e6f), *e); assert(e->hp >= 1000 * (1 - kSynCapFrac) - .01f);
    // 2. thermal shock: slowed + fire
    e = spawn(g, 0, 0); e->slow = 2; g.synergyOnHit(mk(KIND_WEAPON + 2, 100), *e); assert(e->slow == 0 && e->hp < 1000);
    // 4. overload: burning + shock
    e = spawn(g, 0, 0); e->burn = 2; g.synergyOnHit(mk(KIND_WEAPON + 7, 100), *e); assert(e->burn == 0 && e->hp < 1000);
    // 3. conduct: arcs to neighbours
    e = spawn(g, 0, 0); e->slow = 2; { Enemy o = *e; o.uid = 7; o.x = .05f; o.hp = o.maxHp = 1000; g.enemies.push_back(o); e = &g.enemies[0]; }
    g.synergyOnHit(mk(KIND_WEAPON + 7, 100), *e); assert(g.enemies[1].hp < 1000);
    // 6. collapse: gravity hit on a burning enemy spreads the burn
    e = spawn(g, 0, 0); e->burn = 2; { Enemy o = *e; o.uid = 8; o.x = .05f; o.burn = 0; o.hp = o.maxHp = 1000; g.enemies.push_back(o); e = &g.enemies[0]; }
    g.synergyOnHit(mk(KIND_WEAPON + 11, 100), g.enemies[0]); assert(g.enemies[1].burn > 0);
    // per-frame budget
    g.synBudget_ = 0; e = spawn(g, 0, 0); e->frozen = 2; g.synergyOnHit(mk(KIND_WEAPON + 9, 100), *e); assert(e->hp == 1000);
    // a plain enemy with no status takes nothing extra
    g.synBudget_ = 6; e = spawn(g, 0, 0); g.synergyOnHit(mk(KIND_WEAPON + 9, 100), *e); assert(e->hp == 1000);
    // named combos
    g.start(); g.synergyOn = true; g.setSecondary(4); g.companionIndex = 7; g.pickupRelic(11); g.synergyRefresh();
    assert(g.synCombos & (1u << SC_DEEPFREEZE) && (g.synFound & (1u << SC_DEEPFREEZE)));
    g.synBudget_ = 6; e = spawn(g, 0, 0); e->frozen = 2; g.synergyOnHit(mk(KIND_WEAPON + 5, 100), *e); const float dfHp = e->hp;
    g.start(); g.synergyOn = true; g.synBudget_ = 6; e = spawn(g, 0, 0); e->frozen = 2; g.synergyOnHit(mk(KIND_WEAPON + 5, 100), *e); assert(dfHp < e->hp);  // deep freeze hits harder than plain shatter
    g.start(); g.synergyOn = true; g.setSecondary(10); g.companionIndex = 9; g.pickupRelic(13); g.synergyRefresh(); assert(g.synCombos & (1u << SC_MARKSMAN));
    g.synBudget_ = 6; e = spawn(g, 0, 0); Bullet cb = mk(KIND_WEAPON + 10, 100); cb.crit = true; g.synergyOnHit(cb, *e); assert(e->synMark > 3);
    g.synergyOnHit(mk(KIND_WEAPON + 10, 100), *e); assert(e->hp < 1000);
    g.start(); g.synergyOn = true; g.setSecondary(2); g.companionIndex = 11; g.synergyRefresh(); assert(g.synCombos & (1u << SC_PHOENIX));
    g.playerHp = 10; e = spawn(g, 0, 0); g.synergyOnHit(mk(KIND_WEAPON + 2, 10), *e); assert(g.playerHp > 10);
    // iron wall: the aegis companion throws a blocked bolt back as a player bolt
    g.start(); g.synergyOn = true; g.companionIndex = 4; g.companionOn = true; g.pickupRelic(14); g.synergyRefresh(); assert(g.synCombos & (1u << SC_IRONWALL));
    for (int i = 0; i < 30; i++) g.update(1.0f / 60);  // let the companion settle
    g.bullets.clear();
    { Bullet eb{}; eb.x = g.playerX + .3f; eb.y = g.playerY; eb.vx = -.3f; eb.vy = 0; eb.life = 2; eb.r = 5; eb.damage = 10; eb.enemy = true; g.bullets.push_back(eb); }
    bool reflected = false;
    for (int i = 0; i < 30 && !reflected; i++) { g.update(1.0f / 60); for (const Bullet& b : g.bullets) if (!b.enemy && b.kind == KIND_COMPANION && b.vx > 0 && b.damage >= 15) reflected = true; }
    assert(reflected);
    std::puts("synergy_test OK");
}
