// Game unit: enemy spawning and enemy AI. Moved verbatim from Game.cpp (A1). Built via #include at the end of Game.cpp.
#include "Game.h"
#include "GameInternal.h"

namespace neon {

int Game::maxRanged() const {
    int b;
    if (wave < 4) b = 0;
    else if (wave < 10) b = 1;
    else if (wave < 22) b = 2;
    else if (wave < 40) b = 3;
    else b = 3 + (wave - 40) / 12;
    return (themesOn() && theme.active && b > 0) ? b + 2 : b;  // waveThemes: more guns at once during a formation
}

Enemy Game::makeEnemy(int type, float x, float y) {
    const EnemyDef& d = kEnemyDefs[type];
    // difficulty.js mods(): only endless enemies; the daily challenge and story mode use their own scaling (enemy.js: hpMult/spMult/dmg * _df)
    const bool diffOn = storyLevel == 0 && !chal.active && dailyMutator < 0;
    const float dHp = diffOn ? diffHp : 1.0f, dSp = diffOn ? diffSpeed : 1.0f, dDm = diffOn ? diffDmg : 1.0f;
    const float hp = (d.hp + wave * d.hpW) * storyHpMul * storyEliteMul * evHp * dHp;
    // endless: capped at wave 40 / 196 px/s (the difficulty speed multiplier applies before the cap); story (storySpawnEnemy): (speed + level * spW) * speedMult, no cap
    const float speed = storyLevel > 0 ? (d.speed + wave * d.spW) * storySpeedMul : std::min((d.speed * 1.0f + std::min(wave, 40) * d.spW) * dSp, 196.0f) * storySpeedMul * evSpeed;
    Enemy e{type, x, y, hp, d.r * (storyEliteMul > 1 ? 1.3f : 1.0f), speed, d.touch * storyDmgMul * storyEliteMul * evDmg * dDm, d.bullet * storyDmgMul * storyEliteMul * evDmg * dDm, rnd(.6f, 1.6f), rnd(0, 2 * kPi), 0};
    e.uid = nextUid_++;
    if (type >= 0 && type < 64) seenEnemies |= 1ull << type;
    e.maxHp = hp;
    e.timer = type == HEALER ? 3.0f : (type == HEALER2 ? 2.5f : (type == GHOST ? 3.5f : (type == WRAITH ? 3.0f : 0.0f)));
    if (type == REAPER) e.timer = 1.5f;
    if (type == JUGGERNAUT) e.timer = 2.5f;
    if (type == NOVABOMBER) e.timer = 6.0f;
    if (type == PHANTOM) e.timer = rnd(2.5f, 5.0f);  // teleTimer
    if (storyLevel > 0 && isStoryType(type)) {  // storySpawnEnemy: random start timers
        e.shot = rnd(0, 1) * 1.5f + 0.5f;
        e.timer = type == HEALER2 ? 2 + rnd(0, 1) * 1.5f : (type == WRAITH ? rnd(0, 1) * 3 + 2 : 0.0f);
    }
    return e;
}

void Game::spawnOne(int type, float angle, float extra) {
    const float rad = std::max(width, height) * .62f + 80 + extra;
    const float reach = rad * 2.0f / height;
    enemies.push_back(makeEnemy(type, playerX + std::cos(angle) * reach, playerY + std::sin(angle) * reach));
    emit(EvType::Cue, playerX + std::cos(angle) * reach, playerY + std::sin(angle) * reach, 0, 1, 1, 1, CUE_ENEMY_SPAWN);
}

void Game::spawnEnemy() {
    if (storyLevel > 0) {  // story: each chapter has its own roster
        const std::vector<int>& roster = kChapterEnemies[std::clamp((storyLevel + 9) / 10 - 1, 0, 19)];
        int rangedNow = 0;
        for (auto& e : enemies) if (kEnemyDefs[e.type].ranged) rangedNow++;
        int pick = roster[(int)rnd(0, (float)roster.size()) % roster.size()];
        for (int tries = 0; tries < 4 && kEnemyDefs[pick].ranged && rangedNow >= maxRanged(); tries++)
            pick = roster[(int)rnd(0, (float)roster.size()) % roster.size()];
        if (pick == TANK && tooManyTanks()) {  // storySpawnEnemy wrapper: swap in another enemy of the chapter
            std::vector<int> others;
            for (int t : roster) if (t != TANK) others.push_back(t);
            if (!others.empty()) pick = others[(int)rnd(0, (float)others.size()) % others.size()];
        }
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
    const bool frenzy = extraEvent == XE_FRENZY && rnd(0, 1) < .7f;  // extras.js pickEnemyType wrapper (outermost)
    int chosen = frenzy ? (rnd(0, 1) < .6f ? (int)SWARM : (int)SPEEDER) : (themesOn() ? themePick() : -1);
    const bool themed = chosen >= 0;
    if (!themed && rangedCount < maxRanged() && rnd(0, 1) < .15f) {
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
    for (int i = 0; i < 6 && chosen == TANK && tooManyTanks(); i++) {  // pickEnemyType wrapper: at most 2 cannon tanks, half of the spawns refused
        std::vector<int> pool;
        for (int t = 0; t < kEnemyTypeCount; t++)
            if (!kEnemyDefs[t].ranged && kEnemyDefs[t].unlock <= wave)
                for (int n = 0; n < kEnemyDefs[t].weight; n++) pool.push_back(t);
        chosen = pool.empty() ? (int)CHASER : pool[(int)rnd(0, (float)pool.size()) % pool.size()];
    }
    if (chosen == TANK && tooManyTanks()) chosen = CHASER;
    // enemySpawn: angle/radius come from the formation while one is running (waveThemesAngle / waveThemesRadiusAdd)
    const bool useCur = !frenzy && themesOn() && theme.active && theme.hasCur;
    const float a = useCur ? theme.cur.ang : rnd(0, 2 * kPi), radAdd = useCur ? theme.cur.rad : 0.0f;
    if (chosen == SWARM) {
        const int n = 3 + wave / 10;
        for (int i = 0; i < n && (int)enemies.size() < kMaxEnemies; i++)
            spawnOne(chosen, a + rnd(-.5f, .5f), radAdd + rnd(-40, 40));
    } else {
        spawnOne(chosen, a, radAdd);
    }
}

// ------------------------------------------------------------------ tank cannon (js/entities/tankCannon.js)
namespace {
constexpr float kTkFirstMin = 2.2f, kTkFirstMax = 4.0f, kTkCdMin = 5.0f, kTkCdMax = 7.0f;
constexpr float kTkAim = 1.25f, kTkLock = 0.4f, kTkRecover = 0.7f, kTkMinRange = 140, kTkMaxRange = 620;
constexpr float kTkSpeed = 340, kTkR = 12, kTkLife = 3.2f, kTkBlast = 82, kTkDmg = 10;
constexpr float kTkGuardAim = 1.1f, kTkGuardCdMin = 5.5f, kTkGuardCdMax = 8.0f, kTkGuardRangeMin = 120, kTkGuardRangeMax = 640;
constexpr int kTkMaxAlive = 2;
constexpr float kTkSpawnKeep = 0.5f;
}  // namespace

bool Game::tooManyTanks() {
    int n = 0;
    for (auto& e : enemies) if (e.type == TANK && !e.guard && e.hp > 0) n++;
    return n >= kTkMaxAlive || rnd(0, 1) > kTkSpawnKeep;
}

void Game::tankFire(Enemy& e, float ang, bool recoil) {
    const float k = 2.0f / height, c = std::cos(ang), s = std::sin(ang);
    Bullet b{e.x + c * (e.r + 4) * k, e.y + s * (e.r + 4) * k, c * kTkSpeed * k, s * kTkSpeed * k, kTkLife, kTkR, kTkDmg, true, KIND_SHELL};
    b.shell = true;
    b.blast = kTkBlast;
    bullets.push_back(b);
    emit(EvType::Shot, b.x, b.y, 10, 1.0f, .6f, .2f, KIND_SHELL);
    playCue(CUE_TANK_FIRE);  // owner: the cannon is heard
    if (recoil) { e.x -= c * 7 * k; e.y -= s * 7 * k; }  // the barrel kicks the tank back
}

// Direct hits already dealt the shell's damage in updateBullets; a shell that ran out of range blasts the area around it.
void Game::tankShellImpact(const Bullet& b, bool expired) {
    const float k = 2.0f / height, blast = b.blast > 0 ? b.blast : kTkBlast;
    emit(EvType::Explosion, b.x, b.y, blast, 1.0f, .55f, .2f);
    if (expired && std::hypot(b.x - playerX, b.y - playerY) < (blast + 16) * k) {
        const float mul = 1.0f  /* companions.js has no aegis damage reduction: only _compShield deletes bullets */;
        hurtPlayer(std::round(b.damage * .6f) * mul);
    }
}

bool Game::updateTankCannon(Enemy& e, float dt, float dpx) {
    if (e.tkCd < 0) e.tkCd = rnd(kTkFirstMin, kTkFirstMax);
    const float toP = std::atan2(playerY - e.y, playerX - e.x);
    if (e.tk == 0) {  // creeping: count down, then stop and aim if the player is in range
        e.tkCd -= dt;
        if (e.tkCd <= 0) {
            if (dpx > kTkMinRange && dpx < kTkMaxRange) { e.tk = 1; e.tkT = 0; e.tkAng = toP; playCue(CUE_TANK_AIM); }
            else e.tkCd = .8f;
        }
        return false;
    }
    e.touchCd = std::max(0.0f, e.touchCd - dt);
    if (e.tk == 1 && dpx < kTkMinRange * .7f) { e.tk = 0; e.tkCd = 1.2f; e.tkAim = 0; return true; }  // too close: back to chasing
    e.tkT += dt;
    if (e.tk == 1) {
        if (e.tkT < kTkAim - kTkLock) e.tkAng = toP;  // follow, then lock the angle so the player can dodge
        e.tkAim = std::min(1.0f, e.tkT / kTkAim);
        if (e.tkT >= kTkAim) { tankFire(e, e.tkAng, true); e.tk = 2; e.tkT = 0; e.tkAim = 0; }
    } else if (e.tkT >= kTkRecover) {
        e.tk = 0;
        e.tkCd = rnd(kTkCdMin, kTkCdMax);
    }
    return true;
}

void Game::guardCannon(Enemy& g, float dt) {  // boss guards shoot too, but keep moving while they aim
    if (g.tkCd < 0) g.tkCd = rnd(2.5f, 5.0f);
    const float k = 2.0f / height, dpx = std::hypot(playerX - g.x, playerY - g.y) / k, toP = std::atan2(playerY - g.y, playerX - g.x);
    if (g.tk == 0) {
        g.tkCd -= dt;
        if (g.tkCd <= 0) {
            if (dpx > kTkGuardRangeMin && dpx < kTkGuardRangeMax) { g.tk = 1; g.tkT = 0; g.tkAng = toP; }
            else g.tkCd = .8f;
        }
    } else if (g.tk == 1) {
        g.tkT += dt;
        if (g.tkT < kTkGuardAim - kTkLock) g.tkAng = toP;
        g.tkAim = std::min(1.0f, g.tkT / kTkGuardAim);
        if (g.tkT >= kTkGuardAim) {
            tankFire(g, g.tkAng, false);
            g.tk = 0; g.tkCd = rnd(kTkGuardCdMin, kTkGuardCdMax); g.tkAim = 0;
        }
    }
}

void Game::updateEnemies(float dt) {
    const float damageMul = 1.0f  /* companions.js has no aegis damage reduction: only _compShield deletes bullets */;
    const float k = 2.0f / height;  // px -> world
    std::vector<Enemy> spawned;     // spawned during the loop (hive drones)
    aiDirector();                   // enemyAI.js: grid + attack tokens
    swarmBuzzCd_ = std::max(0.0f, swarmBuzzCd_ - dt);
    // (per-enemy update, driven by the loops below)
    auto step = [&](Enemy& e) {
        const float dx = playerX - e.x, dy = playerY - e.y;
        const int bt = behaviorOf(e.type);
        const float d = std::max(.001f, std::hypot(dx, dy)), a = std::atan2(dy, dx), dpx = d / k;
        e.slow = std::max(0.0f, e.slow - dt);
        if (e.synCd > 0) e.synCd -= dt;
        if (e.synMark > 0) e.synMark -= dt;
        if (e.burn > 0) { e.burn -= dt; e.hp -= 5.0f * dt; }
        e.touchCd = std::max(0.0f, e.touchCd - dt);
        if (e.golden) { goldenMove(e, dt); return; }  // extras.js: replaces enemyUpdate
        if (storyLevel > 0 && !e.guard && isStoryType(e.type)) { updateStoryEnemy(e, dt, damageMul); return; }  // storyEnemyUpdate replaces enemyUpdate
        if (e.frozen > 0) {  // frozen solid: no move, no shot, no touch
            e.frozen = std::max(0.0f, e.frozen - dt);
            if (e.type == TANK && e.tk != 0) { e.tk = 0; e.tkCd = 1.5f; e.tkAim = 0; }
            return;
        }
        if (e.guard) { updateGuard(e, dt); return; }
        if (e.type == TANK && storyLevel == 0 && updateTankCannon(e, dt, dpx)) return;  // stands still to aim/recover; story tanks have no cannon  // boss elite guard: own orbit/melee logic (Bosses.cpp)
        if (dpx < 560 && e.frozen <= 0) {  // owner: the field sounds alive: heavy enemies thud as they walk, swarms hum
            if (e.type == TANK || e.type == JUGGERNAUT || e.type == HIVE || e.type == CARRIER || e.type == COMMANDER) {
                e.sndT -= dt;
                if (e.sndT <= 0) { e.sndT = .8f + (e.uid % 5) * .05f; playCue(CUE_ENEMY_STOMP); }
            } else if (e.type == SWARM && swarmBuzzCd_ <= 0) { swarmBuzzCd_ = .7f; playCue(CUE_ENEMY_BUZZ); }
        }
        AiEnemyScope aiScope(*this, e, dt);  // enemyAI.js wrapper: remembers the start position / bullet count, then steers or dodges when this iteration ends
        const float c = std::cos(a), s = std::sin(a), sp = e.speed * k * (e.slow > 0 ? .5f : 1.0f);
        if (dpx < e.r + 16 && (tgtKind_ != 0 || !(dashT > 0 || dashGrace > 0))) {  // (owner: enemies the dash passes through do nothing) touching the player: hit, get shoved back, and skip the AI this frame (enemyUpdate)
            if (e.touchCd <= 0) {
                ai.touchHit = true;
                if (tgtKind_ == 0) {
                    hurtPlayer(e.touch * damageMul);
                    hitTimer = .12f;
                    emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
                } else if (tgtKind_ == 3) {  // a charmed ally bites the hostile it reached
                    if (allyTgt_) allyTgt_->hp -= e.touch * .8f; else if (boss.active) boss.hp -= e.touch * .3f;
                }  // (companion / ally victims take the touch damage in updateCompanion / updateAllies)
                e.touchCd = .5f;
            }
            e.x -= c * 180.0f * k * dt;
            e.y -= s * 180.0f * k * dt;
            if (bt == BOMBER) {  // detonates on contact (story bomber2: explodeRadius/explodeDmg from storyConfig)
                if (e.type == BOMBER2) explode(e.x, e.y, 120, 35.0f); else explode(e.x, e.y, 90, 25.0f + wave * 2.0f);
                e.hp = 0;
            }
            return;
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
                playCue(bt == SNIPER ? CUE_ENEMY_SNIPE : CUE_ENEMY_SHOOT);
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
                if (dpx < 260 && e.timer <= 0) { e.state = 1; e.timer = .4f; playCue(CUE_ENEMY_DASH); }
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
                    if (e.burst == 3) playCue(CUE_BOSS_SHOOT);  // enemyExtra.js lancer: first shot of the burst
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
        } else if (bt >= REAPER && bt <= NOVABOMBER) {
            updateExpansionEnemy(e, dt, dpx, a);
        } else {
            e.x += c * sp * dt;
            e.y += s * sp * dt;
        }
    };

    // owner 78: every hostile attacks the NEAREST of the player, the companion and the charmed ally (player-bound code runs unchanged:
    // the target's position stands in for the player for the duration of this enemy's update, then the real position is restored)
    const bool compAlive = compDeadT <= 0 && compHp > 0 && compPlaced;
    for (auto& e : enemies) {
        const float realPX = playerX, realPY = playerY;  // (a vortex / gravity enemy that targets the player moves the real player: keep that)
        tgtKind_ = 0;
        if (!e.golden && !e.guard && !(storyLevel > 0 && isStoryType(e.type)) && (compAlive || !allies.empty())) {
            float bd = (realPX - e.x) * (realPX - e.x) + (realPY - e.y) * (realPY - e.y), tx = realPX, ty = realPY;
            if (compAlive) { const float d2 = (compX - e.x) * (compX - e.x) + (compY - e.y) * (compY - e.y); if (d2 < bd) { bd = d2; tx = compX; ty = compY; tgtKind_ = 1; } }
            for (const Enemy& al : allies) { if (al.hp <= 0) continue; const float d2 = (al.x - e.x) * (al.x - e.x) + (al.y - e.y) * (al.y - e.y); if (d2 < bd) { bd = d2; tx = al.x; ty = al.y; tgtKind_ = 2; } }
            if (tgtKind_ != 0) { playerX = tx; playerY = ty; }
        }
        step(e);
        if (tgtKind_ != 0) { playerX = realPX; playerY = realPY; }  // discard anything the update did to the stand-in (gravity pull, blink)
    }
    tgtKind_ = 0;
    const float realPX = playerX, realPY = playerY;
    // charmed allies run the very same enemy AI (their own shots, dashes, cannon ...) against the nearest hostile, or the boss
    for (auto& al : allies) {
        al.realAi = false;
        if (al.hp <= 0 || behaviorOf(al.type) == HEALER || al.golden || (storyLevel > 0 && isStoryType(al.type))) continue;  // those keep the hover fallback
        Enemy* tg = nullptr; float bd = 1e12f, tx = 0, ty = 0;
        for (auto& h : enemies) { if (h.hp <= 0) continue; const float d2 = (h.x - al.x) * (h.x - al.x) + (h.y - al.y) * (h.y - al.y); if (d2 < bd) { bd = d2; tg = &h; } }
        if (tg) { tx = tg->x; ty = tg->y; }
        else if (boss.active && boss.hp > 0) { tx = boss.x; ty = boss.y; }
        else continue;
        tgtKind_ = 3; allyTgt_ = tg; playerX = tx; playerY = ty;
        const size_t nb = bullets.size(), ns = spawned.size();
        step(al);
        playerX = realPX; playerY = realPY; tgtKind_ = 0; allyTgt_ = nullptr;
        spawned.resize(ns);  // an ally never births hostile drones
        for (size_t i = nb; i < bullets.size(); i++) {  // its shots fight for us
            Bullet& b = bullets[i];
            b.enemy = false; b.seek = false; b.shell = false; b.mine = false; b.kind = KIND_COMPANION;
            b.damage = std::max(8.0f, std::min(b.damage, 30.0f));
        }
        al.realAi = true; al.touchCd = std::max(0.0f, al.touchCd);
    }
    enemies.insert(enemies.end(), spawned.begin(), spawned.end());
}

// _enemyUpdateExtra in expansion.js. e.state / e.timer / e.phase hold the original rS/rT/rA and jS/jT/jA.
void Game::updateExpansionEnemy(Enemy& e, float dt, float dpx, float a) {
    const float k = 2.0f / height, c = std::cos(a), s = std::sin(a), sp = e.speed * k * (e.slow > 0 ? .5f : 1.0f);
    auto move = [&](float dx, float dy, float mul) { e.x += dx * sp * mul * dt; e.y += dy * sp * mul * dt; };
    auto shoot = [&](float ang, float speedPx, float life = 3.0f) {
        bullets.push_back({e.x, e.y, std::cos(ang) * speedPx * k, std::sin(ang) * speedPx * k, life, 5, e.bullet > 0 ? e.bullet : 12.0f, true, KIND_ENEMY});
        playCue(CUE_ENEMY_SHOOT);
    };
    switch (e.type) {
        case REAPER:  // chase, wind up, lunge, back off
            e.timer -= dt;
            if (e.state == 0) {
                move(c, s, .7f);
                if (dpx < 300 && e.timer <= 0) { e.state = 1; e.timer = .35f; e.phase = a; }
            } else if (e.state == 1) {
                if (e.timer <= 0) { e.state = 2; e.timer = .28f; }
            } else if (e.state == 2) {
                move(std::cos(e.phase), std::sin(e.phase), 4.2f);
                if (e.timer <= 0) { e.state = 3; e.timer = .7f; }
            } else {
                move(-c, -s, .9f);
                if (e.timer <= 0) { e.state = 0; e.timer = 1.4f; }
            }
            break;
        case CARRIER:  // slow three-way volleys from range
            if (dpx > 430) move(c, s, 1); else if (dpx < 320) move(-c, -s, 1);
            e.shot -= dt;
            if (e.shot <= 0) { e.shot = 3.2f; for (int i = -1; i <= 1; i++) shoot(a + i * .28f, 230); }
            break;
        case SHOCKER:  // ring of bolts
            if (dpx > 360) move(c, s, 1); else if (dpx < 250) move(-c, -s, 1);
            e.shot -= dt;
            if (e.shot <= 0) { e.shot = 3.6f; const float off = rnd(0, 2 * kPi); for (int j = 0; j < 10; j++) shoot(off + j * 2 * kPi / 10, 210, 2.6f); }
            break;
        case JUGGERNAUT:  // walk, wind up, charge
            e.timer -= dt;
            if (e.state == 2) {
                move(std::cos(e.phase), std::sin(e.phase), 4.5f);
                if (e.timer <= 0) { e.state = 0; e.timer = 3.2f; }
            } else if (e.state == 1) {
                if (e.timer <= 0) { e.state = 2; e.timer = .7f; }
            } else {
                move(c, s, 1);
                if (e.timer <= 0 && dpx < 420) { e.state = 1; e.timer = .6f; e.phase = a; }
            }
            break;
        case PHANTOM:  // blink next to the player and fire twin shots
            e.timer -= dt;
            if (e.timer <= 0) {
                e.timer = 3.2f;
                const float ta = rnd(0, 2 * kPi), tr = rnd(220, 340) * k;
                emit(EvType::Teleport, e.x, e.y, e.r, .65f, .55f, .98f);
                e.x = playerX + std::cos(ta) * tr; e.y = playerY + std::sin(ta) * tr;
                emit(EvType::Teleport, e.x, e.y, e.r, .65f, .55f, .98f);
                const float aim = std::atan2(playerY - e.y, playerX - e.x);
                shoot(aim - .08f, 330); shoot(aim + .08f, 330);
            } else if (dpx > 260) {
                move(c, s, 1);
            }
            break;
        case NOVABOMBER: {  // rush in, then blow up into a ring of shrapnel (also after 6 s)
            if (dpx > 70) move(c, s, 1);
            bool blow = dpx < 100;
            if (!blow) { e.timer -= dt; blow = e.timer <= 0; }
            if (blow) {
                explode(e.x, e.y, 110, 25 + wave * .4f);
                for (int i = 0; i < 8; i++) shoot(i * 2 * kPi / 8, 260, 1.6f);
                e.hp = 0;
            }
            break;
        }
        default: break;
    }
}

// Called by Game::cleanup() for every enemy that just died (enemyKill in enemy.js: a shot-down bomber still blows up).
void Game::comboKill() {
    combo.n++; combo.t = Combo::kMax; combo.best = std::max(combo.best, combo.n);
    static const int kMilestones[] = {10, 25, 50, 100, 150, 200, 300, 400, 500};
    for (int m : kMilestones) if (m == combo.n) {
        const int bonus = (int)std::lround(combo.n * 0.8);
        gainXp((float)bonus);
        combo.popSeq++; combo.popN = combo.n; combo.popBonus = bonus;
        playCue(CUE_UNLOCK);
    }
}

void Game::onEnemyKilled(const Enemy& e) {
    comboKill();
    if (e.type == BOMBER) explode(e.x, e.y, 90, 25.0f + wave * 2.0f);
}

}  // namespace neon
