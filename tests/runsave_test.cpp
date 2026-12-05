// Host test for the endless run snapshot (js/systems/save.js saveGame/loadGame).
#include <cstdio>
#define private public
#include "Game.h"
#undef private

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)

int main() {
    neon::Game g(7); g.resize(1920, 1080, 1); g.start();
    CHECK(g.runSaveSeq >= 1 && g.saveable(), "wave 1 start counts as a save point in a plain endless run");
    g.wave = 12; g.level = 7; g.xp = 33; g.xpNext = 140; g.playerMaxHp = 160; g.playerHp = 120; g.kills = 99; g.shards = 41;
    g.upLevel[2] = 3; g.upBonus[2] = .5f; g.setSecondary(4); g.secondaryCharges_ = 2;
    const std::string t = g.saveRun();
    neon::Game h(9); h.resize(1920, 1080, 1);
    CHECK(h.loadRun(t), "valid snapshot loads");
    CHECK(h.wave == 12 && h.level == 7 && h.kills == 99, "wave/level/kills restored");
    CHECK(h.xp == 33 && h.xpNext == 140 && h.playerMaxHp == 160 && h.playerHp == 120 && h.shards == 41, "xp/hp/shards restored");
    CHECK(h.upLevel[2] == 3 && h.upBonus[2] == .5f, "upgrades restored");
    CHECK(h.secondaryWeapon() == 4 && h.secondaryChargeCount() == 2, "secondary weapon and charges restored");
    CHECK(h.spawnLeft > 0 && !h.gameOver, "saved wave is started");
    neon::Game b(1); b.resize(1920, 1080, 1);
    CHECK(!b.loadRun("v=1\nwave=3\nhp=0\nmaxHp=100\n") && b.wave == 1, "corrupt snapshot (hp 0) rejected, state untouched");
    CHECK(!b.loadRun("garbage") , "garbage rejected");
    neon::Game s(1); s.resize(1920, 1080, 1); s.startStory(3, 0);
    CHECK(!s.saveable(), "story run is not saveable");
    if (fails) return 1;
    std::printf("runsave_test OK\n");
    return 0;
}
