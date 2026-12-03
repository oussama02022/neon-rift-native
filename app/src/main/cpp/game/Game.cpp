#include "Game.h"

#include <algorithm>
#include <cmath>

namespace neon {

namespace {
bool shieldActive(int companionIndex) { return kCompanions[companionIndex].behavior == 4; }
}  // namespace

Game::Game(unsigned seed) : rng_(seed) {}

void Game::emit(EvType t, float x, float y, float r, float cr, float cg, float cb, int a) {
    if (events.size() < 512) events.push_back({t, x, y, r, cr, cg, cb, a});
}

float Game::rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng_); }

void Game::resize(int w, int h, float d) {
    // The whole simulation and renderer work in dp (the original game's CSS px), so sprites and distances match the original
    // on every screen: real pixels are converted once here (and in touch()).
    pxPerDp = std::max(.5f, d);
    width = std::max(1, (int)std::lround(w / pxPerDp));
    height = std::max(1, (int)std::lround(h / pxPerDp));
    density = 1.0f;
}

void Game::touch(float x, float y, int action) {
    touchX = std::clamp(x / pxPerDp, 0.0f, (float)width);
    touchY = std::clamp(y / pxPerDp, 0.0f, (float)height);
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

int Game::maxRanged() const {
    if (wave < 4) return 0;
    if (wave < 10) return 1;
    if (wave < 22) return 2;
    if (wave < 40) return 3;
    return 3 + (wave - 40) / 12;
}

Enemy Game::makeEnemy(int type, float x, float y) {
    const EnemyDef& d = kEnemyDefs[type];
    const float hp = (d.hp + wave * d.hpW) * storyHpMul * storyEliteMul * evHp;
    const float speed = std::min(d.speed * 1.0f + std::min(wave, 40) * d.spW, 196.0f) * storySpeedMul * evSpeed;
    Enemy e{type, x, y, hp, d.r * (storyEliteMul > 1 ? 1.3f : 1.0f), speed, d.touch * storyDmgMul * storyEliteMul * evDmg, d.bullet * storyDmgMul * storyEliteMul * evDmg, rnd(.6f, 1.6f), rnd(0, 2 * kPi), 0};
    e.uid = nextUid_++;
    e.maxHp = hp;
    e.timer = type == HEALER ? 3.0f : (type == HEALER2 ? 2.5f : (type == GHOST ? 3.5f : (type == WRAITH ? 3.0f : 0.0f)));
    return e;
}

void Game::spawnOne(int type, float angle, float extra) {
    const float rad = std::max(width, height) * .62f + 80 + extra;
    const float reach = rad * 2.0f / height;
    enemies.push_back(makeEnemy(type, playerX + std::cos(angle) * reach, playerY + std::sin(angle) * reach));
}

void Game::spawnEnemy() {
    if (storyLevel > 0) {  // story: each chapter has its own roster
        const std::vector<int>& roster = kChapterEnemies[std::clamp((storyLevel + 9) / 10 - 1, 0, 19)];
        int rangedNow = 0;
        for (auto& e : enemies) if (kEnemyDefs[e.type].ranged) rangedNow++;
        int pick = roster[(int)rnd(0, (float)roster.size()) % roster.size()];
        for (int tries = 0; tries < 4 && kEnemyDefs[pick].ranged && rangedNow >= maxRanged(); tries++)
            pick = roster[(int)rnd(0, (float)roster.size()) % roster.size()];
        const float a = rnd(0, 2 * kPi);
        if (pick == SWARM) {
            for (int i = 0; i < 3 + storyLevel / 20 && (int)enemies.size() < kMaxEnemies; i++) spawnOne(pick, a + rnd(-.5f, .5f), rnd(-40, 40));
        } else {
            spawnOne(pick, a);
        }
        return;
    }
    int rangedCount = 0;
    for (auto& e : enemies) if (kEnemyDefs[e.type].ranged) rangedCount++;
    int chosen = -1;
    if (rangedCount < maxRanged() && rnd(0, 1) < .15f) {
        std::vector<int> av;
        for (int i = 0; i < kEnemyTypeCount; i++)
            if (kEnemyDefs[i].ranged && kEnemyDefs[i].unlock <= wave) av.push_back(i);
        if (!av.empty()) chosen = av[(int)rnd(0, (float)av.size()) % av.size()];
    }
    if (chosen < 0) {
        std::vector<int> pool;
        for (int i = 0; i < kEnemyTypeCount; i++)
            if (!kEnemyDefs[i].ranged && kEnemyDefs[i].unlock <= wave)
                for (int n = 0; n < kEnemyDefs[i].weight; n++) pool.push_back(i);
        chosen = pool.empty() ? (int)CHASER : pool[(int)rnd(0, (float)pool.size()) % pool.size()];
    }
    const float a = rnd(0, 2 * kPi);
    if (chosen == SWARM) {
        const int n = 3 + wave / 10;
        for (int i = 0; i < n && (int)enemies.size() < kMaxEnemies; i++)
            spawnOne(chosen, a + rnd(-.5f, .5f), rnd(-40, 40));
    } else {
        spawnOne(chosen, a);
    }
}

void Game::startStory(int level, int ng) {
    level = std::clamp(level, 1, 200);
    start();
    ngPlus = std::max(0, ng);
    storyLevel = level; storyWon = false; storyStars = 0;
    wave = level;
    const float l = (float)(level - 1), chapter = (float)((level + 9) / 10);
    storyHpMul = 1 + l * .15f + std::pow(l, 1.5f) * .01f;
    storyDmgMul = 1 + l * .08f + std::pow(l, 1.3f) * .005f;
    storySpeedMul = 1 + l * .008f;
    const bool bossLevel = level % 10 == 0, elite = level % 10 == 9;
    storyEliteMul = elite ? 1.5f : 1.0f;
    storyHpMul *= 1.0f + .5f * ngPlus; storyDmgMul *= 1.0f + .3f * ngPlus; storySpeedMul *= 1.0f + .1f * ngPlus;
    spawnTimer_ = .5f;
    emit(EvType::WaveStart, playerX, playerY, 0, 1, 1, 1, level);
    if (bossLevel) {
        spawnLeft = 0;
        const float a = rnd(0, 2 * kPi), reach = std::max(width, height) * 0.55f * 2.0f / height;
        const float hp = 7500 + (chapter - 1) * 6000;
        boss = {true, playerX + std::cos(a) * reach, playerY + std::sin(a) * reach, hp, hp,
                static_cast<float>(52 + std::min(20, level / 10)), 58.0f, 1.5f, 0, 0, 1, level / 10 - 1};
        storyDmgMul = 1;  // boss damage comes from its own table
    } else {
        const int base = 12 + ((int)chapter - 1) * 2;
        spawnLeft = elite ? (int)(base * .7f) : base;
    }
}

void Game::startDaily(unsigned seed) {
    rng_.seed(seed);
    start();
    dailyMutator = (int)(seed % 5);
    switch (dailyMutator) {
        case 0: playerMaxHp = playerHp = 50; for (int i = 0; i < 3; i++) upLevel[UP_CALIBER]++; break;   // glass cannon
        case 1: spawnRateMul = 1.7f; break;                                                         // swarm
        case 2: storyHpMul = 1.5f; storyDmgMul = 1.3f; break;                                       // armored
        case 3: storySpeedMul = 1.3f; break;                                                        // fast
        default: rb[RB_REGEN] += 1.0f; playerMaxHp = playerHp = 70; break;                          // frail but regenerating
    }
}

void Game::finishStory() {
    storyWon = true;
    const float ratio = playerHp / std::max(1.0f, playerMaxHp);
    storyStars = ratio >= .85f ? 3 : (ratio >= .5f ? 2 : 1);
    emit(EvType::LevelUp, playerX, playerY, 24, .4f, 1.0f, .6f, storyLevel);
}

void Game::rollWaveEvent() {  // endless only: 35% chance from wave 4, never on boss waves or two waves in a row
    evHp = evSpeed = evDmg = evVal = evGap = 1; waveEvent = -1;
    if (storyLevel > 0 || dailyMutator >= 0 || wave < 4 || wave % 10 == 0 || wave - lastEventWave < 2 || rnd(0, 1) >= .35f) return;
    waveEvent = std::min(kWaveEventCount - 1, (int)rnd(0, (float)kWaveEventCount));
    const WaveEventDef& ev = kWaveEvents[waveEvent];
    lastEventWave = wave;
    evHp = ev.hp; evSpeed = ev.speed; evDmg = ev.dmg; evVal = ev.val; evGap = ev.gap;
    spawnLeft = std::max(1, std::min(80, (int)std::lround(spawnLeft * ev.count)));
    emit(EvType::Heal, playerX, playerY, 160, ev.cr, ev.cg, ev.cb);
    if (ev.supply) {  // supply drop: a heal pickup and some XP near the player
        pickups.push_back({PK_HEAL, playerX + 60 * 2.0f / height, playerY - 40 * 2.0f / height, 14.0f, 0});
        for (int j = 0; j < 5; j++) { const float a = rnd(0, 2 * kPi), r = rnd(70, 150) * 2.0f / height; orbs.push_back({playerX + std::cos(a) * r, playerY + std::sin(a) * r, 12, 0}); }
    }
    if (ev.ring > 0) {  // surround: a ring of chasers around the player
        const float rad = (std::max(width, height) * .62f + 80) * 2.0f / height;
        const int n = std::min(ev.ring, std::max(0, kMaxEnemies - (int)enemies.size()));
        for (int i = 0; i < n; i++) { const float a = 2 * kPi / n * i; enemies.push_back(makeEnemy(CHASER, playerX + std::cos(a) * rad, playerY + std::sin(a) * rad)); }
        spawnLeft = std::max(0, spawnLeft - n);
    }
}

void Game::beginWave() {
    spawnLeft = (wave % 10 == 0) ? 0 : std::min(8 + wave * 2, 80);
    spawnTimer_ = .2f;
    rollWaveEvent();
    emit(EvType::WaveStart, playerX, playerY, 0, 1, 1, 1, wave);
    if (wave % 5 == 0) playerHp = playerMaxHp;
    if (wave % 10 == 0) {
        const float a = rnd(0, 2 * kPi), rad = std::max(width, height) * 0.55f;
        const float reach = rad * 2.0f / height;
        const float hp = (600 + wave * 90) * 1.25f;
        boss = {true, playerX + std::cos(a) * reach, playerY + std::sin(a) * reach, hp, hp,
                static_cast<float>(52 + std::min(20, wave / 10)), 58.0f, 1.5f, 0, 0, 1, (wave / 10 - 1) % 20};
    }
}

void Game::start() {
    wave = 1;
    waveEvent = -1; lastEventWave = 0; evHp = evSpeed = evDmg = evVal = evGap = 1;
    ngPlus = 0; dailyMutator = -1; spawnRateMul = 1;
    storyLevel = 0; storyWon = false; storyStars = 0; storyHpMul = storyDmgMul = storySpeedMul = storyEliteMul = 1;
    level = 1; xp = 0; xpNext = base::XP_BASE; playerMaxHp = base::HP + rb[RB_MAXHP];
    for (int& l : upLevel) l = 0;
    for (float& b : upBonus) b = 0;
    streakN = 0; streakT = 0; bladeAngle = 0;
    levelUpPending = false; choiceCount = 0; pendingLevels_ = 0;
    gameOver = false; kills = 0;
    for (float& t : tempTimer) t = 0;
    orbs.clear(); pickups.clear(); tOverdrive = tShield = tMagnet = 0; sinceDrop = 0; shards = 0;
    playerX = playerY = 0;
    playerHp = 100;
    hitTimer = 0;
    nukeCharge = 0; nukeReady = 0;
    dashCd = dashT = invuln = 0;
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

void Game::updatePlayer(float dt, float aspect) {
    if (touchActive) {
        const JoystickGeometry joy = joystick();
        float dx = (touchX - joy.cx) / joy.maxTravel;
        float dy = (joy.cy - touchY) / joy.maxTravel;
        const float magnitude = std::hypot(dx, dy);
        if (magnitude > 1.0f) { dx /= magnitude; dy /= magnitude; }
        if (magnitude > .15f) { moveDx = dx / std::max(magnitude, 1.0f); moveDy = dy / std::max(magnitude, 1.0f); }
        const float spd = base::SPEED * speedMul();
        playerX += dx * spd * dt * 2.0f / height;
        playerY += dy * spd * dt * 2.0f / height;
    }
    if (dashT > 0) {  // dash: 210 px over .36 s
        const float step = std::min(dt, dashT);
        playerX += dashDx * (210.0f / .36f) * step * 2.0f / height;
        playerY += dashDy * (210.0f / .36f) * step * 2.0f / height;
        dashT -= step;
    }
    (void)aspect;  // unbounded world: the camera follows the player (as in the original)
}

void Game::updateCompanion(float dt) {
    const CompanionDef& comp = kCompanions[companionIndex];
    companionAngle += dt * 1.2f;
    const float cx = playerX + std::cos(companionAngle) * comp.orbit * 2 / height;
    const float cy = playerY + std::sin(companionAngle) * comp.orbit * 2 / height;
    companionTimer_ -= dt;
    if (companionTimer_ > 0) return;

    int target = -1;
    float td = 1e9f;
    const float range = comp.range * 2 / height;
    for (int i = 0; i < (int)enemies.size(); i++) {
        const float dx = enemies[i].x - cx, dy = enemies[i].y - cy, d = dx * dx + dy * dy;
        if (enemies[i].hp > 0 && d < td && d < range * range) { td = d; target = i; }
    }
    if (target >= 0 && comp.damage > 0) {
        const Enemy& t = enemies[target];
        const float dx = t.x - cx, dy = t.y - cy, d = std::max(.001f, std::hypot(dx, dy));
        const float v = 780 * 2 / height;
        bullets.push_back({cx, cy, dx / d * v, dy / d * v, 1.5f, 4, comp.damage, false, KIND_COMPANION});
        if (comp.behavior == 8) {  // tesla: chain to nearby enemies
            for (int j = 0; j < (int)enemies.size(); j++)
                if (j != target && enemies[j].hp > 0 &&
                    std::hypot(enemies[j].x - t.x, enemies[j].y - t.y) < 180 * 2 / height)
                    enemies[j].hp -= comp.damage * .65f;
        }
        if (comp.behavior == 9) {  // phoenix: area burst
            for (auto& e : enemies)
                if (e.hp > 0 && std::hypot(e.x - t.x, e.y - t.y) < 115 * 2 / height) e.hp -= comp.damage * .8f;
        }
        switch (comp.behavior) {
            case 2: bullets.back().pierce = 1; break;                                   // firefly: piercing bolt
            case 5: playerHp = std::min(playerMaxHp, playerHp + (comp.hp >= 100 ? 1.5f : .8f)); break;  // bat/wolf: bite heals
            case 6: for (auto& e : enemies)                                              // frost: chill nearby enemies
                        if (e.hp > 0 && std::hypot(e.x - t.x, e.y - t.y) < 130 * 2 / height) e.slow = 2.5f;
                    emit(EvType::Explosion, t.x, t.y, 30, .6f, .9f, 1.0f); break;
            case 7: explode(t.x, t.y, 100, comp.damage * .7f); break;                    // mortar: shell blast
            default: break;
        }
        companionTimer_ = comp.interval;
    } else if (comp.behavior == 3 && playerHp < playerMaxHp) {  // medic
        playerHp = std::min(playerMaxHp, playerHp + 4);
        companionTimer_ = comp.interval;
    }
}

void Game::updatePlayerWeapons(float dt, float aspect) {
    fireTimer_ -= dt;
    secondaryTimer_ -= dt;
    hitTimer = std::max(0.0f, hitTimer - dt);

    updateCompanion(dt);

    if (!(fireTimer_ <= 0 && !enemies.empty())) return;

    int best = -1;
    float bd = 1e9f;
    for (int i = 0; i < (int)enemies.size(); i++) {
        const float dx = enemies[i].x - playerX, dy = enemies[i].y - playerY;
        if (std::abs(dx) > aspect + .2f || std::abs(dy) > 1.2f) continue;
        const float d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = i; }
    }
    const float sp = 650 * (1.0f + rb[RB_BSPEED]) * 2.0f / height;
    auto fireAt = [&](float tx, float ty) {
        const float aim = std::atan2(ty - playerY, tx - playerX);
        const int n = 1 + multiShot();
        for (int k = 0; k < n; k++) {
            const float a = aim + ((float)k - (n - 1) * .5f) * .14f;
            const bool crit = rnd(0, 1) < critChance();
            const float dmg = base::DMG * damageMul() * (1 + base::BULLET_SIZE_DMG_BONUS * eff(UP_GIANT)) * (crit ? critMul() : 1.0f);
            bullets.push_back({playerX + std::cos(a) * .04f, playerY + std::sin(a) * .04f, std::cos(a) * sp, std::sin(a) * sp,
                               1.2f, 4 * bulletSizeMul(), dmg, false, KIND_PRIMARY, crit, upLevel[UP_PIERCE] + (int)rb[RB_PIERCE]});
        }
        emit(EvType::Shot, playerX, playerY, 0, .32f, .95f, 1.0f, KIND_PRIMARY);
        fireTimer_ = fireInterval();
    };
    if (best >= 0) fireAt(enemies[best].x, enemies[best].y);
    else if (boss.active) fireAt(boss.x, boss.y);

    if (secondaryTimer_ <= 0 && secondaryCharges_ > 0 && (best >= 0 || boss.active)) {
        const WeaponDef& w = kWeapons[secondaryIndex_];
        const float tx = best >= 0 ? enemies[best].x : boss.x, ty = best >= 0 ? enemies[best].y : boss.y;
        const float aim = std::atan2(ty - playerY, tx - playerX);
        const int count = w.pellets;
        for (int k = 0; k < count; k++) {
            const float a = aim + (count == 1 ? 0 : ((float)k - (count - 1) * .5f) * w.spread / (count - 1));
            const float v = w.speed * 2.0f / height;
            const bool crit = rnd(0, 1) < critChance();
            bullets.push_back({playerX, playerY, std::cos(a) * v, std::sin(a) * v, w.life, w.radius * bulletSizeMul(),
                               w.damage * damageMul() * ((crit || (evolved(secondaryIndex_) && secondaryIndex_ == 10)) ? critMul() : 1.0f) * (evolved(secondaryIndex_) ? 1.5f : 1.0f),
                               false, KIND_WEAPON + secondaryIndex_, crit,
                               upLevel[UP_PIERCE] + (secondaryIndex_ == 3 ? (evolved(3) ? 999 : 99) : secondaryIndex_ == 10 ? 3 : secondaryIndex_ == 6 ? (evolved(6) ? 20 : 3) : 0)});
        }
        emit(EvType::Shot, playerX, playerY, 0, 1, 1, 1, KIND_WEAPON + secondaryIndex_);
        secondaryCharges_--;
        secondaryTimer_ = w.interval;
        if (secondaryCharges_ <= 0) {
            secondaryIndex_ = (secondaryIndex_ + 1) % kWeaponCount;
            secondaryCharges_ = kWeapons[secondaryIndex_].charges;
            secondaryTimer_ = kWeapons[secondaryIndex_].chargeTime;
        }
    }
}

void Game::updateBoss(float dt) {
    if (!boss.active) return;
    if (boss.frozen > 0) { boss.frozen -= dt; return; }
    const float k = 2.0f / height;  // px -> world
    const float dx = playerX - boss.x, dy = playerY - boss.y;
    const float d = std::max(.001f, std::hypot(dx, dy)), a = std::atan2(dy, dx), dpx = d / k;
    boss.phase = boss.hp > boss.maxHp * .66f ? 1 : (boss.hp > boss.maxHp * .33f ? 2 : 3);
    const float speed = boss.speed * (1 + (boss.phase - 1) * .25f) * k;
    if (dpx > 280) { boss.x += std::cos(a) * speed * dt; boss.y += std::sin(a) * speed * dt; }
    else if (dpx < 220) { boss.x -= std::cos(a) * speed * .6f * dt; boss.y -= std::sin(a) * speed * .6f * dt; }
    boss.shot -= dt;
    boss.touchCd = std::max(0.0f, boss.touchCd - dt);
    if (boss.shot <= 0) bossAttack();
    if (boss.burstLeft > 0) {
        boss.burstT -= dt;
        if (boss.burstT <= 0) { boss.burstT = .3f; boss.burstLeft--; bossAimedVolley(); }
    }
    if (d < (boss.r + 16) * k && boss.touchCd <= 0) {
        playerHp = std::max(0.0f, playerHp - 7);
        boss.touchCd = .6f;
        hitTimer = .15f;
        emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
    }
}

void Game::bladePos(int i, float& x, float& y) const {
    const int n = std::max(1, bladeCount());
    const float a = bladeAngle + kPi * 2 * i / n, R = 84 * 2.0f / height;
    x = playerX + std::cos(a) * R; y = playerY + std::sin(a) * R;
}

void Game::updateBlades(float dt) {
    const int n = bladeCount();
    if (n == 0) return;
    bladeAngle += dt * 2.6f;
    const float dmg = 10 + wave * 1.2f, k = 2.0f / height;
    for (int i = 0; i < n; i++) {
        float bx, by; bladePos(i, bx, by);
        for (auto& e : enemies) {
            e.bladeT = std::max(0.0f, e.bladeT - dt);
            if (e.hp <= 0 || e.bladeT > 0) continue;
            const float rr = (e.r + 10) * k;
            if ((e.x - bx) * (e.x - bx) + (e.y - by) * (e.y - by) > rr * rr) continue;
            e.bladeT = .45f; e.hp -= dmg;
            emit(EvType::EnemyHit, e.x, e.y, e.r, .5f, .95f, 1.0f);
        }
    }
}

namespace {
constexpr int kBossPat[20] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 2, 3, 12, 5, 1, 15, 12, 8, 15, 19};
constexpr float kBossDmg[20] = {12, 12, 13, 11, 13, 12, 14, 14, 14, 13, 13, 13, 14, 13, 15, 15, 14, 15, 15, 15};
}  // namespace

// One boss attack: 20 bosses share 11 patterns (ported from the original boss tables). Speeds are px/s.
void Game::bossAimedVolley() {
    Boss& b = boss;
    const float k = 2.0f / height, aim = std::atan2(playerY - b.y, playerX - b.x), sp = 330 * k;
    const int n = b.phase == 3 ? 9 : 7;
    for (int i = 0; i < n; i++) {
        const float aa = aim + (i - (n - 1) / 2.0f) * .11f;
        bullets.push_back({b.x, b.y, std::cos(aa) * sp, std::sin(aa) * sp, 3, 6, kBossDmg[b.id % 20], true, KIND_BOSS});
    }
}

void Game::bossAttack() {
    Boss& b = boss;
    const float k = 2.0f / height, p = (float)b.phase, kPi2 = 2 * kPi;
    const float dmg = kBossDmg[b.id % 20], aggr = 1 + (p - 1) * .15f;
    int pat = kBossPat[b.id % 20];
    if (pat == 19) { static const int f[4] = {0, 15, 4, 6}; pat = f[(int)rnd(0, 3.99f)]; }
    auto shot = [&](float ang, float spd, float ox = 0, float oy = 0) {
        bullets.push_back({b.x + ox, b.y + oy, std::cos(ang) * spd * k, std::sin(ang) * spd * k, 3, 6, dmg, true, KIND_BOSS});
    };
    auto radial = [&](int n, float spd = 240) { for (int i = 0; i < n; i++) shot(b.spiral + kPi2 * i / n, spd); };
    auto aimed = [&](int n, float spread, float spd = 330) {
        const float aim = std::atan2(playerY - b.y, playerX - b.x);
        for (int i = 0; i < n; i++) shot(aim + (i - (n - 1) / 2.0f) * spread, spd);
    };
    const int ph = b.phase;
    switch (pat) {
        case 0: radial(ph == 3 ? 16 : ph == 2 ? 12 : 8); b.spiral += .23f; b.shot = 1.9f / aggr; break;
        case 1: aimed(ph == 3 ? 8 : ph == 2 ? 6 : 4, .12f); b.burstLeft = 2; b.burstT = .15f; b.shot = 2.6f / aggr; break;
        case 2: { b.spiral += .7f; const int arms = ph == 3 ? 5 : 4; for (int i = 0; i < arms; i++) shot(b.spiral + kPi2 * i / arms, 330); b.shot = .4f / aggr; break; }
        case 3: {  // wall with a gap to slip through
            const int n = ph == 3 ? 20 : ph == 2 ? 16 : 12, gap = 2 + (int)rnd(0, n - 4 - .01f);
            const float aim = std::atan2(playerY - b.y, playerX - b.x);
            for (int i = 0; i < n; i++) { if (i >= gap && i < gap + 4) continue; shot(aim + (i - (n - 1) / 2.0f) * .15f, 260); }
            b.shot = 2.0f / aggr; break;
        }
        case 4: { for (int i = 0; i < 4; i++) shot(i * kPi / 2 + b.spiral, 300); radial((ph == 3 ? 12 : ph == 2 ? 8 : 4) + 4); aimed(ph == 3 ? 7 : ph == 2 ? 5 : 3, .14f); b.shot = 1.5f / aggr; break; }
        case 5: radial(ph == 3 ? 24 : ph == 2 ? 20 : 16, ph == 3 ? 280 : ph == 2 ? 260 : 240); b.shot = 3.2f / aggr; break;
        case 6: { b.spiral += .35f; for (int i = 0; i < 2; i++) { shot(b.spiral + i * kPi, 260); shot(b.spiral + i * kPi + .5f, 260); } b.shot = .15f / aggr; break; }
        case 7: { b.spiral -= .5f; const int arms = ph == 3 ? 4 : 3; for (int i = 0; i < arms; i++) shot(b.spiral + kPi2 * i / arms + kPi, 280); b.shot = .15f / aggr; break; }
        case 8: {  // four fast lances with a trail
            const float base = std::atan2(playerY - b.y, playerX - b.x);
            for (int i = 0; i < 4; i++) for (int j = 0; j < 6; j++) {
                const float a = base + i * kPi / 2 + .12f;
                shot(a, 400, -std::cos(a) * 16 * j * k, -std::sin(a) * 16 * j * k);
            }
            b.shot = 2.8f / aggr; break;
        }
        case 9: radial(ph == 3 ? 20 : ph == 2 ? 16 : 12); aimed(ph == 3 ? 7 : 5, .12f); b.shot = 2.4f / aggr; break;
        case 12: {  // blink near the player, then fire a volley
            const float a = rnd(0, kPi2), r = rnd(200, 280) * k;
            b.x = playerX + std::cos(a) * r; b.y = playerY + std::sin(a) * r;
            emit(EvType::Teleport, b.x, b.y, b.r * k, 1, .4f, .9f);
            bossAimedVolley(); b.burstLeft = ph == 3 ? 2 : 1; b.burstT = .5f; b.shot = 2.5f / aggr; break;
        }
        case 15: aimed(ph == 3 ? 12 : ph == 2 ? 9 : 6, .2f, 260); radial(ph == 3 ? 16 : 10); b.shot = 1.5f / aggr; break;
        default: radial(8); b.shot = 2; break;
    }
}

void Game::updateEnemies(float dt) {
    const float damageMul = shieldActive(companionIndex) ? .45f : 1.0f;
    const float k = 2.0f / height;  // px -> world
    std::vector<Enemy> spawned;     // spawned during the loop (hive drones)
    for (auto& e : enemies) {
        const float dx = playerX - e.x, dy = playerY - e.y;
        const int bt = behaviorOf(e.type);
        const float d = std::max(.001f, std::hypot(dx, dy)), a = std::atan2(dy, dx), dpx = d / k;
        e.slow = std::max(0.0f, e.slow - dt); e.frozen = std::max(0.0f, e.frozen - dt);
        if (e.burn > 0) { e.burn -= dt; e.hp -= 5.0f * dt; }
        const float c = std::cos(a), s = std::sin(a), sp = e.speed * k * (e.slow > 0 ? .5f : 1.0f) * (e.frozen > 0 ? 0.0f : 1.0f);
        e.touchCd = std::max(0.0f, e.touchCd - dt);
        if (bt == SHOOTER || bt == SNIPER || bt == ORBITER) {
            const float desired = e.type == RANGER ? 300 : (e.type == SORCERER ? 260 : (bt == SHOOTER ? 270 : (bt == SNIPER ? 490 : 180)));
            if (dpx > desired + 35) { e.x += c * sp * dt; e.y += s * sp * dt; }
            else if (dpx < desired - 35) { e.x -= c * sp * dt; e.y -= s * sp * dt; }
            if (bt == ORBITER) {
                e.x += std::cos(a + kPi / 2) * sp * .7f * dt;
                e.y += std::sin(a + kPi / 2) * sp * .7f * dt;
            }
            e.shot -= dt;
            if (e.shot <= 0) {
                e.shot = bt == SNIPER ? 2.4f : (bt == ORBITER ? 1.6f : 1.9f);
                const float bs = bt == SNIPER ? 520 : (bt == ORBITER ? 260 : 280);
                const float v = bs * k;
                bullets.push_back({e.x, e.y, c * v, s * v, 3, bt == SNIPER ? 5.0f : 6.0f, e.bullet, true, KIND_ENEMY});
                bullets.back().seek = e.type == SORCERER;
            }
        } else if (bt == HEALER) {
            if (dpx < 260) { e.x -= c * sp * dt; e.y -= s * sp * dt; }
            else if (dpx > 340) { e.x += c * sp * dt; e.y += s * sp * dt; }
            e.timer -= dt;
            if (e.timer <= 0) {
                e.timer = e.type == HEALER2 ? 2.5f : 3.0f;
                const float amount = bt == HEALER && e.type == HEALER2 ? 60.0f : 25.0f + wave * 2.0f;
                bool any = false;
                for (auto& ally : enemies) {
                    if (&ally == &e || ally.hp <= 0 || ally.hp >= ally.maxHp) continue;
                    if (std::hypot(ally.x - e.x, ally.y - e.y) < (e.type == HEALER2 ? 220 : 200) * k) { ally.hp = std::min(ally.maxHp, ally.hp + amount); any = true; }
                }
                if (any) emit(EvType::Heal, e.x, e.y, 200, .49f, 1.0f, .69f);
            }
        } else if (bt == GHOST) {
            e.timer -= dt;
            if (e.timer <= 0 && dpx > 160) {  // blink to a random spot around the player
                e.timer = e.type == WRAITH ? 3.0f : 3.5f;
                emit(EvType::Teleport, e.x, e.y, e.r, 1, 1, 1);
                const float ta = rnd(0, 2 * kPi), tr = rnd(150, 240) * k;
                e.x = playerX + std::cos(ta) * tr;
                e.y = playerY + std::sin(ta) * tr;
                emit(EvType::Teleport, e.x, e.y, e.r, .88f, .88f, 1);
            } else {
                e.x += c * sp * dt;
                e.y += s * sp * dt;
            }
        } else if (bt == DASHER) {
            e.timer -= dt;
            if (e.state == 0) {
                e.x += c * sp * .6f * dt;
                e.y += s * sp * .6f * dt;
                if (dpx < 260 && e.timer <= 0) { e.state = 1; e.timer = .4f; }
            } else if (e.state == 1) {
                if (e.timer <= 0) { e.state = 2; e.timer = .35f; e.phase = a; }  // lock the dash direction
            } else {
                e.x += std::cos(e.phase) * sp * (e.type == ASSASSIN ? 4.0f : 3.0f) * dt;
                e.y += std::sin(e.phase) * sp * (e.type == ASSASSIN ? 4.0f : 3.0f) * dt;
                if (e.timer <= 0) { e.state = 0; e.timer = 1.2f; }
            }
        } else if (bt == BERSERKER) {  // faster and angrier as its health drops
            const float rage = 1.0f + (1.0f - std::max(0.0f, e.hp / e.maxHp)) * 1.1f;
            const float s2 = std::min(sp * rage, 196.0f * 1.3f * k);
            e.x += c * s2 * dt;
            e.y += s * s2 * dt;
        } else if (bt == BOMBER) {
            if (dpx > e.r + 16 + 15) { e.x += c * sp * dt; e.y += s * sp * dt; }
        } else if (bt == MINELAYER) {
            if (dpx > 390) { e.x += c * sp * dt; e.y += s * sp * dt; }
            else if (dpx < 260) { e.x -= c * sp * dt; e.y -= s * sp * dt; }
            const float w = std::sin(e.phase) * sp * .5f * dt;
            e.x += std::cos(a + kPi / 2) * w;
            e.y += std::sin(a + kPi / 2) * w;
            e.phase += dt;
            e.shot -= dt;
            if (e.shot <= 0) {
                e.shot = 3.4f;
                int mines = 0;
                for (const Bullet& bl : bullets) if (bl.mine) mines++;
                if (mines < 14) {
                    Bullet m{e.x, e.y, 0, 0, 9.0f, 12, e.bullet, true, KIND_MINE};
                    m.mine = true;
                    m.arm = .9f;
                    bullets.push_back(m);
                }
            }
        } else if (bt == VORTEX) {
            e.timer += dt * 2.6f;  // spin angle (visual)
            if (dpx > 250) { e.x += c * sp * dt; e.y += s * sp * dt; }
            else if (dpx < 175) { e.x -= c * sp * .7f * dt; e.y -= s * sp * .7f * dt; }
            const float R = 330;
            if (dpx < R) {  // gravity field drags the player in
                const float pull = (26.0f + 80.0f * (1.0f - dpx / R)) * k;
                playerX -= c * pull * dt;
                playerY -= s * pull * dt;
            }
        } else if (bt == LANCER) {
            if (e.state == 0) {
                if (dpx > 520) { e.x += c * sp * dt; e.y += s * sp * dt; }
                else if (dpx < 380) { e.x -= c * sp * dt; e.y -= s * sp * dt; }
                e.shot -= dt;
                if (e.shot <= 0 && dpx < 660) { e.state = 1; e.timer = 1.0f; e.phase = a; }
            } else if (e.state == 1) {  // aim: follows you, then locks the direction
                e.timer -= dt;
                if (e.timer > .35f) e.phase = a;
                if (e.timer <= 0) { e.state = 2; e.burst = 3; e.timer = 0; }
            } else {
                e.timer -= dt;
                if (e.timer <= 0) {
                    e.timer = .09f;
                    const float ca = std::cos(e.phase), sa = std::sin(e.phase), v = 760 * k;
                    bullets.push_back({e.x + ca * e.r * k, e.y + sa * e.r * k, ca * v, sa * v, 1.4f, 5, e.bullet, true, KIND_LANCER});
                    if (--e.burst <= 0) { e.state = 0; e.shot = 2.4f; }
                }
            }
        } else if (bt == HIVE) {
            if (dpx > 340) { e.x += c * sp * dt; e.y += s * sp * dt; }
            else if (dpx < 240) { e.x -= c * sp * dt; e.y -= s * sp * dt; }
            e.shot -= dt;
            if (e.shot <= 0) {
                e.shot = 3.4f;
                int mine = 0;
                for (const Enemy& o : enemies) if (o.owner == e.uid && o.hp > 0) mine++;
                if (mine < 6 && (int)(enemies.size() + spawned.size()) < kMaxEnemies - 2)
                    for (int i = 0; i < 2; i++) {
                        Enemy drone = makeEnemy(SWARM, e.x + rnd(-18, 18) * k, e.y + rnd(-18, 18) * k);
                        drone.owner = e.uid;
                        spawned.push_back(drone);
                    }
                emit(EvType::Heal, e.x, e.y, 60, .24f, 1.0f, .64f);
            }
        } else {
            e.x += c * sp * dt;
            e.y += s * sp * dt;
        }
        if (d < (e.r + 16) * k && e.touchCd <= 0) {
            playerHp = std::max(0.0f, playerHp - e.touch * damageMul);
            e.touchCd = .5f;
            hitTimer = .12f;
            emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
            if (bt == BOMBER) {  // detonates on contact
                if (e.type == BOMBER2) explode(e.x, e.y, 120, 35.0f); else if (e.type == BOMBER2) explode(e.x, e.y, 120, 35.0f); else explode(e.x, e.y, 90, 25.0f + wave * 2.0f);
                e.hp = 0;
            }
        }
    }
    enemies.insert(enemies.end(), spawned.begin(), spawned.end());
}

void Game::explode(float x, float y, float radiusPx, float damage) {
    const float r = radiusPx * 2.0f / height;
    for (auto& e : enemies) if (e.hp > 0 && std::hypot(e.x - x, e.y - y) < r + e.r * 2.0f / height) e.hp -= damage;
    if (boss.active && std::hypot(boss.x - x, boss.y - y) < r + boss.r * 2.0f / height) boss.hp -= damage * .35f;
    emit(EvType::Explosion, x, y, radiusPx, 1.0f, .55f, .2f);
}

void Game::weaponHit(Bullet& b, float x, float y, int uid) {
    if (b.kind < KIND_WEAPON) return;
    const int w = b.kind - KIND_WEAPON;
    const float k = 2.0f / height;
    auto nearest = [&](float fx, float fy, int skipUid, float maxPx) {
        int best = -1; float bd = maxPx * k * maxPx * k;
        for (int i = 0; i < (int)enemies.size(); i++) {
            if (enemies[i].hp <= 0 || enemies[i].uid == skipUid) continue;
            const float dx = enemies[i].x - fx, dy = enemies[i].y - fy, dd = dx * dx + dy * dy;
            if (dd < bd) { bd = dd; best = i; }
        }
        return best;
    };
    const bool evo = evolved(w);
    if (evo) {  // evolution extras on top of the base effect
        switch (w) {
            case 0: explode(x, y, 90, b.damage * .9f); break;                                  // meteor shot
            case 2: explode(x, y, 90, b.damage * .6f); break;                                  // inferno breath
            case 5: explode(x, y, 260, b.damage * 1.6f); break;                                // supernova
            case 8: explode(x, y, 150, b.damage * .8f); break;                                 // apocalypse
            case 10: for (auto& e : enemies) if (e.uid == uid && e.hp < e.maxHp * .3f) e.hp = 0; break;  // headhunter execute
            case 9: case 11: {                                                                 // black hole / singularity: pull
                const float R = (w == 11 ? 500 : 220) * k, pull = (w == 11 ? 90 : 60) * k;
                for (auto& e : enemies) {
                    const float dx = x - e.x, dy = y - e.y, d = std::hypot(dx, dy);
                    if (d < R && d > .001f) { e.x += dx / d * std::min(pull, d); e.y += dy / d * std::min(pull, d); }
                }
                break;
            }
            default: break;
        }
    }
    switch (w) {
        case 2: for (auto& e : enemies) if (e.uid == uid) e.burn = evo ? 3.5f : 2.0f; break;                 // flame: ignite
        case 4: for (auto& e : enemies) if (e.uid == uid) e.slow = evo ? 3.5f : 2.5f; break;                 // cryo: freeze-slow
        case 5: explode(x, y, 70, b.damage * .8f); break;                                       // rocket
        case 6: {                                                                               // disc: bounce to the next enemy
            const int n = nearest(x, y, uid, 300);
            if (n >= 0) {
                const float sp = std::hypot(b.vx, b.vy), a = std::atan2(enemies[n].y - y, enemies[n].x - x);
                b.vx = std::cos(a) * sp; b.vy = std::sin(a) * sp; b.life = std::max(b.life, .8f);
            }
            break;
        }
        case 7: {                                                                               // chain lightning to 2 more targets
            int from = uid, cx = 0; float fx = x, fy = y;
            for (int hop = 0; hop < (evo ? 5 : 2); hop++) {
                const int n = nearest(fx, fy, from, 150);
                if (n < 0) break;
                enemies[n].hp -= b.damage * .6f; from = enemies[n].uid; fx = enemies[n].x; fy = enemies[n].y; cx++;
                emit(EvType::EnemyHit, fx, fy, 8, .5f, .8f, 1.0f);
            }
            (void)cx;
            break;
        }
        case 9:                                                                                 // grenade: blast + cluster bomblets
            explode(x, y, 90, b.damage);
            for (int i = 0; i < 3; i++) {
                const float a = rnd(0, 2 * kPi), r = rnd(30, 70) * k;
                explode(x + std::cos(a) * r, y + std::sin(a) * r, 55, b.damage * .4f);
            }
            break;
        case 11: explode(x, y, 130, b.damage * .6f); break;                                     // rift blast
        default: break;
    }
}

void Game::updateBullets(float dt) {
    const int homing = upLevel[UP_HOMING];
    for (auto& b : bullets) {
        if (b.seek && b.enemy && b.life > 0) {  // homing bolt: turn towards the player at a limited rate
            const float sp2 = std::hypot(b.vx, b.vy), cur = std::atan2(b.vy, b.vx);
            float diff = std::atan2(playerY - b.y, playerX - b.x) - cur;
            while (diff > kPi) diff -= 2 * kPi;
            while (diff < -kPi) diff += 2 * kPi;
            const float na = cur + std::clamp(diff, -1.8f * dt, 1.8f * dt);
            b.vx = std::cos(na) * sp2; b.vy = std::sin(na) * sp2;
        }
        const bool swarm = b.kind == KIND_WEAPON + 8;
        if ((homing > 0 || swarm || rb[RB_HOMING] > 0) && !b.enemy && b.life > 0) {  // steer towards the nearest enemy
            int best = -1;
            float bd = 1e9f;
            for (int i = 0; i < (int)enemies.size(); i++) {
                const float dx = enemies[i].x - b.x, dy = enemies[i].y - b.y, dd = dx * dx + dy * dy;
                if (enemies[i].hp > 0 && dd < bd) { bd = dd; best = i; }
            }
            if (best >= 0) {
                const float speed = std::hypot(b.vx, b.vy), cur = std::atan2(b.vy, b.vx);
                const float want = std::atan2(enemies[best].y - b.y, enemies[best].x - b.x);
                const float maxTurn = (2.0f + (swarm ? 4.0f : (float)homing) + rb[RB_HOMING] * 8.0f) * dt;
                const float diff = std::clamp(std::remainder(want - cur, 2 * kPi), -maxTurn, maxTurn);
                b.vx = std::cos(cur + diff) * speed;
                b.vy = std::sin(cur + diff) * speed;
            }
        }
        b.x += b.vx * dt; b.y += b.vy * dt; b.life -= dt;
    }
    const float damageMul = shieldActive(companionIndex) ? .45f : 1.0f;
    for (auto& b : bullets) {
        if (b.life <= 0) continue;
        if (b.enemy) {
            if (b.mine && b.arm > 0) { b.arm -= dt; continue; }  // still arming
            if (std::hypot(b.x - playerX, b.y - playerY) < (b.r + 16) * 2 / height) {
                playerHp = std::max(0.0f, playerHp - b.damage * damageMul);
                if (b.mine) emit(EvType::Explosion, b.x, b.y, 40, 1.0f, .7f, 0);
                b.life = 0;
                hitTimer = .12f;
                emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
            }
        } else {
            for (auto& e : enemies)
                if (e.hp > 0 && e.uid != b.lastUid && std::hypot(b.x - e.x, b.y - e.y) < (b.r + e.r) * 2 / height) {
                    e.hp -= b.damage;
                    emit(EvType::EnemyHit, b.x, b.y, b.r, kEnemyDefs[e.type].cr, kEnemyDefs[e.type].cg, kEnemyDefs[e.type].cb);
                    if (!b.enemy && rnd(0, 1) < rb[RB_EXPLOSIVE] * .4f) explode(b.x, b.y, 60, b.damage * .5f);
                    if (rnd(0, 1) < rb[RB_FREEZE]) e.slow = 2.0f;
                    if (rb[RB_CHAIN] > 0 && rnd(0, 1) < rb[RB_CHAIN]) {  // chain master: arc to the nearest other enemy
                        for (auto& o : enemies) if (o.uid != e.uid && o.hp > 0 && std::hypot(o.x - e.x, o.y - e.y) < 160 * 2.0f / height) { o.hp -= b.damage * .6f; break; }
                    }
                    if (rnd(0, 1) < rb[RB_LIFESTEAL]) playerHp = std::min(playerMaxHp, playerHp + 2.0f);
                    const int ex = upLevel[UP_EXPLOSIVE];
                    if (ex > 0) explode(b.x, b.y, 55.0f + 8.0f * ex, b.damage * (.3f + .1f * ex));
                    weaponHit(b, e.x, e.y, e.uid);
                    if (b.pierce > 0) { b.pierce--; b.lastUid = e.uid; }
                    else b.life = 0;
                    break;
                }
            if (b.life > 0 && boss.active && std::hypot(b.x - boss.x, b.y - boss.y) < (b.r + boss.r) * 2 / height) {
                boss.hp -= b.damage * (b.kind >= KIND_WEAPON ? .35f : 1.0f);
                weaponHit(b, boss.x, boss.y, -2);
                b.life = 0;
                emit(EvType::BossHit, b.x, b.y, b.r, 1.0f, .3f, .55f);
            }
        }
    }
}

namespace {
constexpr float kPkWeight[kPickupKinds] = {3, 3, 2, 2, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2};
constexpr int kPkTempUp[kPickupKinds] = {-1, -1, -1, -1, -1, -1, -1, -1, UP_PIERCE, UP_LIFESTEAL, UP_EXPLOSIVE, UP_HOMING, UP_REGEN, UP_XPBOOST};
}  // namespace

void Game::maybeDrop(const Enemy& e) {
    sinceDrop++;
    float chance = .04f + sinceDrop * .0012f;  // pity timer, as in the original
    if (e.type == ELITE) chance = .28f;
    else if (e.type == TANK || e.type == HIVE) chance = std::max(chance, .14f);
    chance = std::min(1.0f, chance * (1.0f + .25f * upLevel[UP_SCAVENGER]));
    if (rnd(0, 1) >= chance) return;
    const float hpR = playerHp / std::max(1.0f, playerMaxHp);
    float w[kPickupKinds], total = 0;
    for (int i = 0; i < kPickupKinds; i++) {
        w[i] = kPkWeight[i];
        if (i == PK_HEAL) w[i] = hpR < .4f ? w[i] * 3 : (hpR > .9f ? 0 : w[i]);
        total += w[i];
    }
    float n = rnd(0, total);
    int kind = PK_SHIELD;
    for (int i = 0; i < kPickupKinds; i++) { n -= w[i]; if (n <= 0) { kind = i; break; } }
    if (pickups.size() >= 5) pickups.erase(pickups.begin());
    pickups.push_back({kind, e.x, e.y, 14.0f, rnd(0, 6)});
    sinceDrop = 0;
}

void Game::applyPickup(int kind) {
    const float k = 2.0f / height;
    emit(EvType::OrbPickup, playerX, playerY, 20, 1, 1, 1, kind);
    if (kPkTempUp[kind] >= 0) {  // temp upgrade: +1 level (up to max), timer reset to 10 s
        const int id = kPkTempUp[kind];
        upLevel[id] = std::min(kUpgrades[id].maxLevel, upLevel[id] + 1);
        tempTimer[id] = 10.0f;
        return;
    }
    switch (kind) {
        case PK_OVERDRIVE: tOverdrive = 10; break;
        case PK_SHIELD: tShield = 10; break;
        case PK_MAGNET: tMagnet = 10; break;
        case PK_HEAL: playerHp = std::min(playerMaxHp, playerHp + playerMaxHp * .3f); emit(EvType::Heal, playerX, playerY, 24, .3f, 1, .7f); break;
        case PK_NOVA: explode(playerX, playerY, 330, 140.0f + wave * 7.0f);
            for (auto& b : bullets) if (b.enemy && std::hypot(b.x - playerX, b.y - playerY) < 330 * k) b.life = 0;
            break;
        case PK_FREEZE:
            for (auto& e : enemies) e.frozen = 4.0f;
            if (boss.active) boss.frozen = 1.5f;
            emit(EvType::Explosion, playerX, playerY, 420, .6f, .9f, 1);
            break;
        case PK_BOLT: {
            const float dmg = 90.0f + wave * 6.0f;
            std::vector<int> idx;
            for (int i = 0; i < (int)enemies.size(); i++) if (enemies[i].hp > 0) idx.push_back(i);
            std::sort(idx.begin(), idx.end(), [&](int a, int b) {
                return std::hypot(enemies[a].x - playerX, enemies[a].y - playerY) < std::hypot(enemies[b].x - playerX, enemies[b].y - playerY); });
            for (int i = 0; i < (int)idx.size() && i < 7; i++) {
                enemies[idx[i]].hp -= dmg;
                emit(EvType::EnemyHit, enemies[idx[i]].x, enemies[idx[i]].y, 10, 1, .95f, .4f);
            }
            break;
        }
        case PK_COINS: shards += 1.0f + wave * .1f; break;
        default: break;
    }
}

void Game::updatePickups(float dt) {
    tOverdrive = std::max(0.0f, tOverdrive - dt); tShield = std::max(0.0f, tShield - dt); tMagnet = std::max(0.0f, tMagnet - dt);
    const float k = 2.0f / height;
    for (size_t i = pickups.size(); i-- > 0;) {
        Pickup& c = pickups[i];
        c.life -= dt; c.t += dt;
        const float dx = playerX - c.x, dy = playerY - c.y, d = std::hypot(dx, dy);
        if (d < 130 * k && d > .001f) { const float sp = 220 * k * dt; c.x += dx / d * std::min(sp, d); c.y += dy / d * std::min(sp, d); }
        if (d < 26 * k) { applyPickup(c.kind); pickups.erase(pickups.begin() + i); continue; }
        if (c.life <= 0) pickups.erase(pickups.begin() + i);
    }
}

void Game::cleanup() {
    std::vector<Enemy> splitChildren;
    for (auto it = enemies.begin(); it != enemies.end();) {
        if (it->hp <= 0) {
            emit(EvType::EnemyKill, it->x, it->y, it->r, kEnemyDefs[it->type].cr, kEnemyDefs[it->type].cg, kEnemyDefs[it->type].cb, it->type);
            dropOrbs(*it);
            maybeDrop(*it);
            kills++;
            if (nukeUnlocked() && nukeReady < nukeMaxReady()) {
                nukeCharge += 6.0f * (1.0f + rb[RB_NUKERATE] + .25f * upLevel[UP_NUKE_RATE]);
                while (nukeCharge >= 100 && nukeReady < nukeMaxReady()) { nukeCharge -= 100; nukeReady++; }
                if (nukeReady >= nukeMaxReady()) nukeCharge = 0;
            }
            if (upLevel[UP_STREAK] > 0) { streakN = std::min(10, streakN + 1); streakT = 3; }
            if (upLevel[UP_LIFESTEAL] > 0) playerHp = std::min(playerMaxHp, playerHp + (float)upLevel[UP_LIFESTEAL]);
            if (behaviorOf(it->type) == SPLITTER) {
                for (int n = 0, cnt = it->type == SHIFTER ? 4 : 3; n < cnt && (int)(enemies.size() + splitChildren.size()) < kMaxEnemies; n++) {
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
                                 [this](const Bullet& b) { return b.life <= 0 || std::abs(b.x - playerX) > 2.5f || std::abs(b.y - playerY) > 2; }),
                  bullets.end());
    if (boss.active && boss.hp <= 0) {
        emit(EvType::BossKill, boss.x, boss.y, boss.r, 1.0f, .3f, .55f);
        pickups.push_back({PK_HEAL, boss.x - 24 * 2.0f / height, boss.y, 14.0f, 0});
        pickups.push_back({(int)rnd(0, kPickupKinds - .01f), boss.x + 24 * 2.0f / height, boss.y, 14.0f, 0});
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
    if (spawnLeft <= 0 && enemies.empty() && !boss.active && storyLevel > 0) { finishStory(); return; }
    if (spawnLeft <= 0 && enemies.empty() && !boss.active) {
        if (waveEvent >= 0) {  // event cleared: small XP reward scaled with the risk
            const int id = waveEvent, n = (id == 1 || id == 3 || id == 0) ? 6 : 3;
            for (int i = 0; i < n; i++) { const float a = rnd(0, 2 * kPi), r = rnd(50, 120) * 2.0f / height; orbs.push_back({playerX + std::cos(a) * r, playerY + std::sin(a) * r, 12, 0}); }
            waveEvent = -1;
        }
        wave++;
        beginWave();
    }
}

bool Game::nuke() {
    if (!nukeUnlocked() || nukeReady <= 0 || levelUpPending || gameOver || storyWon) return false;
    nukeReady--;
    const float k = 2.0f / height, radius = std::min(450.0f, 280.0f + 28.33f * upLevel[UP_NUKE_RADIUS]);
    const float dmg = std::min(550.0f, 230.0f + 40.0f * upLevel[UP_NUKE_DMG]) * (1.0f + rb[RB_NUKEDMG]);
    emit(EvType::Explosion, playerX, playerY, radius, 1, 1, 1);
    emit(EvType::Explosion, playerX, playerY, radius * .6f, .6f, .9f, 1);
    for (auto& e : enemies) {
        if (e.hp <= 0) continue;
        const float dx = e.x - playerX, dy = e.y - playerY, d = std::hypot(dx, dy) / k;
        if (d < radius + e.r) {
            e.hp -= dmg * (1.0f - std::min(1.0f, d / radius) * .5f);
            const float a = std::atan2(dy, dx);
            e.x += std::cos(a) * 60 * k; e.y += std::sin(a) * 60 * k;
        }
    }
    if (boss.active && std::hypot(boss.x - playerX, boss.y - playerY) / k < radius + boss.r) boss.hp -= dmg * .35f;
    for (auto& b : bullets) if (b.enemy && std::hypot(b.x - playerX, b.y - playerY) / k < radius) b.life = 0;  // clears hostile bullets
    return true;
}

bool Game::dash() {
    if (dashCd > 0 || dashT > 0 || levelUpPending || gameOver) return false;
    const float m = std::max(.001f, std::hypot(moveDx, moveDy));
    dashDx = moveDx / m; dashDy = moveDy / m;
    dashT = .36f; dashCd = 10.0f; invuln = 2.0f;
    emit(EvType::Teleport, playerX, playerY, 16, .3f, .9f, 1.0f);
    return true;
}

void Game::update(float dt) {
    if (levelUpPending || gameOver || storyWon) return;  // paused: picking an upgrade / run finished / level cleared
    dt = std::clamp(dt, 0.0f, .05f);
    const float hpBefore = playerHp;
    dashCd = std::max(0.0f, dashCd - dt);
    invuln = std::max(0.0f, invuln - dt);
    const float aspect = (float)width / height;
    updatePlayer(dt, aspect);

    spawnTimer_ -= dt;
    if (spawnLeft > 0 && spawnTimer_ <= 0 && (int)enemies.size() < kMaxEnemies) {
        spawnEnemy();
        spawnLeft--;
        spawnTimer_ = std::max(.1f, .6f - wave * .008f) * evGap / spawnRateMul;
    }

    updatePlayerWeapons(dt, aspect);
    updateBoss(dt);
    updateEnemies(dt);
    updateBullets(dt);
    if (bullets.size() > 1400) {  // hard cap: drop the oldest hostile bullets first (keeps frame time bounded in bullet hells)
        size_t drop = bullets.size() - 1400;
        std::vector<Bullet> kept; kept.reserve(1400);
        for (auto& b : bullets) { if (drop > 0 && b.enemy) { drop--; continue; } kept.push_back(b); }
        bullets.swap(kept);
    }
    if (playerHp < hpBefore) {  // dash i-frames, then plating damage reduction
        const float red = (invuln > 0 || tShield > 0) ? 1.0f : std::min(.28f, .04f * eff(UP_PLATING) + rb[RB_DR] / 100.0f);
        playerHp = hpBefore - (hpBefore - playerHp) * (1.0f - red);
    }
    streakT -= dt; if (streakT <= 0) streakN = 0;
    if (upLevel[UP_THORNS] > 0) {  // thorns: contact aura (the original applies it every frame; scaled by dt*60 to stay frame-rate independent)
        const float rad = (45.0f + 15.0f * upLevel[UP_THORNS]) * 2.0f / height, dmg = (2.0f + 2.0f * upLevel[UP_THORNS]) * dt * 60.0f;
        for (auto& e : enemies) if (e.hp > 0 && std::hypot(e.x - playerX, e.y - playerY) < rad) e.hp -= dmg;
    }
    if (rb[RB_REGEN] > 0) playerHp = std::min(playerMaxHp, playerHp + rb[RB_REGEN] * dt);
    {   // keep the fight with the player: units left far behind are recycled onto the spawn ring (unbounded world)
        const float far = std::max(width, height) * 1.5f * 2.0f / height, ring = (std::max(width, height) * .62f + 80) * 2.0f / height;
        auto recycle = [&](float& x, float& y) {
            if (std::hypot(x - playerX, y - playerY) > far) { const float a = rnd(0, 2 * kPi); x = playerX + std::cos(a) * ring; y = playerY + std::sin(a) * ring; }
        };
        for (auto& e : enemies) recycle(e.x, e.y);
        if (boss.active) recycle(boss.x, boss.y);
    }
    updateBlades(dt);
    updatePickups(dt);
    cleanup();
    updateOrbs(dt);
    for (int i = 0; i < kUpgradeCount; i++)  // temporary upgrades expire
        if ((kUpgrades[i].temp || i == UP_BLADES) && upLevel[i] > 0) {
            tempTimer[i] -= dt;
            if (tempTimer[i] <= 0) upLevel[i] = 0;
        }
    if (upLevel[UP_REGEN] > 0) playerHp = std::min(playerMaxHp, playerHp + .8f * eff(UP_REGEN) * dt);
}


// ------------------------------------------------------------------ progression
float Game::damageMul() const {
    const float streak = streakN > 0 ? 1.0f + streakN * .012f * eff(UP_STREAK) : 1.0f;
    const float berserk = 1.0f + rb[RB_BERSERK] * (1.0f - std::clamp(playerHp / playerMaxHp, 0.0f, 1.0f));
    return std::min(base::DMG_MUL_CAP + rb[RB_DAMAGE], 1.0f + base::DMG_STEP * eff(UP_CALIBER) + rb[RB_DAMAGE]) * streak * berserk;
}
float Game::speedMul() const { return std::min(base::SPEED_MUL_CAP, 1.0f + base::SPEED_STEP * eff(UP_REACTOR) + rb[RB_SPEED]); }
float Game::fireInterval() const {
    const float sps = std::min(5.0f, base::RATE_BASE_SPS + base::RATE_SPS_STEP * eff(UP_OVERCLOCK));
    float iv = 1.0f / (sps * (1.0f + rb[RB_RATE]));
    if (tOverdrive > 0) iv = std::max(.09f, iv / 1.6f);  // overdrive pickup
    if (upLevel[UP_ADRENALINE] > 0 && playerHp / playerMaxHp < .4f) iv *= 1.0f - .08f * eff(UP_ADRENALINE);  // adrenaline
    return std::max(base::RATE_MIN, iv);
}
float Game::magnetRadius() const {
    if (tMagnet > 0) return 6000.0f;  // magnet pickup: everything flies to the player
    const float r = base::MAGNET * std::min(base::MAGNET_MUL_CAP, 1.0f + base::MAGNET_STEP * eff(UP_MAGNET));
    return std::min(base::MAGNET * base::MAGNET_MUL_CAP, r * (1.0f + .25f * eff(UP_ORBMAGNET) + rb[RB_MAGNET]));
}
float Game::critChance() const { return std::min(base::CRIT_CAP, base::CRIT + base::CRIT_STEP * eff(UP_CRIT) + rb[RB_CRIT]); }
float Game::critMul() const { return std::min(base::CRITDMG_CAP, base::CRITDMG + base::CRITDMG_STEP * eff(UP_CRITDMG) + rb[RB_CRITDMG]); }

void Game::dropOrbs(const Enemy& e) {
    if (orbs.size() >= 600) return;
    orbs.push_back({e.x + rnd(-20, 20) * 2.0f / height, e.y + rnd(-20, 20) * 2.0f / height, kEnemyDefs[e.type].val * evVal, 0});
}

void Game::updateOrbs(float dt) {
    orbMergeTimer_ -= dt;
    if (orbMergeTimer_ <= 0) {  // merge crowded orbs to keep counts low (ORB_MERGE_* in orb.js)
        orbMergeTimer_ = .5f;
        const int n = (int)orbs.size();
        if (n >= 20) {
            const float rad = 48.0f * 2.0f / height;
            std::vector<char> dead(n, 0);
            for (int i = 0; i < n && i < 300; i++) {
                if (dead[i]) continue;
                for (int j = i + 1; j < n && j < 300; j++)
                    if (!dead[j] && orbs[i].kind == orbs[j].kind && std::hypot(orbs[i].x - orbs[j].x, orbs[i].y - orbs[j].y) < rad) {
                        orbs[i].v += orbs[j].v;
                        dead[j] = 1;
                    }
            }
            size_t w = 0;
            for (int i = 0; i < n; i++) if (!dead[i]) orbs[w++] = orbs[i];
            orbs.resize(w);
        }
    }
    const float mag = magnetRadius() * 2.0f / height, pickup = (16 + 9) * 2.0f / height;
    for (int i = (int)orbs.size() - 1; i >= 0; i--) {
        Orb& o = orbs[i];
        float d = std::hypot(playerX - o.x, playerY - o.y);
        if (d < mag) {
            const float a = std::atan2(playerY - o.y, playerX - o.x);
            const float sp = (180.0f + (mag - d) * height) * 2.0f / height;
            o.x += std::cos(a) * sp * dt;
            o.y += std::sin(a) * sp * dt;
            d = std::hypot(playerX - o.x, playerY - o.y);
        }
        if (d < pickup) {
            emit(EvType::OrbPickup, o.x, o.y, 6, .32f, .95f, 1.0f);
            gainXp(o.v);
            orbs.erase(orbs.begin() + i);
            if (levelUpPending) break;
        }
    }
}

void Game::gainXp(float v) {
    xp += v * (1.0f + rb[RB_XP]) * (1.0f + .3f * eff(UP_XPBOOST)) * (1.0f + .08f * eff(UP_BRAINCHIP));
    while (xp >= xpNext) {
        xp -= xpNext;
        xpNext = level < base::XP_LINEAR_AFTER ? std::floor(xpNext * base::XP_MULT) : xpNext + base::XP_LINEAR_STEP;
        level++;
        pendingLevels_++;
        if (upLevel[UP_SURGE] > 0) playerHp = std::min(playerMaxHp, playerHp + playerMaxHp * .10f * eff(UP_SURGE));
    }
    if (pendingLevels_ > 0 && !levelUpPending) openLevelUp();
}

void Game::openLevelUp() {
    pendingLevels_--;
    int pool[kUpgradeCount], n = 0;
    for (int i = 0; i < kUpgradeCount; i++) if (!kUpgrades[i].temp && upLevel[i] < kUpgrades[i].maxLevel && (i < UP_NUKE_DMG || i >= UP_THORNS || nukeUnlocked())) pool[n++] = i;  // temp powers only drop from enemies
    if (n == 0) { playerHp = playerMaxHp; return; }  // everything maxed: just heal
    choiceCount = std::min(3, n);
    for (int k = 0; k < choiceCount; k++) {
        const int j = k + (int)rnd(0, (float)(n - k)) % (n - k);
        std::swap(pool[k], pool[j]);
        choices[k] = pool[k];
    }
    for (int k = 0; k < choiceCount; k++) {  // rarity roll: common 55 / rare 28 / epic 13 / legendary 4
        const float luck = std::min(35.0f, 6.0f * eff(UP_LUCK));  // luck moves weight from common to higher rarities
        const float r = rnd(0, 100) + luck * .8f;
        choiceRarity[k] = choices[k] == UP_DOUBLEPICK ? 3 : kUpgrades[choices[k]].temp ? 0 : (r < 55 ? 0 : r < 83 ? 1 : r < 96 ? 2 : 3);
    }
    if (level % 5 == 0 && choiceCount > 0 && choiceRarity[0] == 0 && !kUpgrades[choices[0]].temp) choiceRarity[0] = 1;  // every 5th level guarantees a rare card
    levelUpPending = true;
    emit(EvType::LevelUp, playerX, playerY, 16, 1.0f, .82f, .40f, level);
}

void Game::pickUpgrade(int slot) {
    if (!levelUpPending || slot < 0 || slot >= choiceCount) return;
    const int id = choices[slot];
    upLevel[id]++;
    if (id == UP_DOUBLEPICK) pendingLevels_++;  // grants one more pick round right away
    upBonus[id] += kRarityMult[choiceRarity[slot]] - 1.0f;
    if (id == UP_BLADES) tempTimer[id] = kBladeSeconds;
    else if (kUpgrades[id].temp) tempTimer[id] = kTempBaseDuration + kTempDurationStep * upLevel[UP_DURATION];
    if (id == UP_ARMOR) {
        playerMaxHp = std::min(base::HP_CAP + rb[RB_MAXHP], base::HP + rb[RB_MAXHP] + base::HP_STEP * eff(UP_ARMOR));
        playerHp = std::min(playerMaxHp, playerHp + base::HP_STEP);
    }
    levelUpPending = false;
    choiceCount = 0;
    if (pendingLevels_ > 0) openLevelUp();
}

}  // namespace neon
