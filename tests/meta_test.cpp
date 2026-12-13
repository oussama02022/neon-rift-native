// Host test for the permanent shop upgrades (js/systems/meta.js) and the native shard economy.
#include <cmath>
#include <cstdio>
#define private public
#include "Game.h"
#undef private

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)
static bool near(float a, float b) { return std::fabs(a - b) < 1e-3f; }

int main() {
    using neon::Game;
    {   // stats
        Game g(1); g.resize(1920, 1080, 1);
        int lv[Game::kMetaCount] = {}; lv[Game::M_VITALITY] = 3; lv[Game::M_PRECISION] = 4; lv[Game::M_AGILITY] = 2; lv[Game::M_MAGNET] = 2;
        lv[Game::M_FIRERATE] = 8; lv[Game::M_CRIT] = 10; lv[Game::M_ARMOR] = 8; lv[Game::M_WISDOM] = 10;
        Game base(1); base.resize(1920, 1080, 1); base.start();
        g.setMeta(lv, Game::kMetaCount); g.start();
        CHECK(near(g.playerMaxHp, 130), "vitality 3 -> 130 max HP");
        CHECK(near(g.damageMul() - base.damageMul(), .15f), "precision 4 -> +0.15 damage");
        CHECK(near(g.speedMul() - base.speedMul(), .045f), "agility 2 -> +0.045 speed");
        CHECK(g.magnetRadius() > base.magnetRadius(), "magnet raises the pickup radius");
        CHECK(g.fireInterval() < base.fireInterval(), "fireRate shortens the interval");
        CHECK(near(g.critChance() - base.critChance(), .04f), "crit 10 -> +4%");
        CHECK(near(g.metaEff(Game::M_ARMOR), .08f), "armor 8 -> 8%");
        const float hp0 = g.playerHp; g.invuln = 0; g.tShield = 0; g.dashT = g.dashGrace = 0; g.hurtPlayer(10);
        CHECK(near(hp0 - g.playerHp, 9.2f), "armor reduces damage by 8%");
        const float x0 = g.xp; g.gainXp(10); const float x1 = base.xp; base.gainXp(10);
        CHECK(near(g.xp - x0, (base.xp - x1) * 1.3f), "wisdom 10 -> +30% XP");
    }
    {   // head start
        Game g(1); g.resize(1920, 1080, 1);
        int lv[Game::kMetaCount] = {}; lv[Game::M_HEADSTART] = 2; lv[Game::M_NUKESTART] = 2;
        g.setMeta(lv, Game::kMetaCount); g.start();
        CHECK(g.level == 3 && g.nukeReady == 0 && g.nukeMaxReady() == 3, "headStart 2 -> level 3; nukeStart 2 -> up to 3 nukes stored (none yet: the nuke arrives at level 10)");
        g.update(.016f);
        CHECK(g.levelUpPending && g.pendingLevels_ == 1, "free level-ups are queued after the start");
        Game s(1); s.resize(1920, 1080, 1); s.setMeta(lv, Game::kMetaCount); s.startStory(3, 0);
        s.update(.016f);
        CHECK(!s.levelUpPending, "story run gets no head start");
    }
    {   // shards
        Game g(1); g.resize(1920, 1080, 1);
        int lv[Game::kMetaCount] = {}; lv[Game::M_LOOTSHARD] = 10;
        g.setMeta(lv, Game::kMetaCount); g.start();
        g.shards = 0;
        g.spawnOne(neon::CHASER, 0); g.enemies.back().hp = 0; g.cleanup();
        CHECK(near(g.shards, .05f * 1.5f), "kill shards = 0.05 x (1 + 0.05 x 10)");
        g.shards = 0; g.wave = 2; g.spawnLeft = 0; g.enemies.clear(); g.update(.016f);
        CHECK(g.shards >= .75f - 1e-3f, "wave start gives 0.5 x multiplier");
    }
    if (fails) return 1;
    std::printf("meta_test OK\n");
    return 0;
}
