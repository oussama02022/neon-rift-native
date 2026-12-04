// Luck perk (Part D / D1): weights from levelup.js getRarityWeights(), values verified against the JS formula
// (node: 55/28/13/4 -> luck 1: 51/30.489/14.156/4.356, luck 4: 39/37.956/17.622/5.422, luck 50: 1/61.6/28.6/8.8).
// Build: see tests/run.sh
#include <cmath>
#include <cstdio>

#include "Game.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)
static bool near(float a, float b, float eps = 2e-3f) { return std::fabs(a - b) < eps; }

int main() {
    float w[4];
    neon::Game::rarityWeights(0.0f, w);
    CHECK(near(w[0], 55) && near(w[1], 28) && near(w[2], 13) && near(w[3], 4), "luck 0: base weights 55/28/13/4");
    neon::Game::rarityWeights(1.0f, w);
    CHECK(near(w[0], 51.0f) && near(w[1], 30.489f) && near(w[2], 14.156f) && near(w[3], 4.356f), "luck 1: 4% of the total moves out of common");
    neon::Game::rarityWeights(4.0f, w);
    CHECK(near(w[0], 39.0f) && near(w[1], 37.956f) && near(w[2], 17.622f) && near(w[3], 5.422f), "luck 4: 16 moved out of common, split by weight");
    CHECK(near(w[0] + w[1] + w[2] + w[3], 100.0f), "luck keeps the total at 100");
    neon::Game::rarityWeights(50.0f, w);
    CHECK(near(w[0], 1.0f) && near(w[1], 61.6f) && near(w[2], 28.6f) && near(w[3], 8.8f), "luck cap: common never drops below weight 1");
    neon::Game::rarityWeights(-3.0f, w);
    CHECK(near(w[0], 55) && near(w[3], 4), "negative luck changes nothing");

    // Through the real level-up: more luck -> fewer common cards (sampled over many level-ups, upgrade levels reset each time)
    int common[2] = {0, 0}, total[2] = {0, 0};
    for (int mode = 0; mode < 2; mode++) {
        for (unsigned seed = 1; seed <= 300; seed++) {
            neon::Game g(seed);
            g.resize(1080, 1920, 2.0f);
            g.start();
            g.level = 3;  // not a multiple of 5 (that level guarantees a rare card)
            g.spawnLeft = 0;
            neon::Enemy dummy{neon::CHASER, 3000.0f, 3000.0f, 1e9f, 13, 0, 0, 0, 1, 0, 0};
            g.enemies.push_back(dummy);
            if (mode == 1) g.upLevel[neon::UP_LUCK] = 4;
            g.orbs.push_back({g.playerX, g.playerY, 90.0f, 0});  // exactly one level-up
            g.update(1.0f / 60);
            if (!g.levelUpPending) continue;
            for (int k = 0; k < g.choiceCount; k++) {
                if (neon::kUpgrades[g.choices[k]].temp || g.choices[k] == neon::UP_DOUBLEPICK) continue;
                total[mode]++;
                if (g.choiceRarity[k] == 0) common[mode]++;
            }
        }
    }
    const float f0 = (float)common[0] / total[0], f4 = (float)common[1] / total[1];
    std::printf("common share: luck0=%.3f (n=%d)  luck4=%.3f (n=%d)\n", f0, total[0], f4, total[1]);
    CHECK(std::fabs(f0 - .55f) < .06f, "no luck: ~55% common cards");
    CHECK(std::fabs(f4 - .39f) < .06f, "luck 4: ~39% common cards");
    CHECK(f4 < f0 - .10f, "luck lowers the common share");

    std::printf(fails ? "FAILED (%d)\n" : "OK\n", fails);
    return fails ? 1 : 0;
}
