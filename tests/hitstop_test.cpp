// juice.js hit-stop: taking damage freezes the simulation 45 ms, killing an elite 60 ms, killing a boss 140 ms (the longest one wins);
// an ordinary kill freezes nothing. Fx turns the events into Fx::hitStop, the JNI frame loop counts it down. Build: bash tests/run.sh
#include <cmath>
#include <cstdio>

#include "Fx.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)
static bool near(float a, float b) { return std::fabs(a - b) < 1e-5f; }

int main() {
    neon::Game g(1);
    g.resize(1080, 1920, 2.0f);
    g.start();
    neon::Fx fx;
    fx.reset(g);
    g.events.clear();
    CHECK(near(fx.hitStop, 0), "no freeze at the start");

    auto frame = [&](neon::EvType t, int a) {
        g.emit(t, 0, 0, 10, 1, 1, 1, a);
        fx.update(1.0f / 60, g);
    };

    frame(neon::EvType::EnemyKill, neon::CHASER);
    CHECK(near(fx.hitStop, 0), "an ordinary kill does not freeze");

    frame(neon::EvType::EnemyKill, neon::ELITE);
    CHECK(near(fx.hitStop, .06f), "elite kill freezes 60 ms");

    fx.hitStop = 0;
    frame(neon::EvType::PlayerHit, 0);
    CHECK(near(fx.hitStop, .045f), "player hit freezes 45 ms");

    frame(neon::EvType::EnemyKill, neon::ELITE);
    CHECK(near(fx.hitStop, .06f), "the longer freeze wins over the shorter one");

    frame(neon::EvType::PlayerHit, 0);
    CHECK(near(fx.hitStop, .06f), "a shorter freeze never shortens a running one");

    frame(neon::EvType::BossKill, 0);
    CHECK(near(fx.hitStop, .14f), "boss kill freezes 140 ms");

    fx.reset(g);
    CHECK(near(fx.hitStop, 0), "reset clears the freeze");

    std::printf(fails ? "FAILED (%d)\n" : "OK\n", fails);
    return fails ? 1 : 0;
}
