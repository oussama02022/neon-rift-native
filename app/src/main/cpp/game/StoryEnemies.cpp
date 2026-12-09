// Part C7: js/entities/storyEnemy.js — update, shots, explosion and split of the ten story-only enemies
// (grunt, ranger, guardian, wraith, bomber2, sorcerer, shifter, assassin, commander, healer2).
// Positions are world units (px * k); every distance/speed below is the JS value in px. The drawing part of the JS file is B's (Renderer).
#include "Game.h"
#include "GameInternal.h"

namespace neon {

namespace {
// per-type parameters (STORY_ENEMY_TYPES + the defaults of storySpawnEnemy)
struct StoryParams { float keepDistance = 300, teleportInterval = 3.5f, explodeRadius = 100, explodeDmg = 20, healRange = 200, healAmount = 30, healInterval = 3, dashSpeed = 3; int splitInto = 3; };
StoryParams paramsOf(int type) {
    StoryParams p;
    switch (type) {
        case RANGER: p.keepDistance = 300; break;
        case SORCERER: p.keepDistance = 260; break;
        case WRAITH: p.teleportInterval = 3.0f; break;
        case BOMBER2: p.explodeRadius = 120; p.explodeDmg = 35; break;
        case SHIFTER: p.splitInto = 4; break;
        case ASSASSIN: p.dashSpeed = 4; break;
        case HEALER2: p.healRange = 220; p.healAmount = 60; p.healInterval = 2.5f; break;
        default: break;
    }
    return p;
}
constexpr float kPiS = 3.14159265358979f;
}  // namespace

void Game::storyEnemyShoot(const Enemy& e, float angle, bool homing) {
    if (!(e.bullet > 0)) return;
    const float k = 2.0f / height;
    const float v = (homing ? 260.0f : 320.0f) * k;
    Bullet b{e.x + std::cos(angle) * (e.r + 5) * k, e.y + std::sin(angle) * (e.r + 5) * k, std::cos(angle) * v, std::sin(angle) * v,
             homing ? 4.0f : 3.0f, homing ? 7.0f : 6.0f, homing ? e.bullet * 1.2f : e.bullet, true, KIND_ENEMY};
    if (homing) b.homing = 0.4f;
    bullets.push_back(b);
    playCue(CUE_ENEMY_SHOOT);
}

// shifter death: children are plain chasers ('shifter_mini' is not in enemyAI's kind tables)
void Game::storyEnemySplit(const Enemy& e, std::vector<Enemy>& out) {
    const float k = 2.0f / height;
    const int count = paramsOf(e.type).splitInto;
    for (int i = 0; i < count && (int)(enemies.size() + out.size()) < kMaxEnemies; i++) {
        const float a = (float)i / count * 2 * kPiS + rnd(0, 1) * 0.5f, dist = 20 + rnd(0, 1) * 20;
        Enemy c = e;
        c.x = e.x + std::cos(a) * dist * k;
        c.y = e.y + std::sin(a) * dist * k;
        c.type = CHASER;
        c.noAi = true;
        c.ai = AiEnemy();
        c.r = e.r * 0.5f;
        c.maxHp = std::max(10.0f, e.maxHp * 0.25f);
        c.hp = c.maxHp;
        c.speed = e.speed * 1.4f;
        c.touch = e.touch * 0.6f;
        c.bullet = 0;
        c.val = std::floor((e.val >= 0 ? e.val : kEnemyDefs[e.type].val) * 0.3f);
        c.shot = rnd(0, 1) * 2;
        c.timer = 999;
        c.phase = rnd(0, 1) * 2 * kPiS;
        c.state = 0;
        c.touchCd = 0;
        c.frozen = 0;
        c.slow = 0;
        c.burn = 0;
        c.ptCd = 0;
        c.uid = nextUid_++;
        out.push_back(c);
    }
}

void Game::updateStoryEnemy(Enemy& e, float dt, float damageMul) {
    const float k = 2.0f / height;
    const StoryParams P = paramsOf(e.type);
    float dx = playerX - e.x, dy = playerY - e.y;
    float d = std::hypot(dx, dy), a = std::atan2(dy, dx);
    float dpx = d / k;

    if (e.ptCd > 0) {  // just teleported: backs off, no attack
        e.ptCd -= dt;
        if (dpx < 200) { e.x -= std::cos(a) * e.speed * 0.4f * k * dt; e.y -= std::sin(a) * e.speed * 0.4f * k * dt; }
        return;
    }
    if (e.frozen > 0) { e.frozen = std::max(0.0f, e.frozen - dt); return; }

    AiEnemyScope aiScope(*this, e, dt);  // enemyAI wraps storyEnemyUpdate too
    const float cs = std::cos(a), sn = std::sin(a), sp = e.speed * k;  // world units / s (frost slow is not applied to story enemies)
    const float touchDistance = e.r + 16;
    auto chase = [&](float mul) { e.x += cs * sp * mul * dt; e.y += sn * sp * mul * dt; };
    auto retreat = [&]() { e.x -= cs * sp * dt; e.y -= sn * sp * dt; };

    if (dpx < touchDistance) {
        if (e.touchCd <= 0 && !(dashT > 0 || dashGrace > 0)) {
            ai.touchHit = true;
            hurtPlayer((e.touch > 0 ? e.touch : 3.0f) * damageMul);
            e.touchCd = 0.5f;
            hitTimer = .12f;
            emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
        }
        e.x -= cs * 180.0f * k * dt;
        e.y -= sn * 180.0f * k * dt;
        if (e.type == BOMBER2) {  // storyEnemyExplode: only the player is hurt
            const float pd = std::hypot(playerX - e.x, playerY - e.y) / k;
            if (pd < P.explodeRadius + 16) hurtPlayer(P.explodeDmg * damageMul);
            emit(EvType::Explosion, e.x, e.y, P.explodeRadius, 1.0f, .36f, .2f);
            e.hp = 0;
        }
        return;
    }

    switch (e.type) {
        case RANGER:
        case SORCERER: {
            if (dpx > P.keepDistance + 30) chase(1); else if (dpx < P.keepDistance - 30) retreat();
            const bool homing = e.type == SORCERER;
            e.shot -= dt;
            if (e.shot <= 0) { e.shot = homing ? 2.2f : 1.8f; storyEnemyShoot(e, a, homing); }
            break;
        }
        case WRAITH:  // teleporter
            e.timer -= dt;
            if (e.timer <= 0 && dpx > 160) {
                e.timer = P.teleportInterval;
                emit(EvType::Teleport, e.x, e.y, e.r, .88f, .88f, 1);
                const float ta = rnd(0, 1) * 2 * kPiS, tr = (150 + rnd(0, 1) * 100) * k;
                e.x = playerX + std::cos(ta) * tr;
                e.y = playerY + std::sin(ta) * tr;
                emit(EvType::Teleport, e.x, e.y, e.r, .88f, .88f, 1);
                e.ptCd = 2.0f;
                e.shot = std::max(e.shot, 1.5f);
            } else chase(1);
            break;
        case BOMBER2:
            if (dpx > touchDistance + 15) chase(1);
            break;
        case ASSASSIN:  // dasher: 0 chase / 1 wind-up / 2 dash
            e.timer -= dt;
            if (e.state == 0) {
                chase(0.5f);
                if (dpx < 260 && e.timer <= 0) { e.state = 1; e.timer = 0.5f; }
            } else if (e.state == 1) {
                if (e.timer <= 0) { e.state = 2; e.timer = 0.4f; }
            } else {
                chase(P.dashSpeed);
                if (e.timer <= 0) { e.state = 0; e.timer = 1.2f; }
            }
            break;
        case HEALER2: {
            if (dpx < 260) retreat(); else if (dpx > 340) chase(1);
            e.timer -= dt;
            if (e.timer <= 0) {
                e.timer = P.healInterval;
                bool healed = false;
                for (Enemy& ally : enemies) {
                    if (&ally == &e || ally.hp <= 0 || ally.hp >= ally.maxHp) continue;
                    if (std::hypot(ally.x - e.x, ally.y - e.y) / k < P.healRange) { ally.hp = std::min(ally.maxHp, ally.hp + P.healAmount); healed = true; }
                }
                if (healed) emit(EvType::Heal, e.x, e.y, 200, .49f, 1.0f, .69f);
            }
            break;
        }
        default:  // grunt, guardian, commander, shifter: straight chase
            chase(1);
    }
}

}  // namespace neon
