#include <cassert>
#include <cmath>
#include <cstdio>
#include "Game.h"
using namespace neon;
static bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }
int main() {
    Game g; g.resize(1080, 2400, 1.f); g.start();
    // levels: +25% per level, whole-number stats do not scale
    int lv[kRelicCount]; for (int& v : lv) v = 3;
    const int eq[2] = {0, 19};  // vitality, chain_master
    g.equipRelics(eq, 2); g.setRelicLevels(lv, kRelicCount);
    assert(near(g.rb[RB_MAXHP], 37.5f) && near(g.rb[RB_CHAIN], .375f) && near(g.rb[RB_CHAINJUMPS], 4));
    g.equipRelics(nullptr, 0); for (int& v : lv) v = 1; g.setRelicLevels(lv, kRelicCount); g.start();
    // a pickup applies at once and is gone after restart
    const float hp = g.playerMaxHp;
    assert(g.pickupRelic(0) && !g.pickupRelic(0) && near(g.playerMaxHp, hp + 25) && g.relicFound == 0);
    g.start(); assert(g.relicCount() == 0 && near(g.rb[RB_MAXHP], 0) && near(g.playerMaxHp, hp));
    // choice of three: delayed .6 s, pauses the run, picking resumes with invulnerability
    assert(g.offerRelicChoice() && !g.relicPending && !g.offerRelicChoice());
    for (int i = 0; i < 60 && !g.relicPending; i++) { g.playerHp = g.playerMaxHp; g.update(1.f / 60); }
    assert(g.relicPending && g.relicChoiceCount == 3);
    const int* c = g.relicChoices; assert(c[0] != c[1] && c[1] != c[2] && c[0] != c[2]);
    const int want = c[1]; g.pickRelic(7); assert(g.relicPending); g.pickRelic(1);
    assert(!g.relicPending && g.relicOn[want] && g.invuln >= 1.5f);
    for (int i = 0; i < kRelicCount; i++) g.pickupRelic(i);
    assert(g.relicCount() == kMaxRelicsPerRun && !g.offerRelicChoice());
    // elites drop directly about 8% of the time, other enemies never
    int drops = 0;
    for (int i = 0; i < 2000; i++) { g.start(); g.relicDropFromEnemy(CHASER); assert(!g.relicCount()); g.relicDropFromEnemy(ELITE); drops += g.relicCount(); }
    assert(drops > 100 && drops < 230);
    g.start(); g.setSecondary(3);
    assert(Game::relicEvolution(0) == -1 && Game::relicEvolution(7) == 1 && g.relicEvolvesCurrent(7) && !g.relicEvolvesCurrent(8));
    std::puts("relics_test OK");
}
