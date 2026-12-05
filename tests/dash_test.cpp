#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "Game.h"
using namespace neon;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); std::exit(1); } } while (0)
static Game fresh() { Game g(7); g.resize(1080, 2400, 1.f); g.start(); g.enemies.clear(); g.bullets.clear(); return g; }
int main() {
    const float k = 2.0f / 2400;
    Game g = fresh();
    g.enemies.push_back(Enemy{CHASER, 100 * k, 0, 100, 14, 0, 0, 0, 0, 0, 0});
    CHECK(g.dash() && g.dashDx < -.99f);  // away from the nearest enemy
    g.updateDash(.18f);
    CHECK(std::fabs(g.playerX / k + 210 * .875f) < .5f);  // ease-out cubic: 87.5% of the way at half time
    g.updateDash(.18f); g.updateDash(.01f);
    CHECK(std::fabs(g.playerX / k + 210) < .5f && g.dashT == 0);
    const float hp = g.playerHp;
    CHECK(!g.hurtPlayer(20) && g.playerHp == hp);  // grace
    g = fresh();  // auto: a hit triggers a dodge instead of damage
    g.dashAuto = true;
    CHECK(!g.hurtPlayer(20) && g.playerHp == g.playerMaxHp && g.dashT > 0 && g.dashCd == 10);
    g = fresh();  // auto: approaching bullet right next to the player
    g.dashAuto = true;
    g.bullets.push_back(Bullet{38 * k, 0, -300 * k, 0, 2, 6, 10, true});
    g.updateDash(.016f);
    CHECK(g.dashT > 0);
    g = fresh();  // a bullet flying away is ignored
    g.dashAuto = true;
    g.bullets.push_back(Bullet{38 * k, 0, 300 * k, 0, 2, 6, 10, true});
    g.updateDash(.016f);
    CHECK(g.dashT == 0);
    g = fresh();  // manual mode never dashes by itself
    g.enemies.push_back(Enemy{CHASER, 20 * k, 0, 100, 14, 0, 0, 0, 0, 0, 0});
    g.updateDash(.016f);
    CHECK(g.dashT == 0);
    g = fresh();  // sounds: dash, then "ready" once the cooldown ends
    auto cues = [&](int id) { int n = 0; for (const Event& e : g.events) n += e.type == EvType::Cue && e.a == id; return n; };
    CHECK(g.dash() && cues(CUE_DASH) == 1);
    g.dashCd = .01f; g.events.clear(); g.update(1.f / 60); g.update(1.f / 60);
    CHECK(cues(CUE_DASH_READY) == 1);
    std::puts("dash_test OK");
}
