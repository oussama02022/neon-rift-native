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
    const int w = secondaryIndex_, c = companionIndex;
    auto R = [&](int i) { return relicOn[i]; };
    synCombos = 0;
    if (w == 4 && c == 7 && R(11)) synCombos |= 1u << SC_DEEPFREEZE;
    if (w == 7 && c == 10 && R(19)) synCombos |= 1u << SC_STORMNET;
    if ((w == 9 || w == 5) && c == 8) synCombos |= 1u << SC_BARRAGE;
    if (w == 2 && c == 11) synCombos |= 1u << SC_PHOENIX;
    if (R(15) && c == 3) synCombos |= 1u << SC_BLOODBANK;
    if (w == 11 && skin == 5) synCombos |= 1u << SC_HORIZON;
    if (w == 10 && c == 9 && R(13)) synCombos |= 1u << SC_MARKSMAN;
    if (c == 4 && R(14)) synCombos |= 1u << SC_IRONWALL;
    synFound |= synCombos;
}

void Game::synergyOnHit(const Bullet& b, Enemy& e) {
    if (!synergyActive() || e.hp <= 0) return;
    const bool gated = e.synCd > 0 || synBudget_ <= 0;
    unsigned src = 0;
    if (b.kind >= KIND_WEAPON && b.kind < KIND_WEAPON + kWeaponCount) src = kSynWeapon[b.kind - KIND_WEAPON];
    else if (b.kind == KIND_COMPANION && companionIndex >= 0 && companionIndex < kCompanionCount) src = kSynComp[companionIndex];
    else if (b.kind == KIND_PRIMARY && skin > 0 && skin < kSkinCount) src = kSynSkin[skin];
    const bool kinetic = !src && (b.kind == KIND_PRIMARY || (b.kind >= KIND_WEAPON && b.kind < KIND_WEAPON + kWeaponCount));  // untagged player rounds (pistol, smg, disc): only shatter frozen enemies
    if (!src && !kinetic) return;
    const float kk = 2.0f / height;
    if (synCombos) {  // named combos (docs/SYNERGY_PLAN.md §6); deterministic, small, capped
        const float cap0 = e.maxHp * kSynCapFrac;
        if ((synCombos >> SC_BARRAGE & 1) && (src & SYN_BLAST) && ++synHits_ % 5 == 0) explode(e.x, e.y, 90, std::min(b.damage * .5f, cap0));  // artillery barrage
        if ((synCombos >> SC_PHOENIX & 1) && (src & SYN_FIRE) && synHeal_ <= 0) { playerHp = std::min(playerMaxHp, playerHp + 1.0f); synHeal_ = .5f; }  // phoenix fire
        if ((synCombos >> SC_BLOODBANK & 1) && ++synHits2_ % 4 == 0) playerHp = std::min(playerMaxHp, playerHp + 2.0f);  // blood bank
        if ((synCombos >> SC_HORIZON & 1) && (src & SYN_GRAV))  // event horizon: a crushing pulse on everything near
            for (auto& o : enemies) if (o.hp > 0 && std::hypot(o.x - e.x, o.y - e.y) < 260 * kk) o.hp -= std::min(b.damage * .15f, o.maxHp * kSynCapFrac);
        if (synCombos >> SC_MARKSMAN & 1) {  // marksman's chain: a crit marks the target, marked targets take +20%
            if (b.crit) e.synMark = 4.0f;
            else if (e.synMark > 0) e.hp -= std::min(b.damage * .2f, cap0);
        }
    }
    if (gated) return;
    const bool frozen = e.frozen > 0, slowed = e.slow > 0 || e.wp.slowT > 0;
    const bool poisoned = e.wp.dotT > 0 && e.wp.color == 3;
    const bool burning = e.burn > 0 || e.burnT > 0 || (e.wp.dotT > 0 && (e.wp.color == 1 || e.wp.color == 6));
    const float k = 2.0f / height, cap = e.maxHp * kSynCapFrac;
    const float x = e.x, y = e.y;
    int rx = 0;  // which reaction fired (cue variant)
    auto done = [&] { e.synCd = kSynCooldown; synBudget_--; if (rx >= 1 && rx <= 6) synFired[rx]++; emit(EvType::Cue, x, y, 0, 1, 1, 1, CUE_SYNERGY, rx); };
    // resonance: 2 items of the same element = +10%, 3 or more = +25% (best element of the hit's source)
    float res = 1;
    for (int t = 0; t < kSynTagCount; t++) if (src & (1u << t)) res = std::max(res, synCount[t] >= 3 ? 1.25f : synCount[t] == 2 ? 1.10f : 1.0f);
    auto extra = [&](float d) { const float v = std::min(d * res, cap); if (v > 0) e.hp -= v; };
    if (frozen && ((src & (SYN_BLAST | SYN_PIERCE)) || kinetic)) {  // 1. shatter
        rx = 1;
        const float dfm = (synCombos >> SC_DEEPFREEZE & 1) ? 1.5f : 1.0f;
        extra(b.damage * .6f * dfm); e.frozen = 0;
        emit(EvType::Explosion, x, y, 46 * dfm, .63f, .85f, 1.0f, 0, EV_SILENT);
        for (auto& o : enemies) if (&o != &e && o.hp > 0 && std::hypot(o.x - x, o.y - y) < 46 * dfm * k) o.hp -= std::min(b.damage * .3f * dfm, o.maxHp * kSynCapFrac);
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
        const int arcs = (synCombos >> SC_STORMNET & 1) ? 4 : 2;
        for (int j = 0; j < arcs; j++) {
            Enemy* nx = nullptr; float best = ((synCombos >> SC_STORMNET & 1) ? 320.0f : 220.0f) * k;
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
