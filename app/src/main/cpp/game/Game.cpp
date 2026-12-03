// Simulation core: lifecycle, input, waves, cleanup and the frame update order.
#include "Game.h"

#include <algorithm>
#include <cmath>

namespace neon {

Game::Game(unsigned seed) : rng_(seed) {}

void Game::emit(EvType t, float x, float y, float r, float cr, float cg, float cb, int a) {
    if (events.size() < 512) events.push_back({t, x, y, r, cr, cg, cb, a});
}

float Game::rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng_); }

void Game::resize(int w, int h, float d) {
    width = std::max(1, w);
    height = std::max(1, h);
    density = std::max(.5f, d);
}

void Game::touch(float x, float y, int action) {
    touchX = std::clamp(x, 0.0f, (float)width);
    touchY = std::clamp(y, 0.0f, (float)height);
    touchActive = action == 0 || action == 1;
}

// Mirrors the CSS joystick-static layout of the original game (see controls.css).
JoystickGeometry Game::joystick() const {
    const float dpW = (float)width / density, dpH = (float)height / density;
    const bool portrait = dpW < dpH;
    float size, left, bottom, nub;
    if (portrait) {
        if (dpW <= 520.0f) { size = 140; left = 18; bottom = 24; nub = 52; }
        else { size = 128; left = 24; bottom = 30; nub = 52; }
    } else if (dpH < 400.0f) { size = 92; left = 12; bottom = 12; nub = 38; }
    else if (dpW >= 900.0f) { size = 140; left = 30; bottom = 30; nub = 58; }
    else { size = 110; left = 16; bottom = 16; nub = 46; }
    size *= density; left *= density; bottom *= density; nub *= density;
    return {left + size * .5f, (float)height - bottom - size * .5f, size, nub, (size - nub) * .5f};
}

void Game::beginWave() {
    spawnLeft = (wave % 10 == 0) ? 0 : std::min(8 + wave * 2, 80);
    spawnTimer_ = .2f;
    emit(EvType::WaveStart, playerX, playerY, 0, 1, 1, 1, wave);
    if (wave % 5 == 0) playerHp = playerMaxHp;
    if (wave % 10 == 0) {
        const float a = rnd(0, 2 * kPi), rad = std::max(width, height) * 1.1f;
        const float reach = rad * 2.0f / height;
        const float hp = (600 + wave * 90) * 1.25f;
        boss = {true, playerX + std::cos(a) * reach, playerY + std::sin(a) * reach, hp, hp,
                static_cast<float>(52 + std::min(20, wave / 10)), 58.0f, 1.5f, 0, 0, 1, (wave / 10 - 1) % 18};
    }
}

void Game::start() {
    wave = 1;
    level = 1; xp = 0; xpNext = base::XP_BASE; playerMaxHp = base::HP;
    for (int& l : upLevel) l = 0;
    levelUpPending = false; choiceCount = 0; pendingLevels_ = 0;
    gameOver = false; kills = 0;
    streakCount = 0; streakTimer = 0;
    for (float& t : tempTimer) t = 0;
    orbs.clear();
    playerX = playerY = 0;
    playerHp = 100;
    hitTimer = 0;
    enemies.clear();
    bullets.clear();
    boss = Boss{};
    fireTimer_ = 0;
    secondaryIndex_ = 0;
    secondaryCharges_ = 8;
    secondaryTimer_ = 2.0f;
    companionTimer_ = .6f;
    companionAngle = 0;
    beginWave();
}

void Game::cleanup() {
    std::vector<Enemy> splitChildren;
    for (auto it = enemies.begin(); it != enemies.end();) {
        if (it->hp <= 0) {
            emit(EvType::EnemyKill, it->x, it->y, it->r, kEnemyDefs[it->type].cr, kEnemyDefs[it->type].cg, kEnemyDefs[it->type].cb, it->type);
            dropOrbs(*it);
            kills++;
            if (upLevel[UP_STREAK] > 0) {  // perk: each kill stacks damage, fades after a few seconds
                streakCount = std::min(perk::STREAK_MAX, streakCount + 1);
                streakTimer = perk::STREAK_WINDOW;
            }
            if (upLevel[UP_LIFESTEAL] > 0) playerHp = std::min(playerMaxHp, playerHp + (float)upLevel[UP_LIFESTEAL]);
            if (it->type == SPLITTER) {
                for (int n = 0; n < 3 && (int)(enemies.size() + splitChildren.size()) < kMaxEnemies; n++) {
                    Enemy child = *it;
                    child.type = SWARM;
                    child.r = 7;
                    child.hp = 18 + wave * 3;
                    child.speed = 105 + std::min(wave, 40) * 2;
                    child.x += rnd(-40, 40) * 2.0f / height;
                    child.y += rnd(-40, 40) * 2.0f / height;
                    child.touchCd = 0;
                    child.uid = nextUid_++;
                    child.maxHp = child.hp;
                    splitChildren.push_back(child);
                }
            }
            it = enemies.erase(it);
        } else {
            ++it;
        }
    }
    enemies.insert(enemies.end(), splitChildren.begin(), splitChildren.end());
    bullets.erase(std::remove_if(bullets.begin(), bullets.end(),
                                 [](const Bullet& b) { return b.life <= 0 || std::abs(b.x) > 2.5f || std::abs(b.y) > 2; }),
                  bullets.end());
    if (boss.active && boss.hp <= 0) {
        emit(EvType::BossKill, boss.x, boss.y, boss.r, 1.0f, .3f, .55f);
        for (int i = 0; i < 15 && orbs.size() < 600; i++)
            orbs.push_back({boss.x + rnd(-40, 40) * 2.0f / height, boss.y + rnd(-40, 40) * 2.0f / height, 50.0f, 0});
        boss.active = false;
        bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const Bullet& b) { return b.enemy; }), bullets.end());
    }
    if (playerHp <= 0) {
        gameOver = true;
        emit(EvType::PlayerDeath, playerX, playerY, 16, .08f, .88f, 1.0f);
        return;
    }
    if (spawnLeft <= 0 && enemies.empty() && !boss.active) {
        wave++;
        beginWave();
    }
}

void Game::update(float dt) {
    if (levelUpPending || gameOver) return;  // paused: picking an upgrade / run finished
    dt = std::clamp(dt, 0.0f, .05f);
    const float aspect = (float)width / height;
    updatePlayer(dt, aspect);

    spawnTimer_ -= dt;
    if (spawnLeft > 0 && spawnTimer_ <= 0 && (int)enemies.size() < kMaxEnemies) {
        spawnEnemy();
        spawnLeft--;
        spawnTimer_ = std::max(.1f, .6f - wave * .008f);
    }

    updatePlayerWeapons(dt, aspect);
    updateBoss(dt);
    updateEnemies(dt);
    updateBullets(dt);
    cleanup();
    updateOrbs(dt);
    for (int i = 0; i < kUpgradeCount; i++)  // temporary upgrades expire
        if (kUpgrades[i].temp && upLevel[i] > 0) {
            tempTimer[i] -= dt;
            if (tempTimer[i] <= 0) upLevel[i] = 0;
        }
    if (upLevel[UP_REGEN] > 0) playerHp = std::min(playerMaxHp, playerHp + .8f * upLevel[UP_REGEN] * dt);
    if (streakCount > 0) {  // kill streak fades when no kill lands within the window
        streakTimer -= dt;
        if (streakTimer <= 0) streakCount = 0;
    }
}

}  // namespace neon

// Simulation units, built as part of this translation unit so the existing build commands
// (CMake, CI, tests) stay valid. Do not also list them there while these includes exist.
#include "Player.cpp"
#include "Companions.cpp"
#include "Weapons.cpp"
#include "Bosses.cpp"
#include "Enemies.cpp"
#include "Bullets.cpp"
#include "Orbs.cpp"
#include "Progression.cpp"
