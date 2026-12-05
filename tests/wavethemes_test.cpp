// waveThemes.js port: formation plans for endless waves >= 6.
#include <cmath>
#include <cstdio>
#define private public
#include "Game.h"
#undef private

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)

int main() {
    neon::Game g(11);
    g.resize(1920, 1080, 2);
    g.start();
    g.playerHp = g.playerMaxHp = 1e9f;

    g.wave = 5; g.spawnLeft = 18; g.enemies.clear();
    g.spawnEnemy();
    CHECK(!g.theme.active, "no formation before wave 6");

    int planned = 0, seenImprov = 0;
    for (int w = 6; w < 60; w++) {
        g.wave = w; g.spawnLeft = std::min(8 + w * 2, 80); g.enemies.clear();
        const int total = g.spawnLeft;
        g.spawnEnemy();
        if (w % 10 == 0) { CHECK(!g.theme.active, "boss waves have no formation"); continue; }
        CHECK(g.theme.active && g.theme.hasCur, "a formation is planned for a normal wave >= 6");
        if (!g.theme.active) continue;
        planned++;
        CHECK((int)g.theme.plan.size() <= total && g.theme.plan.size() >= 1, "plan is cut to the wave's enemy count");
        bool sorted = true, unlocked = true;
        for (size_t i = 1; i < g.theme.plan.size(); i++) sorted &= g.theme.plan[i - 1].key <= g.theme.plan[i].key;
        for (const auto& s : g.theme.plan) unlocked &= neon::kEnemyDefs[s.type].unlock <= w;
        CHECK(sorted, "plan is ordered by start time");
        CHECK(unlocked, "plan only uses unlocked enemy types");
        CHECK(g.theme.last.size() <= 4, "last-4 memory");
        for (int id : g.theme.last) seenImprov += id == neon::kThemeImprov;
        // the formation is consumed one entry per spawn
        const size_t used = g.theme.i;
        g.spawnEnemy();
        CHECK(g.theme.i == used + 1 || g.theme.i == g.theme.plan.size(), "each spawn takes the next planned enemy");
    }
    CHECK(planned > 40, "most waves get a formation");
    CHECK(seenImprov > 0, "improvised formations occur");

    // no repeat of the same written formation within the last 4 waves
    {
        neon::Game h(5); h.resize(1920, 1080, 2); h.start();
        std::vector<int> hist; bool repeat = false;
        for (int w = 6; w < 200; w++) {
            if (w % 10 == 0) continue;
            h.wave = w; h.spawnLeft = 20; h.enemies.clear(); h.spawnEnemy();
            const int id = h.theme.last.back();
            if (id != neon::kThemeImprov) for (size_t k = hist.size() > 4 ? hist.size() - 4 : 0; k < hist.size(); k++) repeat |= hist[k] == id;
            hist.push_back(id);
        }
        CHECK(!repeat, "a written formation is not repeated within 4 waves");
    }

    // ranged enemies get +2 slots during a formation, story/challenge never use formations
    g.wave = 12; g.spawnLeft = 30; g.enemies.clear(); g.theme = neon::WaveThemeState{}; g.spawnEnemy();
    CHECK(g.theme.active && g.maxRanged() == 4, "maxRangedEnemies +2 during a formation");
    g.startStory(5); g.wave = 12; g.spawnLeft = 5; g.enemies.clear(); g.spawnEnemy();
    CHECK(!g.theme.active && g.maxRanged() == 2, "story ignores formations");

    // start() forgets the plan
    g.start(); CHECK(g.theme.wave == -1 && !g.theme.active, "a new run resets the formation memory");

    // endlessVictory: clearing wave 200 wins the run
    {
        neon::Game v(2); v.resize(1920, 1080, 2); v.start(); v.playerHp = v.playerMaxHp = 1e9f;
        v.wave = 200; v.spawnLeft = 0; v.enemies.clear(); v.boss.active = false;
        v.update(1.f / 60);
        CHECK(v.endlessVictory && v.gameOver && v.wave == 200, "clearing wave 200 is a victory");
        v.start(); CHECK(!v.endlessVictory && !v.gameOver, "a new run clears the victory flag");
        v.wave = 199; v.spawnLeft = 0; v.enemies.clear(); v.boss.active = false; v.update(1.f / 60);
        CHECK(!v.endlessVictory && v.wave == 200, "wave 199 just advances");
    }
    std::puts(fails ? "FAILED" : "wavethemes_test OK");
    return fails ? 1 : 0;
}
