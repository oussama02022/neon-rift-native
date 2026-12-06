// F8: control modes of input.js (static / direct-touch / dynamic) and the mirrored stick.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "Game.h"
using namespace neon;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); std::exit(1); } } while (0)
int main() {
    Game g(3); g.resize(1080, 2400, 3.f); g.start();
    const JoystickGeometry left = g.joystick();
    g.setControls(0, true, 1);
    CHECK(std::fabs(g.joystick().cx - (g.width - left.cx)) < 1e-3f);  // mirrored
    g.setControls(1, false, 1);  // direct: drag 40 dp right of the landing point
    g.touch(100 * 3, 400 * 3, 0); g.touch(140 * 3, 400 * 3, 1);
    float dx, dy; g.moveInput(dx, dy);
    CHECK(dx > .3f && dx < 1.01f && std::fabs(dy) < 1e-4f);
    g.touch(102 * 3, 400 * 3, 1); g.moveInput(dx, dy); CHECK(dx == 0 && dy == 0);  // inside the dead zone
    g.setControls(1, false, 5); g.touch(100 * 3, 400 * 3, 0); g.touch(100 * 3, 380 * 3, 1);
    g.moveInput(dx, dy); CHECK(dy > .99f);  // 20 dp up at sensitivity 5 -> full speed (max distance 14 dp) (y up)
    g.setControls(2, false, 1); g.touch(200 * 3, 500 * 3, 0);
    const JoystickGeometry dyn = g.joystick();
    CHECK(std::fabs(dyn.cx - 200) < 1e-3f && std::fabs(dyn.cy - 500) < 1e-3f);  // centred on the finger (dp world: density 1)
    g.touch(0, 0, 0); CHECK(g.joystick().cx >= 74);  // kept on screen
    g.setControls(0, false, 1); const JoystickGeometry base = g.joystick();  // hudCustomizer joystick: position, size, opacity
    g.setJoystickLayout(.5f, .25f, 1.5f, .4f);
    const JoystickGeometry cu = g.joystick();
    CHECK(std::fabs(cu.cx - g.width * .5f) < 1e-3f && std::fabs(cu.cy - g.height * .25f) < 1e-3f);
    CHECK(std::fabs(cu.size - base.size * 1.5f) < 1e-3f && g.joyOpacity == .4f);
    g.setJoystickLayout(std::nanf(""), std::nanf(""), 1, 1);
    CHECK(std::fabs(g.joystick().cx - base.cx) < 1e-3f);
    std::puts("controls_test OK");
}
