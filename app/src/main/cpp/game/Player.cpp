// Player movement (part A).
// Included by Game.cpp (not listed in the build files yet, see CONVERSION_PLAN.md section 6).
#include "Game.h"

#include <algorithm>
#include <cmath>

namespace neon {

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

}  // namespace neon
