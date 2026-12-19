// Balance probe for synergies (docs/SYNERGY_PLAN.md S5). Not part of run.sh (slow, informational): bash tests/synergy_balance.sh
// A wandering bot with auto-fire plays N seeded endless runs per loadout with synergies OFF and ON; prints survival time, wave and kills.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "Game.h"
using namespace neon;

struct Load { const char* name; int weapon; int comp; std::vector<int> relics; int skin; };
struct Res { double t = 0, wave = 0, kills = 0, fired = 0; };

static Res play(const Load& L, bool syn, unsigned seed, float maxSec) {
    Game g(seed); g.resize(2400, 1080, 2.75f); g.start();
    g.synergyOn = syn;
    if (L.weapon >= 0) g.setSecondary(L.weapon);
    g.companionIndex = L.comp; g.companionOn = L.comp >= 0; g.skin = L.skin;
    for (int r : L.relics) g.pickupRelic(r);
    float t = 0; int i = 0;
    while (t < maxSec && !g.gameOver) {
        const auto j = g.joystick();
        g.touch((j.cx + std::cos(i * .01f + seed) * j.maxTravel) * g.pxPerDp, (j.cy + std::sin(i * .013f) * j.maxTravel) * g.pxPerDp, i ? 1 : 0);
        if (g.relicPending) g.pickRelic(0);
        if (g.levelUpPending) g.pickUpgrade(i % 3 % g.choiceCount);
        if (g.weaponPending) g.pickWeapon(0);
        g.update(1.0f / 60); t += 1.0f / 60; i++;
    }
    int f = 0; for (int v : g.synFired) f += v;
    return {t, (double)g.wave, (double)g.kills, (double)f};
}

int main(int argc, char** argv) {
    const int N = argc > 1 ? std::atoi(argv[1]) : 12;
    const float cap = argc > 2 ? (float)std::atof(argv[2]) : 240.0f;
    const Load loads[] = {
        {"none (pistol)", -1, -1, {}, 0},
        {"deep freeze", 4, 7, {11}, 2},
        {"storm network", 7, 10, {19}, 7},
        {"artillery", 9, 8, {8}, 6},
        {"phoenix fire", 2, 11, {8}, 1},
        {"blood bank", 1, 3, {15}, 3},
        {"event horizon", 11, 4, {}, 5},
        {"marksman", 10, 9, {13}, 4},
    };
    std::printf("%-16s | %-26s | %-26s | delta kills | reactions/run\n", "loadout", "OFF  time/wave/kills", "ON   time/wave/kills");
    for (const Load& L : loads) {
        Res a, b;
        for (int s = 0; s < N; s++) { Res x = play(L, false, 100 + s, cap), y = play(L, true, 100 + s, cap); a.t += x.t; a.wave += x.wave; a.kills += x.kills; b.fired += y.fired; b.t += y.t; b.wave += y.wave; b.kills += y.kills; }
        std::printf("%-16s | %6.1f %5.1f %8.1f | %6.1f %5.1f %8.1f | %+.1f%% | %.0f\n", L.name, a.t / N, a.wave / N, a.kills / N, b.t / N, b.wave / N, b.kills / N, a.kills > 0 ? (b.kills - a.kills) * 100.0 / a.kills : 0.0, b.fired / N);
    }
}
