// E3: the core emits the sounds the original plays directly with sfx(name).
#include <cstdio>
#include <cstdlib>
#include "Game.h"
using namespace neon;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); std::exit(1); } } while (0)
static int cues(const Game& g, int id) { int n = 0; for (const Event& e : g.events) n += e.type == EvType::Cue && e.a == id; return n; }
int main() {
    Game g(11); g.resize(1080, 2400, 1.f); g.start(); g.playerHp = g.playerMaxHp = 1e6f;
    g.level = 10; g.nukeReady = 1; g.events.clear();
    CHECK(g.nuke() && cues(g, CUE_NUKE_FIRE) == 1);
    g.events.clear(); g.spawnBoss(); int shots = 0;
    for (int i = 0; i < 900; i++) { g.update(1.f / 60); shots += cues(g, CUE_BOSS_SHOOT); g.events.clear(); if (g.levelUpPending) g.pickUpgrade(0); if (g.relicPending) g.pickRelic(0); }
    CHECK(shots > 0);
    g.boss.hp = g.boss.maxHp * .5f; g.boss.entrance = 0; g.boss.postTeleport = 0; g.boss.frozen = 0; g.update(1.f / 60);
    CHECK(cues(g, CUE_BOSS_PHASE) >= 1);
    std::puts("cues_test OK");
}
