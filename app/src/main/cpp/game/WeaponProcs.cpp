// weaponProcs.js: a small chance for the primary (pistol) bullet to apply the ship skin's effect.
// Bosses and their guards: no stun / pull, half slow. Distances in px.
#include <algorithm>
#include <cmath>
#include "Game.h"

namespace neon {
namespace {
enum Proc { NONE, BLEED, SLOW, POISON, ARC, PULL, BURN, STUN };
struct ProcDef { Proc type; float chance, duration, power, r, g, b; };
constexpr ProcDef kProcs[] = {  // default crimson frost emerald golden void inferno spectral
    {NONE, 0, 0, 0, 0, 0, 0},
    {BLEED, .08f, 2.5f, 5, 1.0f, .30f, .43f},
    {SLOW, .10f, 2.5f, .35f, .63f, .85f, 1.0f},
    {POISON, .08f, 2.5f, 4, .30f, 1.0f, .72f},
    {ARC, .07f, 0, 1.2f, 1.0f, .82f, .40f},
    {PULL, .07f, 1.0f, 0, .61f, .42f, 1.0f},
    {BURN, .10f, 2.0f, 5, 1.0f, .62f, .26f},
    {STUN, .07f, .4f, 0, .88f, .88f, 1.0f}};
void tickStatus(WpStatus& s, float& hp, float& speed, float dt) {
    if (!s.active() || hp <= 0) return;
    if (s.slowT > 0 && (s.slowT -= dt) <= 0 && std::fabs(speed - s.applied) < 1e-6f) speed = s.base;  // only if nobody else changed it
    if (s.dotT > 0) {
        s.dotT -= dt; s.tick -= dt;
        if (s.tick <= 0) { s.tick = .5f; hp -= s.dps * .5f; }
    }
}
}  // namespace

void Game::weaponProcOnHit(const Bullet& b, Enemy* e) {
    if (b.enemy || b.kind != KIND_PRIMARY || skin <= 0 || skin >= 8 || (e ? e->hp : boss.hp) <= 0) return;
    const ProcDef& p = kProcs[skin];
    if (rnd(0, 1) >= p.chance) return;
    const bool isBoss = !e || e->guard;
    const float x = e ? e->x : boss.x, y = e ? e->y : boss.y, k = 2.0f / height;
    WpStatus& s = e ? e->wp : boss.wp;
    float& speed = e ? e->speed : boss.speed;
    if (!s.active()) s.tick = .5f;
    switch (p.type) {
        case BLEED: case POISON: case BURN: s.dotT = p.duration; s.dps = p.power; s.color = skin; break;
        case SLOW:
            if (s.slowT <= 0) { s.base = speed; speed = s.base * (1 - (isBoss ? p.power * .5f : p.power)); s.applied = speed; s.slowT = p.duration; s.color = skin; }
            else s.slowT = std::max(s.slowT, p.duration);
            break;
        case STUN: if (!isBoss) e->frozen = std::max(e->frozen, p.duration); break;
        case PULL: if (!isBoss) spawnBlackHole(x, y, 130, 260, p.duration, 4); break;
        case ARC: {
            float best = 200 * k, *hp = nullptr, ax = 0, ay = 0;
            for (auto& o : enemies) {
                const float d = std::hypot(o.x - x, o.y - y);
                if (&o != e && o.hp > 0 && d < best) { best = d; hp = &o.hp; ax = o.x; ay = o.y; }
            }
            if (e && boss.active && boss.hp > 0 && std::hypot(boss.x - x, boss.y - y) < best) { hp = &boss.hp; ax = boss.x; ay = boss.y; }
            if (hp) { *hp -= b.damage * p.power; emit(EvType::EnemyHit, ax, ay, 8, p.r, p.g, p.b, 0, EV_SILENT); wpArcs.push_back({x, y, ax, ay, .18f, p.r, p.g, p.b}); }
            break;
        }
        default: break;
    }
    emit(EvType::EnemyHit, x, y, 10, p.r, p.g, p.b, 0, EV_SILENT);
    emit(EvType::Cue, x, y, 0, 1, 1, 1, CUE_PROC, p.type);
}

void Game::updateWeaponProcs(float dt) {
    for (size_t i = wpArcs.size(); i-- > 0;) if ((wpArcs[i].t -= dt) <= 0) wpArcs.erase(wpArcs.begin() + i);
    for (auto& e : enemies) {  // _compUpdateBurning (firefly burn)
        if (e.burnT > 0) {
            if (e.hp <= 0) { e.burnT = 0; e.burnD = 0; }
            else {
                e.burnT -= dt; e.burnTick -= dt;
                if (e.burnTick <= 0) { e.burnTick = .5f; e.hp -= e.burnD; if (rnd(0, 1) < .5f) emit(EvType::EnemyHit, e.x, e.y, 4, 1.0f, .62f, .26f, 0, EV_SILENT); }
                if (e.burnT <= 0) e.burnD = 0;
            }
        }
        tickStatus(e.wp, e.hp, e.speed, dt);
    }
    if (boss.active) tickStatus(boss.wp, boss.hp, boss.speed, dt);
}

}  // namespace neon
