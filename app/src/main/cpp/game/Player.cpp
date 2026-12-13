// Game unit: player movement, nuke, dash. Moved verbatim from Game.cpp (A1). Built via #include at the end of Game.cpp.
#include "Game.h"
#include "GameInternal.h"

namespace neon {

void Game::moveInput(float& dx, float& dy) const {
    const JoystickGeometry joy = joystick();
    dx = (touchX - joy.cx) / joy.maxTravel;
    dy = (joy.cy - touchY) / joy.maxTravel;
    if (controlMode == 1) {  // direct-touch: drag from where the finger landed, dead zone 8/sens, full speed at 70/sens
        const float ddx = touchX - touchSX, ddy = touchSY - touchY, m = std::hypot(ddx, ddy);
        const float dead = std::max(2.0f, 8.0f / directSens), maxd = std::max(8.0f, 70.0f / directSens);
        dx = dy = 0;
        if (m > dead) { const float k = std::min(1.0f, (m - dead) / (maxd - dead)) / m; dx = ddx * k; dy = ddy * k; }
    }
}

void Game::updatePlayer(float dt, float aspect) {
    if (playerHp > 0 && playerMaxHp > 0 && playerHp / playerMaxHp < .3f) {  // owner: low-health heartbeat (sound only), faster the lower it gets
        heartT -= dt;
        if (heartT <= 0) { heartT = .55f + 1.0f * (playerHp / playerMaxHp); emit(EvType::Cue, playerX, playerY, 0, 1, 1, 1, CUE_HEARTBEAT); }
    } else heartT = 0;
    if (touchActive && dashT <= 0) {  // dash.js: movement input is ignored while dashing
        float dx, dy;
        moveInput(dx, dy);
        const float magnitude = std::hypot(dx, dy);
        if (magnitude > 1.0f) { dx /= magnitude; dy /= magnitude; }
        if (magnitude > .15f) { moveDx = dx / std::max(magnitude, 1.0f); moveDy = dy / std::max(magnitude, 1.0f); }
        const float spd = base::SPEED * speedMul();
        playerX += dx * spd * dt * 2.0f / height;
        playerY += dy * spd * dt * 2.0f / height;
        if (magnitude > .15f) { moveHumT -= dt; if (moveHumT <= 0) { moveHumT = .3f; emit(EvType::Cue, playerX, playerY, 0, 1, 1, 1, CUE_MOVE); } }
    }
    {   // player.js: aim at the nearest visible target, otherwise head where the ship moves; keep the last angle when idle
        float tx, ty;
        if (nearestVisibleTarget(aspect, tx, ty)) playerAngle = std::atan2(ty - playerY, tx - playerX);
        else if (touchActive && dashT <= 0) {
            float dx, dy;
            moveInput(dx, dy);
            if (dx != 0 || dy != 0) playerAngle = std::atan2(dy, dx);
        }
        // main.js _updatePlayerVisualAngle: shortest path, speed ~ difference (max 14 rad/s), smoothed acceleration
        float diff = playerAngle - visAngle;
        diff = std::atan2(std::sin(diff), std::cos(diff));
        const float desired = std::clamp(diff * 11.0f, -14.0f, 14.0f);
        turnVel += (desired - turnVel) * (1 - std::exp(-std::min(dt, .1f) * 16));
        float step = turnVel * std::min(dt, .1f);
        if (std::abs(step) > std::abs(diff)) step = diff;
        visAngle += step;
        if (std::abs(diff) < .002f) { visAngle = playerAngle; turnVel = 0; }
    }
    updateDash(dt);  // unbounded world: the camera follows the player (as in the original)
}

bool Game::nuke() {
    if (!nukeUnlocked() || nukeReady <= 0 || levelUpPending || gameOver || storyWon) return false;
    nukeReady--; run.nukes++;
    const float k = 2.0f / height, radius = std::min(450.0f, 280.0f + 28.33f * upLevel[UP_NUKE_RADIUS]);
    const float dmg = std::min(550.0f, 230.0f + 40.0f * upLevel[UP_NUKE_DMG]) * (1.0f + rb[RB_NUKEDMG]);
    emit(EvType::Explosion, playerX, playerY, radius, 1, 1, 1, 0, EV_SILENT);
    emit(EvType::Explosion, playerX, playerY, radius * .6f, .6f, .9f, 1, 0, EV_SILENT);
    playCue(CUE_NUKE_FIRE);
    for (auto& e : enemies) {
        if (e.hp <= 0) continue;
        const float dx = e.x - playerX, dy = e.y - playerY, d = std::hypot(dx, dy) / k;
        if (d < radius + e.r) {
            e.hp -= dmg * (1.0f - std::min(1.0f, d / radius) * .5f);
            if (e.hp <= 0) e.byNuke = true;
            const float a = std::atan2(dy, dx);
            e.x += std::cos(a) * 60 * k; e.y += std::sin(a) * 60 * k;
        }
    }
    if (boss.active && std::hypot(boss.x - playerX, boss.y - playerY) / k < radius + boss.r) boss.hp -= dmg * .35f;
    for (auto& b : bullets) if (b.enemy && std::hypot(b.x - playerX, b.y - playerY) / k < radius) b.life = 0;  // clears hostile bullets
    return true;
}

bool Game::hurtPlayer(float damage) {
    if (dashT > 0 || dashGrace > 0) return false;  // dash.js: no damage during the dash and its grace time
    if (dashAuto && dashCd <= 0 && !gameOver) { float x = 0, y = 0; const bool threat = dashNearest(x, y); if (dashTrigger(threat, x, y)) return false; }
    if (invuln > 0 || tShield > 0) { playerHp = std::max(0.0f, playerHp - damage); return true; }  // update() gives it back
    if (skinBonus().dodge > 0 && rnd(0, 1) < skinBonus().dodge) { invuln = std::max(invuln, .4f); return false; }
    if (skinAbsorbHit()) return false;
    const float dodge = std::min(.5f, rb[RB_DODGE]);
    if (dodge > 0 && rnd(0, 1) < dodge) { invuln = std::max(invuln, .4f); return false; }
    if (rb[RB_DR] > 0) damage = std::max(1.0f, damage - rb[RB_DR]);
    damage *= 1.0f - metaEff(M_ARMOR);  // metaGetArmor (cap 10%)
    playerHp = std::max(0.0f, playerHp - damage);
    comboHit();
    if (rb[RB_REFLECT] > 0)
        for (auto& e : enemies)
            if (e.hp > 0 && std::hypot(e.x - playerX, e.y - playerY) < 150 * 2.0f / height) e.hp -= damage * rb[RB_REFLECT];
    return true;
}

}  // namespace neon
