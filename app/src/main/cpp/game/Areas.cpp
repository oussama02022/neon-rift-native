// Game unit: fire patches, black holes and delayed shockwaves. Ported from js/entities/bullet.js
// (spawnFirePatch/updateFirePatches, spawnBlackHole/updateBlackHoles, _bulletShockwaveImmediate). Radii in px.
#include "Game.h"
#include "GameInternal.h"

namespace neon {

void Game::spawnFirePatch(float x, float y, float rPx, float duration, float dmg) {
    firePatches.push_back({x, y, rPx > 0 ? rPx : 50, duration > 0 ? duration : 2.0f, duration > 0 ? duration : 2.0f, dmg > 0 ? dmg : 8, 0});
}

void Game::spawnBlackHole(float x, float y, float rPx, float strengthPx, float duration, float dmg) {
    blackHoles.push_back({x, y, rPx > 0 ? rPx : 220, strengthPx > 0 ? strengthPx : 400, duration > 0 ? duration : 3.0f, duration > 0 ? duration : 3.0f, dmg > 0 ? dmg : 20, 0, 0});
}

void Game::updateAreas(float dt) {
    const float k = 2.0f / height;
    updateWeaponProcs(dt);
    updateSkinAbility(dt);
    for (size_t i = firePatches.size(); i-- > 0;) {
        FirePatch& f = firePatches[i];
        f.life -= dt; f.tick -= dt;
        if (f.tick <= 0 && f.life > 0) {  // burns every 0.4 s
            f.tick = .4f;
            for (auto& e : enemies) if (e.hp > 0 && std::hypot(f.x - e.x, f.y - e.y) < (f.r + e.r) * k) e.hp -= f.dmg;
            if (boss.active && boss.hp > 0 && std::hypot(f.x - boss.x, f.y - boss.y) < (f.r + boss.r) * k) boss.hp -= f.dmg * .35f;
        }
        if (f.life <= 0) firePatches.erase(firePatches.begin() + i);
    }
    for (size_t i = blackHoles.size(); i-- > 0;) {
        BlackHole& bh = blackHoles[i];
        bh.life -= dt; bh.tick -= dt; bh.rot += dt * 3;
        const float R = bh.r * k;
        for (auto& e : enemies) {  // pull: (1 - d/R) * strength px/s towards the centre
            if (e.hp <= 0) continue;
            const float dx = bh.x - e.x, dy = bh.y - e.y, d = std::hypot(dx, dy);
            if (d < R && d > 5 * k) { const float pull = (1 - d / R) * bh.strength * k; e.x += dx / d * pull * dt; e.y += dy / d * pull * dt; }
        }
        if (bh.tick <= 0) {
            bh.tick = .3f;
            for (auto& e : enemies) if (e.hp > 0 && std::hypot(bh.x - e.x, bh.y - e.y) < (bh.r * .5f + e.r) * k) e.hp -= bh.dmg;
            if (boss.active && boss.hp > 0 && std::hypot(bh.x - boss.x, bh.y - boss.y) < (bh.r * .5f + boss.r) * k) boss.hp -= bh.dmg * .35f;
        }
        if (bh.life <= 0) {  // collapse: double damage within 60% radius
            for (auto& e : enemies) if (e.hp > 0 && std::hypot(bh.x - e.x, bh.y - e.y) < (bh.r * .6f + e.r) * k) e.hp -= bh.dmg * 2;
            if (boss.active && boss.hp > 0 && std::hypot(bh.x - boss.x, bh.y - boss.y) < (bh.r * .6f + boss.r) * k) boss.hp -= bh.dmg * 2 * .35f;
            emit(EvType::Explosion, bh.x, bh.y, bh.r * .6f, .6f, .42f, 1.0f);
            blackHoles.erase(blackHoles.begin() + i);
        }
    }
    if (evolved(7)) {  // storm_caller: every 2 s strike the nearest enemy within 280 px for 50
        stormT_ += dt;
        if (stormT_ >= 2.0f) {
            stormT_ = 0;
            int best = -1; float bd = 280;
            for (int i = 0; i < (int)enemies.size(); i++) { if (enemies[i].hp <= 0) continue; const float d = std::hypot(enemies[i].x - playerX, enemies[i].y - playerY) / k; if (d < bd) { bd = d; best = i; } }
            if (best >= 0) { enemies[best].hp -= 50; emit(EvType::EnemyHit, enemies[best].x, enemies[best].y, 10, 1.0f, .9f, .43f); }
        }
    } else stormT_ = 0;
    for (size_t i = shocks.size(); i-- > 0;) {  // delayed shockwave: 350 px, damage falls off to 50% at the edge
        shocks[i].t -= dt;
        if (shocks[i].t > 0) continue;
        const Shock s = shocks[i]; shocks.erase(shocks.begin() + i);
        emit(EvType::Explosion, s.x, s.y, 350, 1.0f, 0, .2f);
        for (auto& e : enemies) {
            if (e.hp <= 0) continue;
            const float d = std::hypot(s.x - e.x, s.y - e.y) / k;
            if (d < 350 + e.r) e.hp -= s.dmg * (1 - std::min(1.0f, d / 350) * .5f);
        }
        if (boss.active && boss.hp > 0) { const float d = std::hypot(s.x - boss.x, s.y - boss.y) / k; if (d < 350 + boss.r) boss.hp -= s.dmg * (1 - std::min(1.0f, d / 350) * .5f) * .35f; }
    }
}

}  // namespace neon
