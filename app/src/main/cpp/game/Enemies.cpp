// Game unit: enemy spawning and enemy AI. Moved verbatim from Game.cpp (A1). Built via #include at the end of Game.cpp.
#include "Game.h"
#include "GameInternal.h"

namespace neon {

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

void Game::updateEnemies(float dt) {
    const float damageMul = shieldActive(companionIndex) ? .45f : 1.0f;
    const float k = 2.0f / height;  // px -> world
    std::vector<Enemy> spawned;     // spawned during the loop (hive drones)
    for (auto& e : enemies) {
        const float dx = playerX - e.x, dy = playerY - e.y;
        const int bt = behaviorOf(e.type);
        const float d = std::max(.001f, std::hypot(dx, dy)), a = std::atan2(dy, dx), dpx = d / k;
        e.slow = std::max(0.0f, e.slow - dt);
        if (e.burn > 0) { e.burn -= dt; e.hp -= 5.0f * dt; }
        e.touchCd = std::max(0.0f, e.touchCd - dt);
        if (e.frozen > 0) { e.frozen = std::max(0.0f, e.frozen - dt); continue; }  // frozen solid: no move, no shot, no touch
        if (e.guard) { updateGuard(e, dt); continue; }  // boss elite guard: own orbit/melee logic (Bosses.cpp)
        const float c = std::cos(a), s = std::sin(a), sp = e.speed * k * (e.slow > 0 ? .5f : 1.0f);
        if (dpx < e.r + 16) {  // touching the player: hit, get shoved back, and skip the AI this frame (enemyUpdate)
            if (e.touchCd <= 0) {
                hurtPlayer(e.touch * damageMul);
                e.touchCd = .5f;
                hitTimer = .12f;
                emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
            }
            e.x -= c * 180.0f * k * dt;
            e.y -= s * 180.0f * k * dt;
            if (bt == BOMBER) {  // detonates on contact (story bomber2: explodeRadius/explodeDmg from storyConfig)
                if (e.type == BOMBER2) explode(e.x, e.y, 120, 35.0f); else explode(e.x, e.y, 90, 25.0f + wave * 2.0f);
                e.hp = 0;
            }
            continue;
        }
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
    }
    enemies.insert(enemies.end(), spawned.begin(), spawned.end());
}

// Called by Game::cleanup() for every enemy that just died (enemyKill in enemy.js: a shot-down bomber still blows up).
void Game::onEnemyKilled(const Enemy& e) {
    if (e.type == BOMBER) explode(e.x, e.y, 90, 25.0f + wave * 2.0f);
}

}  // namespace neon
