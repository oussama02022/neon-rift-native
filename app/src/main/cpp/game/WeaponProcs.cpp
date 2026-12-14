// weaponProcs.js: a small chance for the primary (pistol) bullet to apply the ship skin's effect.
// Bosses and their guards: no stun / pull, half slow. Distances in px.
#include <algorithm>
#include <cmath>
#include "Game.h"

namespace neon {
namespace {
enum Proc { NONE, BLEED, SLOW, POISON, ARC, PULL, BURN, STUN, FREEZE, CONVERT, CHARM, METEOR };  // FREEZE reports as SLOW in the sound cue
struct ProcDef { Proc type; float chance, duration, power, r, g, b; };
constexpr ProcDef kProcs[] = {  // default crimson frost emerald golden void inferno spectral
    {NONE, 0, 0, 0, 0, 0, 0},
    {BURN, .15f, 3.0f, 5, 1.0f, .30f, .43f},          // owner: crimson (rage) ship burns the target (15%, 3 s)
    {FREEZE, .09f, 1.2f, .35f, .63f, .85f, 1.0f},     // owner 78: frost freezes (1.2 s, 9%); bosses only get the old half-strength slow
    {POISON, .15f, 3.5f, 4, .30f, 1.0f, .72f},        // owner 78: green poison 15%, 3.5 s
    {CONVERT, .04f, 0, 2, 1.0f, .82f, .40f},          // owner 78: golden turns a normal enemy gold (4%, at most 2 alive at once)
    {PULL, .06f, 3.0f, 0, .61f, .42f, 1.0f},          // owner: void = a rift (black hole) opens directly on the enemy the bullet hit (6%)
    {METEOR, .08f, 0, 3, 1.0f, .62f, .26f},           // owner: inferno core calls a meteor strike on the enemy that was hit (8%)

    {CHARM, .05f, 0, 0, .88f, .88f, 1.0f}};          // owner: spectral = the enemy the bullet hit may switch sides (5%, one ally at a time)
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
    const bool isBoss = !e;  // owner: guards count as normal enemies; only the real boss gets the reduced effects
    const float x = e ? e->x : boss.x, y = e ? e->y : boss.y, k = 2.0f / height;
    WpStatus& s = e ? e->wp : boss.wp;
    float& speed = e ? e->speed : boss.speed;
    if (!s.active()) s.tick = .5f;
    switch (p.type) {
        case BLEED: case POISON: case BURN: s.dotT = p.duration; s.dps = p.power; s.color = skin; break;
        case FREEZE:
            if (!isBoss) { if (e->frozen <= 0 && e->freezeImm <= 0) { e->frozen = p.duration; e->freezeImm = p.duration + 3.0f; } break; }
            [[fallthrough]];
        case SLOW:
            if (s.slowT <= 0) { s.base = speed; speed = s.base * (1 - (isBoss ? p.power * .5f : p.power)); s.applied = speed; s.slowT = p.duration; s.color = skin; }
            else s.slowT = std::max(s.slowT, p.duration);
            break;
        case CONVERT:
            if (!e || e->golden || e->goldConv || e->owner > 0) break;
            { int n = 0; for (const auto& o : enemies) n += o.goldConv && o.hp > 0; if (n >= (int)p.power) break; }
            e->goldConv = true; emit(EvType::Explosion, x, y, 34, p.r, p.g, p.b, 0, EV_SILENT);
            break;
        case CHARM:
            if (!e || e->golden || e->goldConv || e->owner > 0 || e->ally || !allies.empty()) break;
            for (const auto& o : enemies) if (o.defect) return;
            e->defect = true; break;
        case STUN: if (!isBoss) e->frozen = std::max(e->frozen, p.duration); break;
        case PULL: spawnBlackHole(x, y, 130, 260, p.duration, 4); break;  // owner: void rifts also open on bosses
        case METEOR: { CompStrike st{x, y, .65f, 120, std::max(30.0f, b.damage * 3.0f)}; st.fireR = 85; st.fireDur = 3; st.fireDmg = 10; compStrikes_.push_back(st); break; }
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
    emit(EvType::Cue, x, y, 0, 1, 1, 1, CUE_PROC, p.type == FREEZE ? SLOW : (p.type == CONVERT || p.type == CHARM) ? ARC : p.type);
}

// owner: spectral ally. A charmed enemy leaves `enemies` and stays with the player until it dies (no timer, one at a time). It never charges
// at hostiles: it flees from them, hovers around the player and shoots the nearest hostile from a distance.
void Game::updateAllies(float dt) {
    const float k = 2.0f / height;
    for (size_t i = enemies.size(); i-- > 0;) {
        if (!enemies[i].defect) continue;
        if (enemies[i].hp > 0 && allies.empty()) {
            Enemy a = enemies[i]; a.defect = false; a.ally = true; a.hp = std::min(a.hp, 450.0f); a.maxHp = std::min(a.maxHp, 450.0f);  /* owner: an ally can die (capped health) and then another enemy can be charmed */ a.goldLife = 1e6f; a.goldVx = a.goldVy = 0; a.frozen = 0; a.guard = false; a.shot = .6f;
            allies.push_back(a);
            emit(EvType::Explosion, a.x, a.y, 40, .3f, 1.0f, .55f, 0, EV_SILENT);
            enemies.erase(enemies.begin() + (long)i);
        } else enemies[i].defect = false;
    }
    for (size_t i = allies.size(); i-- > 0;) {
        Enemy& a = allies[i];
        if (a.hp <= 0) { emit(EvType::Explosion, a.x, a.y, 36, .3f, 1.0f, .55f, 0, EV_SILENT); allies.erase(allies.begin() + (long)i); continue; }
        const bool realAi = a.realAi; a.realAi = false;
        Enemy* tgt = nullptr; float best = 1e9f;
        for (auto& e : enemies) { if (e.hp <= 0) continue; const float d = std::hypot(e.x - a.x, e.y - a.y); if (d < best) { best = d; tgt = &e; } }
        if (!realAi) {
        // hover around the player, pushed away from nearby hostiles
        float tx = playerX + std::cos(a.phase += dt * .8f) * 80 * k, ty = playerY + std::sin(a.phase) * 80 * k;
        float fx = 0, fy = 0;
        for (auto& e : enemies) {
            if (e.hp <= 0) continue;
            const float dd = std::hypot(e.x - a.x, e.y - a.y);
            if (dd < 190 * k && dd > .0001f) { const float w = (190 * k - dd) / (190 * k); fx -= (e.x - a.x) / dd * w; fy -= (e.y - a.y) / dd * w; }
        }
        const float sp = std::max(a.speed, .12f) * 1.3f * k;
        float dx = tx - a.x, dy = ty - a.y; const float d0 = std::max(.001f, std::hypot(dx, dy));
        float vx = dx / d0 * sp * std::min(1.0f, d0 / (60 * k)) + fx * sp * 1.4f, vy = dy / d0 * sp * std::min(1.0f, d0 / (60 * k)) + fy * sp * 1.4f;
        const float vm = std::hypot(vx, vy); if (vm > sp * 1.6f) { vx *= sp * 1.6f / vm; vy *= sp * 1.6f / vm; }
        a.x += vx * dt; a.y += vy * dt; a.goldVx = vx; a.goldVy = vy;
        a.shot -= dt;
        if (tgt && best < 460 * k && a.shot <= 0) {  // shoots like a friendly companion bullet at the nearest hostile
            a.shot = .85f;
            const float ang = std::atan2(tgt->y - a.y, tgt->x - a.x), v = 420 * k;
            bullets.push_back({a.x, a.y, std::cos(ang) * v, std::sin(ang) * v, 1.6f, 5.0f, std::max(8.0f, a.bullet), false, KIND_COMPANION});
        }
        }
        for (auto& e : enemies) {  // hostiles near the ally turn on it (touch damage only)
            if (e.hp <= 0 || e.golden) continue;
            const float dd = std::hypot(e.x - a.x, e.y - a.y);
            if (dd < (e.r + a.r) * k) a.hp -= e.touch * .6f * dt;
        }
    }
}

void Game::updateWeaponProcs(float dt) {
    updateAllies(dt);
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
        if (e.freezeImm > 0) e.freezeImm -= dt;
    }
    if (boss.active) tickStatus(boss.wp, boss.hp, boss.speed, dt);
}

}  // namespace neon
