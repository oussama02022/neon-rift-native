// Synergies (docs/SYNERGY_PLAN.md S1+S2): element tags + six status reactions. Deterministic (no RNG), at most kSynPerFrame reactions per
// update, kSynCooldown per enemy, each reaction capped at kSynCapFrac of the victim's max HP. Only normal enemies react.
#include <algorithm>
#include <cmath>
#include "Game.h"

namespace neon {

void Game::synergyRefresh() {
    for (int& c : synCount) c = 0;
    auto add = [&](unsigned m) { for (int t = 0; t < kSynTagCount; t++) if (m & (1u << t)) synCount[t]++; };
    if (secondaryIndex_ >= 0) add(kSynWeapon[secondaryIndex_]);
    for (int i = 0; i < kRelicCount; i++) if (relicOn[i]) add(kSynRelic[i]);
    if (companionIndex >= 0 && companionIndex < kCompanionCount) add(kSynComp[companionIndex]);
    if (skin > 0 && skin < kSkinCount) add(kSynSkin[skin]);
}

void Game::synergyOnHit(const Bullet& b, Enemy& e) {
    if (!synergyActive() || e.hp <= 0 || e.synCd > 0 || synBudget_ <= 0) return;
    unsigned src = 0;
    if (b.kind >= KIND_WEAPON && b.kind < KIND_WEAPON + kWeaponCount) src = kSynWeapon[b.kind - KIND_WEAPON];
    else if (b.kind == KIND_COMPANION && companionIndex >= 0 && companionIndex < kCompanionCount) src = kSynComp[companionIndex];
    else if (b.kind == KIND_PRIMARY && skin > 0 && skin < kSkinCount) src = kSynSkin[skin];
    if (!src) return;
    const bool frozen = e.frozen > 0, slowed = e.slow > 0 || e.wp.slowT > 0;
    const bool poisoned = e.wp.dotT > 0 && e.wp.color == 3;
    const bool burning = e.burn > 0 || e.burnT > 0 || (e.wp.dotT > 0 && (e.wp.color == 1 || e.wp.color == 6));
    const float k = 2.0f / height, cap = e.maxHp * kSynCapFrac;
    const float x = e.x, y = e.y;
    int rx = 0;  // which reaction fired (cue variant)
    auto done = [&] { e.synCd = kSynCooldown; synBudget_--; emit(EvType::Cue, x, y, 0, 1, 1, 1, CUE_SYNERGY, rx); };
    // resonance: 2 items of the same element = +10%, 3 or more = +25% (best element of the hit's source)
    float res = 1;
    for (int t = 0; t < kSynTagCount; t++) if (src & (1u << t)) res = std::max(res, synCount[t] >= 3 ? 1.25f : synCount[t] == 2 ? 1.10f : 1.0f);
    auto extra = [&](float d) { const float v = std::min(d * res, cap); if (v > 0) e.hp -= v; };
    if (frozen && (src & (SYN_BLAST | SYN_PIERCE))) {  // 1. shatter
        rx = 1;
        extra(b.damage * .6f); e.frozen = 0;
        emit(EvType::Explosion, x, y, 46, .63f, .85f, 1.0f, 0, EV_SILENT);
        for (auto& o : enemies) if (&o != &e && o.hp > 0 && std::hypot(o.x - x, o.y - y) < 46 * k) o.hp -= std::min(b.damage * .3f, o.maxHp * kSynCapFrac);
        done(); return;
    }
    if ((frozen || slowed) && (src & SYN_FIRE)) {  // 2. thermal shock
        rx = 2;
        e.frozen = 0; e.slow = 0; e.wp.slowT = 0;
        extra(b.damage * .35f);
        emit(EvType::Explosion, x, y, 55, .9f, .95f, 1.0f, 0, EV_SILENT);
        for (auto& o : enemies) if (&o != &e && o.hp > 0 && std::hypot(o.x - x, o.y - y) < 55 * k) o.hp -= std::min(b.damage * .25f, o.maxHp * kSynCapFrac);
        done(); return;
    }
    if ((frozen || slowed) && (src & SYN_SHOCK)) {  // 3. conduct: two extra arcs
        rx = 3;
        int n = 0, prev = e.uid; float lx = x, ly = y;
        for (int j = 0; j < 2; j++) {
            Enemy* nx = nullptr; float best = 220 * k;
            for (auto& o : enemies) if (o.uid != e.uid && o.uid != prev && o.hp > 0) { const float d = std::hypot(o.x - lx, o.y - ly); if (d < best) { best = d; nx = &o; } }
            if (!nx) break;
            nx->hp -= std::min(b.damage * .5f, nx->maxHp * kSynCapFrac); lx = nx->x; ly = nx->y; prev = nx->uid; n++;
            emit(EvType::EnemyHit, lx, ly, 8, .5f, .8f, 1.0f);
        }
        if (n) { done(); return; }
    }
    if (burning && (src & SYN_SHOCK)) {  // 4. overload
        rx = 4;
        e.burn = 0; e.burnT = 0;
        extra(b.damage * .4f);
        explode(x, y, 50, std::min(b.damage * .4f, e.maxHp * kSynCapFrac));
        done(); return;
    }
    if (poisoned && (src & SYN_FIRE)) {  // 5. toxic flare
        rx = 5;
        e.wp.dotT = 0;
        extra(b.damage * .3f);
        spawnFirePatch(x, y, 55, 2.0f, 6);
        done(); return;
    }
    if ((src & SYN_GRAV) && (burning || poisoned)) {  // 6. collapse: the status spreads to everything near
        rx = 6;
        int n = 0;
        for (auto& o : enemies) if (&o != &e && o.hp > 0 && std::hypot(o.x - x, o.y - y) < 220 * k) { o.burn = std::max(o.burn, 2.0f); n++; }
        if (n) { emit(EvType::Explosion, x, y, 120, .6f, .4f, 1.0f, 0, EV_SILENT); done(); }
    }
}

}  // namespace neon
