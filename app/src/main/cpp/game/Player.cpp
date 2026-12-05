// Game unit: player movement, nuke, dash. Moved verbatim from Game.cpp (A1). Built via #include at the end of Game.cpp.
#include "Game.h"
#include "GameInternal.h"

namespace neon {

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

bool Game::nuke() {
    if (!nukeUnlocked() || nukeReady <= 0 || levelUpPending || gameOver || storyWon) return false;
    nukeReady--; run.nukes++;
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

bool Game::hurtPlayer(float damage) {
    if (invuln > 0 || tShield > 0) { playerHp = std::max(0.0f, playerHp - damage); return true; }  // update() gives it back
    if (skinBonus().dodge > 0 && rnd(0, 1) < skinBonus().dodge) { invuln = std::max(invuln, .4f); return false; }
    if (skinAbsorbHit()) return false;
    const float dodge = std::min(.5f, rb[RB_DODGE]);
    if (dodge > 0 && rnd(0, 1) < dodge) { invuln = std::max(invuln, .4f); return false; }
    if (rb[RB_DR] > 0) damage = std::max(1.0f, damage - rb[RB_DR]);
    playerHp = std::max(0.0f, playerHp - damage);
    if (rb[RB_REFLECT] > 0)
        for (auto& e : enemies)
            if (e.hp > 0 && std::hypot(e.x - playerX, e.y - playerY) < 150 * 2.0f / height) e.hp -= damage * rb[RB_REFLECT];
    return true;
}

}  // namespace neon
