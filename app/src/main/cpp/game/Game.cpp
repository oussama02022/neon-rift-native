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

int Game::maxRanged() const {
    if (wave < 4) return 0;
    if (wave < 10) return 1;
    if (wave < 22) return 2;
    if (wave < 40) return 3;
    return 3 + (wave - 40) / 12;
}

Enemy Game::makeEnemy(int type, float x, float y) {
    const EnemyDef& d = kEnemyDefs[type];
    const float hp = d.hp + wave * d.hpW;
    const float speed = std::min(d.speed + std::min(wave, 40) * d.spW, 196.0f);
    Enemy e{type, x, y, hp, d.r, speed, d.touch, d.bullet, rnd(.6f, 1.6f), rnd(0, 2 * kPi), 0};
    e.uid = nextUid_++;
    e.maxHp = hp;
    e.timer = type == HEALER ? 3.0f : (type == GHOST ? 3.5f : 0.0f);
    return e;
}

void Game::spawnOne(int type, float angle, float extra) {
    const float rad = std::max(width, height) * .62f + 80 + extra;
    const float reach = rad * 2.0f / height;
    enemies.push_back(makeEnemy(type, playerX + std::cos(angle) * reach, playerY + std::sin(angle) * reach));
}

void Game::spawnEnemy() {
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

void Game::updatePlayer(float dt, float aspect) {
    if (touchActive) {
        const JoystickGeometry joy = joystick();
        float dx = (touchX - joy.cx) / joy.maxTravel;
        float dy = (joy.cy - touchY) / joy.maxTravel;
        const float magnitude = std::hypot(dx, dy);
        if (magnitude > 1.0f) { dx /= magnitude; dy /= magnitude; }
        const float spd = base::SPEED * speedMul();
        playerX += dx * spd * dt * 2.0f / height;
        playerY += dy * spd * dt * 2.0f / height;
    }
    playerX = std::clamp(playerX, -aspect + .04f, aspect - .04f);
    playerY = std::clamp(playerY, -.94f, .94f);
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

    if (!(fireTimer_ <= 0 && (!enemies.empty() || boss.active))) return;

    int best = -1;
    float bd = 1e9f;
    for (int i = 0; i < (int)enemies.size(); i++) {
        const float dx = enemies[i].x - playerX, dy = enemies[i].y - playerY;
        if (std::abs(dx) > aspect + .2f || std::abs(dy) > 1.2f) continue;
        const float d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = i; }
    }
    const float sp = 650 * 2.0f / height;
    auto fireAt = [&](float tx, float ty) {
        const float aim = std::atan2(ty - playerY, tx - playerX);
        const int n = 1 + multiShot();
        for (int k = 0; k < n; k++) {
            const float a = aim + ((float)k - (n - 1) * .5f) * .14f;
            const bool crit = rnd(0, 1) < critChance();
            const float dmg = base::DMG * damageMul() * streakMul() * (1 + base::BULLET_SIZE_DMG_BONUS * upLevel[UP_GIANT]) * (crit ? critMul() : 1.0f);
            bullets.push_back({playerX + std::cos(a) * .04f, playerY + std::sin(a) * .04f, std::cos(a) * sp, std::sin(a) * sp,
                               1.2f, 4 * bulletSizeMul(), dmg, false, KIND_PRIMARY, crit, upLevel[UP_PIERCE]});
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
                               w.damage * damageMul() * streakMul() * (crit ? critMul() : 1.0f), false, KIND_WEAPON + secondaryIndex_, crit, upLevel[UP_PIERCE]});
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
    const float k = 2.0f / height;  // px -> world
    const float dx = playerX - boss.x, dy = playerY - boss.y;
    const float d = std::max(.001f, std::hypot(dx, dy)), a = std::atan2(dy, dx), dpx = d / k;
    boss.phase = boss.hp > boss.maxHp * .66f ? 1 : (boss.hp > boss.maxHp * .33f ? 2 : 3);
    const float speed = boss.speed * (1 + (boss.phase - 1) * .25f) * k;
    if (dpx > 280) { boss.x += std::cos(a) * speed * dt; boss.y += std::sin(a) * speed * dt; }
    else if (dpx < 220) { boss.x -= std::cos(a) * speed * .6f * dt; boss.y -= std::sin(a) * speed * .6f * dt; }
    boss.shot -= dt;
    boss.touchCd = std::max(0.0f, boss.touchCd - dt);
    if (boss.shot <= 0) {
        boss.shot = boss.phase == 3 ? .8f : (boss.phase == 2 ? 1.25f : 1.8f);
        const int n = boss.phase == 3 ? 16 : (boss.phase == 2 ? 12 : 8);
        boss.spiral += .23f;
        for (int i = 0; i < n; i++) {
            const float aa = boss.spiral + 2 * kPi * i / n, sp = (220 + boss.phase * 35) * k;
            bullets.push_back({boss.x, boss.y, std::cos(aa) * sp, std::sin(aa) * sp, 3, 6, 12, true, KIND_BOSS});
        }
        const float aim = std::atan2(playerY - boss.y, playerX - boss.x), sp = 330 * k;
        for (int i = 0; i < boss.phase * 2 + 1; i++) {
            const float aa = aim + (i - boss.phase) * .13f;
            bullets.push_back({boss.x, boss.y, std::cos(aa) * sp, std::sin(aa) * sp, 3, 6, 12, true, KIND_BOSS});
        }
    }
    if (d < (boss.r + 16) * k && boss.touchCd <= 0) {
        playerHp = std::max(0.0f, playerHp - 7 * damageTakenMul());
        boss.touchCd = .6f;
        hitTimer = .15f;
        emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
    }
}

void Game::updateEnemies(float dt) {
    const float taken = damageTakenMul();
    const float k = 2.0f / height;  // px -> world
    std::vector<Enemy> spawned;     // spawned during the loop (hive drones)
    for (auto& e : enemies) {
        const float dx = playerX - e.x, dy = playerY - e.y;
        const float d = std::max(.001f, std::hypot(dx, dy)), a = std::atan2(dy, dx), dpx = d / k;
        const float c = std::cos(a), s = std::sin(a), sp = e.speed * k;
        e.touchCd = std::max(0.0f, e.touchCd - dt);
        if (e.type == SHOOTER || e.type == SNIPER || e.type == ORBITER) {
            const float desired = e.type == SHOOTER ? 270 : (e.type == SNIPER ? 490 : 180);
            if (dpx > desired + 35) { e.x += c * sp * dt; e.y += s * sp * dt; }
            else if (dpx < desired - 35) { e.x -= c * sp * dt; e.y -= s * sp * dt; }
            if (e.type == ORBITER) {
                e.x += std::cos(a + kPi / 2) * sp * .7f * dt;
                e.y += std::sin(a + kPi / 2) * sp * .7f * dt;
            }
            e.shot -= dt;
            if (e.shot <= 0) {
                e.shot = e.type == SNIPER ? 2.4f : (e.type == ORBITER ? 1.6f : 1.9f);
                const float bs = e.type == SNIPER ? 520 : (e.type == ORBITER ? 260 : 280);
                const float v = bs * k;
                bullets.push_back({e.x, e.y, c * v, s * v, 3, e.type == SNIPER ? 5.0f : 6.0f, e.bullet, true, KIND_ENEMY});
            }
        } else if (e.type == HEALER) {
            if (dpx < 260) { e.x -= c * sp * dt; e.y -= s * sp * dt; }
            else if (dpx > 340) { e.x += c * sp * dt; e.y += s * sp * dt; }
            e.timer -= dt;
            if (e.timer <= 0) {
                e.timer = 3.0f;
                const float amount = 25.0f + wave * 2.0f;
                bool any = false;
                for (auto& ally : enemies) {
                    if (&ally == &e || ally.hp <= 0 || ally.hp >= ally.maxHp) continue;
                    if (std::hypot(ally.x - e.x, ally.y - e.y) < 200 * k) { ally.hp = std::min(ally.maxHp, ally.hp + amount); any = true; }
                }
                if (any) emit(EvType::Heal, e.x, e.y, 200, .49f, 1.0f, .69f);
            }
        } else if (e.type == GHOST) {
            e.timer -= dt;
            if (e.timer <= 0 && dpx > 160) {  // blink to a random spot around the player
                e.timer = 3.5f;
                emit(EvType::Teleport, e.x, e.y, e.r, 1, 1, 1);
                const float ta = rnd(0, 2 * kPi), tr = rnd(150, 240) * k;
                e.x = playerX + std::cos(ta) * tr;
                e.y = playerY + std::sin(ta) * tr;
                emit(EvType::Teleport, e.x, e.y, e.r, .88f, .88f, 1);
            } else {
                e.x += c * sp * dt;
                e.y += s * sp * dt;
            }
        } else if (e.type == DASHER) {
            e.timer -= dt;
            if (e.state == 0) {
                e.x += c * sp * .6f * dt;
                e.y += s * sp * .6f * dt;
                if (dpx < 260 && e.timer <= 0) { e.state = 1; e.timer = .4f; }
            } else if (e.state == 1) {
                if (e.timer <= 0) { e.state = 2; e.timer = .35f; e.phase = a; }  // lock the dash direction
            } else {
                e.x += std::cos(e.phase) * sp * 3 * dt;
                e.y += std::sin(e.phase) * sp * 3 * dt;
                if (e.timer <= 0) { e.state = 0; e.timer = 1.2f; }
            }
        } else if (e.type == BERSERKER) {  // faster and angrier as its health drops
            const float rage = 1.0f + (1.0f - std::max(0.0f, e.hp / e.maxHp)) * 1.1f;
            const float s2 = std::min(sp * rage, 196.0f * 1.3f * k);
            e.x += c * s2 * dt;
            e.y += s * s2 * dt;
        } else if (e.type == BOMBER) {
            if (dpx > e.r + 16 + 15) { e.x += c * sp * dt; e.y += s * sp * dt; }
        } else if (e.type == MINELAYER) {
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
        } else if (e.type == VORTEX) {
            e.timer += dt * 2.6f;  // spin angle (visual)
            if (dpx > 250) { e.x += c * sp * dt; e.y += s * sp * dt; }
            else if (dpx < 175) { e.x -= c * sp * .7f * dt; e.y -= s * sp * .7f * dt; }
            const float R = 330;
            if (dpx < R) {  // gravity field drags the player in
                const float pull = (26.0f + 80.0f * (1.0f - dpx / R)) * k;
                playerX -= c * pull * dt;
                playerY -= s * pull * dt;
            }
        } else if (e.type == LANCER) {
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
        } else if (e.type == HIVE) {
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
            playerHp = std::max(0.0f, playerHp - e.touch * taken);
            e.touchCd = .5f;
            hitTimer = .12f;
            emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
            if (e.type == BOMBER) {  // detonates on contact
                explode(e.x, e.y, 90, 25.0f + wave * 2.0f);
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

void Game::updateBullets(float dt) {
    const int homing = upLevel[UP_HOMING];
    for (auto& b : bullets) {
        if (homing > 0 && !b.enemy && b.life > 0) {  // steer towards the nearest enemy
            int best = -1;
            float bd = 1e9f;
            for (int i = 0; i < (int)enemies.size(); i++) {
                const float dx = enemies[i].x - b.x, dy = enemies[i].y - b.y, dd = dx * dx + dy * dy;
                if (enemies[i].hp > 0 && dd < bd) { bd = dd; best = i; }
            }
            if (best >= 0) {
                const float speed = std::hypot(b.vx, b.vy), cur = std::atan2(b.vy, b.vx);
                const float want = std::atan2(enemies[best].y - b.y, enemies[best].x - b.x);
                const float maxTurn = (2.0f + homing) * dt;
                const float diff = std::clamp(std::remainder(want - cur, 2 * kPi), -maxTurn, maxTurn);
                b.vx = std::cos(cur + diff) * speed;
                b.vy = std::sin(cur + diff) * speed;
            }
        }
        b.x += b.vx * dt; b.y += b.vy * dt; b.life -= dt;
    }
    const float taken = damageTakenMul();
    for (auto& b : bullets) {
        if (b.life <= 0) continue;
        if (b.enemy) {
            if (b.mine && b.arm > 0) { b.arm -= dt; continue; }  // still arming
            if (std::hypot(b.x - playerX, b.y - playerY) < (b.r + 16) * 2 / height) {
                playerHp = std::max(0.0f, playerHp - b.damage * taken);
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
                    const int ex = upLevel[UP_EXPLOSIVE];
                    if (ex > 0) explode(b.x, b.y, 55.0f + 8.0f * ex, b.damage * (.3f + .1f * ex));
                    if (b.pierce > 0) { b.pierce--; b.lastUid = e.uid; }
                    else b.life = 0;
                    break;
                }
            if (b.life > 0 && boss.active && std::hypot(b.x - boss.x, b.y - boss.y) < (b.r + boss.r) * 2 / height) {
                boss.hp -= b.damage * (secondaryIndex_ == 0 ? 1.0f : .35f);
                b.life = 0;
                emit(EvType::BossHit, b.x, b.y, b.r, 1.0f, .3f, .55f);
            }
        }
    }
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


// ------------------------------------------------------------------ progression
float Game::damageMul() const { return std::min(base::DMG_MUL_CAP, 1.0f + base::DMG_STEP * upLevel[UP_CALIBER]); }
float Game::speedMul() const { return std::min(base::SPEED_MUL_CAP, 1.0f + base::SPEED_STEP * upLevel[UP_REACTOR]); }
float Game::fireInterval() const {
    const float sps = std::min(5.0f, base::RATE_BASE_SPS + base::RATE_SPS_STEP * upLevel[UP_OVERCLOCK]);
    float interval = std::max(base::RATE_MIN, 1.0f / sps);
    const int adr = upLevel[UP_ADRENALINE];  // perk: below 40% HP the gun fires faster
    if (adr > 0 && playerMaxHp > 0 && playerHp / playerMaxHp < perk::ADRENALINE_HP)
        interval = std::max(perk::MIN_FIRE_INTERVAL, interval * (1.0f - perk::ADRENALINE_RATE * adr));
    return interval;
}
float Game::magnetRadius() const {
    float r = base::MAGNET * std::min(base::MAGNET_MUL_CAP, 1.0f + base::MAGNET_STEP * upLevel[UP_MAGNET]);
    const int om = upLevel[UP_ORBMAGNET];  // perk: extra range on top, never above the hard cap
    if (om > 0) r = std::max(r, std::min(r * (1.0f + perk::ORBMAGNET_STEP * om), base::MAGNET * base::MAGNET_MUL_CAP));
    return r;
}
float Game::critChance() const { return std::min(base::CRIT_CAP, base::CRIT + base::CRIT_STEP * upLevel[UP_CRIT]); }
float Game::critMul() const { return std::min(base::CRITDMG_CAP, base::CRITDMG + base::CRITDMG_STEP * upLevel[UP_CRITDMG]); }
float Game::streakMul() const {
    const int l = upLevel[UP_STREAK];
    return (l > 0 && streakCount > 0) ? 1.0f + streakCount * perk::STREAK_DMG * l : 1.0f;
}
float Game::damageTakenMul() const {
    const float plating = std::min(perk::PLATING_STEP * upLevel[UP_PLATING], perk::DMG_REDUCTION_CAP);
    return (shieldActive(companionIndex) ? .45f : 1.0f) * (1.0f - plating);
}

void Game::dropOrbs(const Enemy& e) {
    if (orbs.size() >= 600) return;
    orbs.push_back({e.x + rnd(-20, 20) * 2.0f / height, e.y + rnd(-20, 20) * 2.0f / height, kEnemyDefs[e.type].val, 0});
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
    // brainchip perk (+8%/level) stacks multiplicatively with the temporary xpboost power
    xp += v * (1.0f + perk::BRAINCHIP_XP * upLevel[UP_BRAINCHIP]) * (1.0f + .3f * upLevel[UP_XPBOOST]);
    int gained = 0;
    while (xp >= xpNext) {
        xp -= xpNext;
        xpNext = level < base::XP_LINEAR_AFTER ? std::floor(xpNext * base::XP_MULT) : xpNext + base::XP_LINEAR_STEP;
        level++;
        pendingLevels_++;
        gained++;
    }
    if (gained > 0 && upLevel[UP_SURGE] > 0) {  // surge perk: heal a slice of max HP per level gained
        playerHp = std::min(playerMaxHp, playerHp + playerMaxHp * perk::SURGE_HEAL * upLevel[UP_SURGE] * gained);
        emit(EvType::Heal, playerX, playerY, 40, .30f, 1.0f, .72f);
    }
    if (pendingLevels_ > 0 && !levelUpPending) openLevelUp();
}

void Game::openLevelUp() {
    pendingLevels_--;
    int pool[kUpgradeCount], n = 0;
    for (int i = 0; i < kUpgradeCount; i++) if (upLevel[i] < kUpgrades[i].maxLevel) pool[n++] = i;
    if (n == 0) { playerHp = playerMaxHp; return; }  // everything maxed: just heal
    choiceCount = std::min(3, n);
    for (int k = 0; k < choiceCount; k++) {
        const int j = k + (int)rnd(0, (float)(n - k)) % (n - k);
        std::swap(pool[k], pool[j]);
        choices[k] = pool[k];
    }
    levelUpPending = true;
    emit(EvType::LevelUp, playerX, playerY, 16, 1.0f, .82f, .40f, level);
}

void Game::pickUpgrade(int slot) {
    if (!levelUpPending || slot < 0 || slot >= choiceCount) return;
    const int id = choices[slot];
    upLevel[id]++;
    if (kUpgrades[id].temp) tempTimer[id] = kTempBaseDuration + kTempDurationStep * upLevel[UP_DURATION];
    if (id == UP_ARMOR) {
        playerMaxHp = std::min(base::HP_CAP, base::HP + base::HP_STEP * upLevel[UP_ARMOR]);
        playerHp = std::min(playerMaxHp, playerHp + base::HP_STEP);
    }
    levelUpPending = false;
    choiceCount = 0;
    if (pendingLevels_ > 0) openLevelUp();
}

}  // namespace neon
