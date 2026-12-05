// Game unit: meteor shower hazard. Ported from js/systems/hazards.js (gameplay only; the warning circle / falling rock
// drawing and the alert banner belong to the renderer/UI: read `meteors` and `hazAlertPending`).
#include "Game.h"
#include "GameInternal.h"

namespace neon {

namespace {
constexpr int kFirstWave = 6;
constexpr float kWarnTime = 1.3f, kFallTime = .5f, kImpactFx = .45f;
constexpr size_t kMaxActive = 9;
}  // namespace

void Game::hazardsReset() {
    hazNextWave_ = kFirstWave; hazAlert_ = 0; hazLeft_ = 0; hazSpawnT_ = 0; hazGap_ = .9f;
    hazPvx_ = hazPvy_ = 0; hazLx_ = playerX; hazLy_ = playerY;
    meteors.clear(); hazAlertPending = false;
}

void Game::hazardsOnWave(int w) {  // called at the start of every wave
    if (w < kFirstWave || w < hazNextWave_) return;
    if (w % 10 == 0) { hazNextWave_ = w + 1; return; }  // boss wave: postponed
    hazNextWave_ = w + 3 + (rnd(0, 1) < .5f ? 1 : 0);  // every 3 or 4 waves
    hazLeft_ += std::min(8 + (int)std::floor(w * .5f), 20);
    hazGap_ = std::max(.5f, 1.0f - w * .01f);
    hazSpawnT_ = 2.6f;   // grace after the wave alert
    hazAlert_ = 2.1f;
}

bool Game::spawnMeteor() {
    size_t own = 0;
    for (const Meteor& o : meteors) own += !o.extra;
    if (own >= kMaxActive) return false;
    const float k = 2.0f / height, aspect = (float)width / height;
    float tx, ty;
    const float r = rnd(0, 1);
    bool placed = false;
    tx = ty = 0;
    if (r < .40f) {  // near the player, leading its movement
        tx = playerX + hazPvx_ * .7f + rnd(-110, 110) * k; ty = playerY + hazPvy_ * .7f + rnd(-110, 110) * k; placed = true;
    } else if (r < .75f && !enemies.empty()) {  // above a random on-screen enemy
        for (int tries = 0; tries < 6 && !placed; tries++) {
            const Enemy& e = enemies[(size_t)rnd(0, (float)enemies.size() - .001f)];
            if (e.hp > 0 && std::fabs(e.x - playerX) < aspect && std::fabs(e.y - playerY) < 1.0f) { tx = e.x + rnd(-30, 30) * k; ty = e.y + rnd(-30, 30) * k; placed = true; }
        }
    }
    if (!placed) { tx = playerX + rnd(-aspect * .9f, aspect * .9f); ty = playerY + rnd(-.9f, .9f); }  // random on screen (W*0.45 each side)
    Meteor m{tx, ty, rnd(58, 78), 0, false, false, (rnd(0, 1) < .5f ? -1.0f : 1.0f) * rnd(.35f, .6f), -1.0f};
    meteors.push_back(m);
    playCue(CUE_METEOR_WARN);
    return true;
}

void Game::meteorImpact(Meteor& m) {
    const float k = 2.0f / height;
    m.hit = true; m.t = kWarnTime;
    emit(EvType::Explosion, m.x, m.y, m.r, 1.0f, .70f, .28f);
    if (m.extra) { extraMeteorImpact(m); return; }
    const float eDmg = 70 + wave * 5;
    for (auto& e : enemies) {
        if (e.hp <= 0) continue;
        const float rr = (m.r + e.r) * k, dx = e.x - m.x, dy = e.y - m.y;
        if (dx * dx + dy * dy < rr * rr) e.hp -= eDmg;
    }
    if (boss.active && boss.hp > 0) {
        const float rr = (m.r + boss.r) * k, dx = boss.x - m.x, dy = boss.y - m.y;
        if (dx * dx + dy * dy < rr * rr) boss.hp -= eDmg * .3f;
    }
    if (playerHp > 0) {
        const float rr = (m.r + 16 * .6f) * k, dx = playerX - m.x, dy = playerY - m.y;
        if (dx * dx + dy * dy < rr * rr) hurtPlayer(std::min(30.0f, 10 + wave * .8f));
    }
}

void Game::updateHazards(float dt) {
    if (storyLevel != 0) return;  // endless mode only
    if (dt > 0) {  // smoothed player velocity (world units/s) to lead the first meteors
        hazPvx_ += ((playerX - hazLx_) / dt - hazPvx_) * .15f;
        hazPvy_ += ((playerY - hazLy_) / dt - hazPvy_) * .15f;
        if (std::fabs(playerX - hazLx_) > 300 * 2.0f / height || std::fabs(playerY - hazLy_) > 300 * 2.0f / height) hazPvx_ = hazPvy_ = 0;
        hazLx_ = playerX; hazLy_ = playerY;
    }
    if (hazAlert_ > 0) { hazAlert_ -= dt; if (hazAlert_ <= 0) { hazAlertPending = true; playCue(CUE_METEOR_ALERT); } }  // UI shows "METEOR SHOWER!" then clears the flag
    if (hazLeft_ > 0) {
        hazSpawnT_ -= dt;
        if (hazSpawnT_ <= 0) {
            if (spawnMeteor()) { hazLeft_--; hazSpawnT_ = hazGap_ * rnd(.7f, 1.3f); }
            else hazSpawnT_ = .2f;
        }
    }
    for (size_t i = meteors.size(); i-- > 0;) {
        Meteor& m = meteors[i];
        m.t += dt;
        if (!m.fallSfx && m.t >= kWarnTime - kFallTime) { m.fallSfx = true; if (!m.extra) playCue(CUE_METEOR_FALL); }
        if (!m.hit && m.t >= kWarnTime) meteorImpact(m);
        if (m.hit && m.t >= kWarnTime + kImpactFx) meteors.erase(meteors.begin() + i);
    }
}

}  // namespace neon
