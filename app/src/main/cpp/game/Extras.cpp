// systems/extras.js: special wave events (frenzy, gold rush, supply drop, ambush, meteor shower, titan hunt) and the
// golden enemy. (The ground power-ups of the same file live in Orbs.cpp.) Distances in px; k converts to world units.
#include <algorithm>
#include <cmath>
#include "Game.h"

namespace neon {
namespace {
constexpr float kTau = 6.28318530718f, kGoldLife = 20, kPlayerR = 16;
}

void Game::extrasReset() {  // _resetIfNewRun (the golden spawn timer X.g.timer is not reset by the original)
    extraEvent = -1; extraLastWave = 0; extraMeteors_ = 0; extraMeteorT_ = 0;
}

void Game::extrasBanner(int id) { extraBannerId = id; extraBannerSeq++; }

// _rollEvent, called at the start of every wave
void Game::extrasOnWave() {
    extraEvent = -1;
    if (storyLevel != 0 || dailyMutator >= 0 || chal.active) return;
    const int w = wave;
    if (w < 3 || w % 5 == 0 || w - extraLastWave < 2) return;
    if (rnd(0, 1) > .32f) return;
    int pool[6] = {XE_FRENZY, XE_GOLD, XE_SUPPLY}, n = 3;
    if (w >= 4) pool[n++] = XE_AMBUSH;
    if (w >= 6) pool[n++] = XE_METEOR;
    if (w >= 8) pool[n++] = XE_HUNT;
    extraEvent = pool[std::min(n - 1, (int)rnd(0, (float)n))];
    extraLastWave = w;
    const float k = 2.0f / height, ring = (std::max(width, height) * .6f + 70) * k;
    if (extraEvent == XE_FRENZY) { spawnLeft += 12; spawnTimer_ = .1f; }
    else if (extraEvent == XE_GOLD) spawnLeft += 4;
    else if (extraEvent == XE_AMBUSH) {
        const int types[3] = {CHASER, SPEEDER, BERSERKER}, nt = w >= 12 ? 3 : 2, count = std::min(8 + w / 4, 14);
        const float off = rnd(0, kTau);
        for (int i = 0; i < count && (int)enemies.size() < kMaxEnemies; i++) {
            const float a = off + (float)i / count * kTau;
            enemies.push_back(makeEnemy(types[i % nt], playerX + std::cos(a) * ring, playerY + std::sin(a) * ring));
        }
    } else if (extraEvent == XE_SUPPLY) {
        for (int i = 0; i < 3; i++) {
            const float a = i / 3.0f * kTau + rnd(0, 1);
            spawnPickup(playerX + std::cos(a) * 150 * k, playerY + std::sin(a) * 150 * k, -1);
        }
    } else if (extraEvent == XE_METEOR) {
        extraMeteors_ = 12 + std::min(10, w / 3); extraMeteorT_ = 1.2f;
    } else {  // XE_HUNT
        const int type = w >= 36 ? ELITE : TANK, count = w >= 25 ? 3 : 2;
        const float off = rnd(0, kTau);
        for (int i = 0; i < count; i++) {
            const float a = off + (float)i / count * kTau;
            Enemy e = makeEnemy(type, playerX + std::cos(a) * ring, playerY + std::sin(a) * ring);
            e.hp *= 1.5f; e.maxHp = e.hp; e.xDrop = true; e.val = std::round(kEnemyDefs[type].val * 1.5f);
            enemies.push_back(e);
        }
    }
    extrasBanner(extraEvent);
    if (extraEvent == XE_GOLD) emit(EvType::Cue, playerX, playerY, 0, 1, 1, 1, CUE_COIN);
    else emit(EvType::Cue, playerX, playerY, 0, 1, 1, 1, CUE_EXTRA_EVENT, extraEvent);
}

// _updateMeteors: the shower only schedules rocks; they fall and are drawn like the hazards.js ones (same 1.3 s fuse)
void Game::updateExtraMeteors(float dt) {
    if (extraMeteors_ <= 0) return;
    extraMeteorT_ -= dt;
    if (extraMeteorT_ > 0) return;
    extraMeteors_--;
    extraMeteorT_ = .55f + rnd(0, .35f);
    const float k = 2.0f / height;
    const bool aim = rnd(0, 1) < .45f;
    const float a = rnd(0, kTau), d = (60 + rnd(0, 280)) * k;
    Meteor m{aim ? playerX : playerX + std::cos(a) * d, aim ? playerY : playerY + std::sin(a) * d, 78, 0, false, false, .5f, -1.0f};
    m.extra = true;
    meteors.push_back(m);
}

void Game::extraMeteorImpact(const Meteor& m) {
    const float k = 2.0f / height, power = 80 + wave * 4.0f;
    for (auto& e : enemies) if (e.hp > 0 && std::hypot(e.x - m.x, e.y - m.y) < (m.r + e.r) * k) e.hp -= power;
    if (std::hypot(playerX - m.x, playerY - m.y) < (m.r + kPlayerR * .5f) * k) hurtPlayer(10 + wave * .5f);
}

// _goldSpawn
void Game::goldenSpawn() {
    const float k = 2.0f / height, R = (std::max(width, height) * .55f + 60) * k, a = rnd(0, kTau);
    Enemy e = makeEnemy(CHASER, playerX + std::cos(a) * R, playerY + std::sin(a) * R);
    e.golden = true; e.r = 17;
    e.hp = e.maxHp = 140 + wave * 16.0f;
    e.speed = 150 + std::min(wave, 30) * 2.0f;
    e.touch = 0; e.bullet = 0; e.val = 40;
    e.goldLife = kGoldLife;
    e.goldDir = rnd(0, 1) < .5f ? 1.0f : -1.0f;
    enemies.push_back(e);
    extrasBanner(XE_GOLDEN);
    emit(EvType::Cue, playerX, playerY, 0, 1, 1, 1, CUE_COIN);
}

// extrasGoldenMove: flees, circles when far
void Game::goldenMove(Enemy& e, float dt) {
    if (e.frozen > 0) { e.frozen = std::max(0.0f, e.frozen - dt); return; }
    const float k = 2.0f / height;
    const float dx = e.x - playerX, dy = e.y - playerY;
    float d = std::hypot(dx, dy); if (d == 0) d = 1;
    float ax = dx / d, ay = dy / d, sp = e.speed;
    const float dist = d / k;
    if (!(dist < 360)) {
        const float tx = -ay * e.goldDir, ty = ax * e.goldDir, pull = dist > 520 ? -.8f : 0.0f;
        const float nx = tx * .9f + ax * pull, ny = ty * .9f + ay * pull;
        ax = nx; ay = ny; sp *= .55f;
    } else {
        const float tx = -ay * e.goldDir, ty = ax * e.goldDir;
        ax += tx * .45f; ay += ty * .45f;
    }
    float m = std::hypot(ax, ay); if (m == 0) m = 1;
    const float dvx = ax / m, dvy = ay / m;
    if (e.goldVx == 0 && e.goldVy == 0) { e.goldVx = dvx; e.goldVy = dvy; }
    const float sm = 1 - std::exp(-5 * dt);
    e.goldVx += (dvx - e.goldVx) * sm; e.goldVy += (dvy - e.goldVy) * sm;
    float vm = std::hypot(e.goldVx, e.goldVy); if (vm == 0) vm = 1;
    e.goldHead = std::atan2(e.goldVy / vm, e.goldVx / vm);
    e.x += e.goldVx / vm * sp * k * dt; e.y += e.goldVy / vm * sp * k * dt;
    if (rnd(0, 1) < dt * .35f) e.goldDir = -e.goldDir;
}

// _goldUpdate: spawn timer and lifetime
void Game::updateGolden(float dt) {
    if (dailyMutator >= 0 || chal.active) return;
    size_t i = 0;
    while (i < enemies.size() && !enemies[i].golden) i++;
    if (i == enemies.size()) {
        if (boss.active || wave < 2 || (int)enemies.size() >= kMaxEnemies - 2) return;
        goldTimer -= dt;
        if (goldTimer <= 0) { goldTimer = 150 + rnd(0, 150); goldenSpawn(); }
        return;
    }
    Enemy& e = enemies[i];
    if (e.hp <= 0) return;  // rewarded by cleanup()
    e.goldLife -= dt;
    if (e.goldLife <= 0 || boss.active) {  // escapes
        emit(EvType::Teleport, e.x, e.y, e.r, 1.0f, .82f, .40f);
        enemies.erase(enemies.begin() + i);
    }
}

// _goldReward
void Game::goldenReward(const Enemy& e) {
    const float k = 2.0f / height;
    for (int i = 0; i < 8 && orbs.size() < 600; i++) orbs.push_back({e.x + rnd(-34, 34) * k, e.y + rnd(-34, 34) * k, 12, 0});
    spawnPickup(e.x - 26 * k, e.y, -1);
    spawnPickup(e.x + 26 * k, e.y, -1);
    spawnPickup(e.x, e.y + 26 * k, PK_COINS);
    shards += (4 + wave * .25f) * metaShardMul();
    emit(EvType::Explosion, e.x, e.y, 60, 1.0f, .82f, .40f);
    extrasBanner(XE_LOOT);
}

}  // namespace neon
