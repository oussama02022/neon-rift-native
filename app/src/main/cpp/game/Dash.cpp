// systems/dash.js: manual and automatic dash. 210 px over .36 s (ease-out cubic), 10 s cooldown, 2 s without damage.
// Distances in px; k converts px to world units.
#include <algorithm>
#include <cmath>
#include "Game.h"

namespace neon {
namespace {
constexpr float kDist = 210, kTime = .36f, kCooldown = 10, kGrace = 2, kBulletRange = 30, kEnemyRange = 6;
constexpr float kPlayerR = 16, kTau = 6.28318530718f;
float easeOut(float t) { t = std::min(1.0f, std::max(0.0f, t)); return 1 - std::pow(1 - t, 3.0f); }
}  // namespace

// _dashMoveDir: current input only (null below .2)
bool Game::dashMoveDir(float& x, float& y) const {
    if (!touchActive) return false;
    const JoystickGeometry joy = joystick();
    float dx = (touchX - joy.cx) / joy.maxTravel, dy = (joy.cy - touchY) / joy.maxTravel;
    const float m = std::hypot(dx, dy);
    if (!(m > .2f)) return false;
    x = dx / m; y = dy / m;
    return true;
}

bool Game::dashNearest(float& x, float& y) const {
    float best = 1e30f;
    auto see = [&](float ex, float ey) {
        const float d = std::hypot(ex - playerX, ey - playerY);
        if (d < best) { best = d; x = ex; y = ey; }
    };
    for (const auto& e : enemies) if (e.hp > 0) see(e.x, e.y);
    if (boss.active && boss.hp > 0) see(boss.x, boss.y);
    return best < 1e30f;
}

// _dashPickDir
void Game::dashPickDir(bool threat, float tx, float ty, float& ox, float& oy) {
    float mx = 0, my = 0;
    const bool mv = dashMoveDir(mx, my);
    if (!threat) {
        if (mv) { ox = mx; oy = my; return; }
        const float a = std::atan2(moveDy, moveDx) + kTau * .5f;  // behind the facing direction
        ox = std::cos(a); oy = std::sin(a);
        return;
    }
    float ax = playerX - tx, ay = playerY - ty;
    float am = std::hypot(ax, ay); if (am == 0) am = 1;
    ax /= am; ay /= am;
    if (!mv) { ox = ax; oy = ay; return; }
    if (mx * ax + my * ay >= -.2f) { ox = mx; oy = my; return; }
    const float px = -ay, py = ax, s = (mx * px + my * py) >= 0 ? 1.0f : -1.0f;
    ox = px * s; oy = py * s;
}

// _dashPickSmartDir: 16 directions, least crowded at the midpoint and the landing point
void Game::dashSmartDir(bool threat, float tx, float ty, float& ox, float& oy) {
    const float k = 2.0f / height, R = 230;
    float mx = 0, my = 0;
    const bool mv = dashMoveDir(mx, my);
    float ax = 0, ay = 0;
    if (threat) { ax = playerX - tx; ay = playerY - ty; float m = std::hypot(ax, ay); if (m == 0) m = 1; ax /= m; ay /= m; }
    float bestScore = -1e30f;
    for (int i = 0; i < 16; i++) {
        const float a = (i / 16.0f) * kTau + rnd(0, .04f);
        const float dx = std::cos(a), dy = std::sin(a);
        float danger = 0;
        for (const float part : {.5f, 1.0f}) {
            const float qx = playerX + dx * kDist * part * k, qy = playerY + dy * kDist * part * k, w = part < 1 ? .6f : 1.0f;
            auto foe = [&](float ex, float ey, float r, float mul) {
                const float d = std::hypot(ex - qx, ey - qy) / k - r - kPlayerR;
                if (d < R) { const float t = 1 - std::max(0.0f, d) / R; danger += w * t * t * mul; }
            };
            for (const auto& e : enemies) if (e.hp > 0) foe(e.x, e.y, e.r, 1.0f);
            if (boss.active && boss.hp > 0) foe(boss.x, boss.y, boss.r, 1.6f);
            for (const auto& b : bullets) {
                if (!b.enemy || b.life <= 0) continue;
                const float d = std::hypot(b.x - qx, b.y - qy) / k - b.r - kPlayerR;
                if (d < R * .55f) { const float t = 1 - std::max(0.0f, d) / (R * .55f); danger += w * t * t * .7f; }
            }
        }
        float score = -danger * 3;
        if (threat) score += (dx * ax + dy * ay) * .9f;
        if (mv) score += (dx * mx + dy * my) * .35f;
        if (score > bestScore) { bestScore = score; ox = dx; oy = dy; }
    }
}

// _dashFindThreat (auto mode)
bool Game::dashFindThreat(float& x, float& y) const {
    const float k = 2.0f / height;
    for (const auto& b : bullets) {
        if (!b.enemy || b.life <= 0) continue;
        const float dd = std::hypot(b.x - playerX, b.y - playerY) / k;
        if (b.mine) {
            if (b.arm <= 0 && dd < b.r + kPlayerR + 10) { x = b.x; y = b.y; return true; }
            continue;
        }
        if (dd > b.r + kPlayerR + kBulletRange + 40) continue;
        if ((playerX - b.x) * b.vx + (playerY - b.y) * b.vy <= 0) continue;  // not approaching
        const float sp = std::hypot(b.vx, b.vy) / k;
        if (dd < b.r + kPlayerR + 4 + std::min(kBulletRange, sp * .045f)) { x = b.x; y = b.y; return true; }
    }
    auto touching = [&](float ex, float ey, float r) {
        if (std::hypot(ex - playerX, ey - playerY) / k < r + kPlayerR + kEnemyRange) { x = ex; y = ey; return true; }
        return false;
    };
    for (const auto& e : enemies) if (e.hp > 0 && touching(e.x, e.y, e.r)) return true;
    return boss.active && boss.hp > 0 && touching(boss.x, boss.y, boss.r);
}

bool Game::dashTrigger(bool threat, float tx, float ty) {
    if (dashCd > 0 || dashT > 0 || levelUpPending || gameOver) return false;
    float x = 0, y = 1;
    if (dashAuto && threat) dashSmartDir(threat, tx, ty, x, y);
    else dashPickDir(threat, tx, ty, x, y);
    dashDx = x; dashDy = y;
    dashT = kTime; dashCd = kCooldown; dashGrace = invuln = kGrace;
    emit(EvType::Teleport, playerX, playerY, 16, .3f, .9f, 1.0f);
    emit(EvType::Cue, playerX, playerY, 0, 1, 1, 1, CUE_DASH);
    return true;
}

bool Game::dash() {  // button: away from the nearest enemy
    float x = 0, y = 0;
    const bool threat = dashNearest(x, y);
    return dashTrigger(threat, x, y);
}

// playerUpdate wrapper: advance an active dash, or (auto mode) look for danger
void Game::updateDash(float dt) {
    dashGrace = std::max(0.0f, dashGrace - dt);
    if (dashT > 0) {
        const float prev = 1 - dashT / kTime;
        dashT = std::max(0.0f, dashT - dt);
        const float mv = kDist * (easeOut(1 - dashT / kTime) - easeOut(prev)) * 2.0f / height;
        playerX += dashDx * mv; playerY += dashDy * mv;
    } else if (dashAuto && dashCd <= 0) {
        float x = 0, y = 0;
        if (dashFindThreat(x, y)) dashTrigger(true, x, y);
    }
}

}  // namespace neon
