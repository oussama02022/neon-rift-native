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
    // hud.js enemy counter: left = to spawn + alive, total = max seen this wave, hidden in challenge runs
    { Game c(5); c.resize(1080, 2400, 3.f); c.start(); int l, t; c.enemyCounter(l, t);
      CHECK(l >= 0 && t >= l); const int t0 = t; for (int i = 0; i < 300; i++) c.update(1.f / 60);
      c.enemyCounter(l, t); CHECK(t >= t0 && l <= t); c.chal.active = true; c.enemyCounter(l, t); CHECK(l == -1); }
    // vfx.js combo: +1 per kill (2.6 s window), milestone 10 pays round(10*.8)=8 XP and raises the pop-up, a hit halves it (<3 -> 0)
    { Game c(6); c.resize(1080, 2400, 3.f); c.start(); c.playerHp = c.playerMaxHp = 1e6f; Enemy e{}; e.type = 0; const float xp0 = c.xp; const int lv0 = c.level;
      for (int i = 0; i < 9; i++) c.comboKill();
      CHECK(c.combo.n == 9 && c.combo.popSeq == 0);
      c.comboKill(); CHECK(c.combo.n == 10 && c.combo.popSeq == 1 && c.combo.popBonus == 8 && (c.xp > xp0 || c.level > lv0));
      c.comboHit(); CHECK(c.combo.n == 5); c.comboHit(); CHECK(c.combo.n == 0);
      for (int i = 0; i < 5; i++) c.comboKill();
      for (int i = 0; i < 200; i++) c.update(1.f / 60);  // 3.3 s without kills: the window closes (enemies may still kill nothing here)
      CHECK(c.combo.n == 0); (void)e; }
    { g.setControls(0, false, 1); g.setUiScale(1); const JoystickGeometry b = g.joystick(); g.setUiScale(1.5f); const JoystickGeometry c = g.joystick();  // buttonsSize scales the stick
      CHECK(std::fabs(c.size - b.size * 1.5f) < 1e-3f && std::fabs(c.nub - b.nub * 1.5f) < 1e-3f); g.setUiScale(9); CHECK(g.uiScale == 1.5f); g.setUiScale(1); }
    std::puts("controls_test OK");
}
