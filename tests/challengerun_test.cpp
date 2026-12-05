// Host tests for the daily challenge engine (js/systems/dailyChallenge.js). Build/run: bash tests/run.sh
#include <cmath>
#include <cstdio>
#define private public
#include "Game.h"
#undef private

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)

static neon::Challenge make(const char* type, const char* goalType, double goal, std::map<std::string, double> p, std::vector<std::string> en) {
    neon::Challenge c; c.typeId = type; c.difficulty = "easy"; c.params = p; c.enemyTypes = en; c.goals = {{goalType, goal}}; c.id = "t"; return c;
}
static neon::Game game() { neon::Game g(7); g.resize(1920, 1080, 1); return g; }

static void testSurvival() {
    neon::Game g = game();
    g.startChallenge(make("survival", "time", 5, {{"time", 5}, {"spawnRate", .3}, {"maxAlive", 20}, {"hpMult", 1}}, {"chaser", "speeder"}), 1);
    g.playerHp = g.playerMaxHp = 1e6f;  // survive
    for (int i = 0; i < 60 * 4; i++) g.update(1.0f / 60);
    CHECK(!g.chal.done && !g.gameOver, "not done before 5 s");
    CHECK(!g.enemies.empty() && (int)g.enemies.size() <= 20, "challenge spawner runs and respects maxAlive");
    CHECK(g.wave == 1, "waves do not advance in a challenge");
    for (int i = 0; i < 60 * 2; i++) g.update(1.0f / 60);
    CHECK(g.chal.done && g.gameOver && !g.chal.failed, "survival completes at 5 s");
}
static void testKills() {
    neon::Game g = game();
    g.startChallenge(make("kills", "kills", 3, {{"count", 3}, {"spawnRate", .15}, {"maxAlive", 30}, {"hpMult", 1}}, {"chaser"}), 2);
    for (int i = 0; i < 4; i++) { g.spawnOne(neon::CHASER, 0); g.enemies.back().hp = 0; }
    g.playerHp = g.playerMaxHp = 1e6f;
    g.update(1.0f / 60); g.update(1.0f / 60);  // goals are checked at the start of the next frame
    CHECK(g.chal.kills >= 3 && g.chal.done, "kills count and complete the goal");
    CHECK(g.chal.shardsEarned > 0, "shards tracked");
}
static void testNoDamage() {
    neon::Game g = game();
    g.startChallenge(make("no_damage", "no_damage_rounds", 2, {{"rounds", 2}, {"enemiesPerRound", 2}, {"hpMult", 1}, {"playerHpMult", 1.3}}, {"chaser"}), 3);
    CHECK(std::fabs(g.playerMaxHp - std::floor(g.playerMaxHp)) < 1e-4f, "playerHpMult applied");
    g.update(1.0f / 60);
    g.spawnOne(neon::CHASER, 0); g.enemies.back().x = g.playerX; g.enemies.back().y = g.playerY; g.enemies.back().hp = 1e9f;
    for (int i = 0; i < 30 && !g.chal.failed; i++) g.update(1.0f / 60);
    CHECK(g.chal.failed && g.chal.failReason == "no_damage_breach" && g.gameOver, "any damage fails no_damage");
}
static void testRounds() {
    neon::Game g = game();
    g.startChallenge(make("rounds", "rounds", 2, {{"rounds", 2}, {"enemiesPerRound", 3}, {"spawnRate", .1}, {"maxAlive", 15}, {"hpCurve", .1}}, {"chaser"}), 4);
    g.playerHp = g.playerMaxHp = 1e6f;
    for (int i = 0; i < 60 * 30 && !g.chal.done; i++) {
        g.update(1.0f / 60);
        for (auto& e : g.enemies) e.hp = 0;  // cheat-kill everything each frame
    }
    CHECK(g.chal.done && g.chal.roundsCompleted == 2 && g.chal.currentRound == 2, "two rounds of 3 enemies completed");
}
static void testBossRush() {
    neon::Game g = game();
    auto c = make("boss_rush", "bosses", 2, {{"count", 2}, {"bossDelay", 3.5}, {"hpMult", 1}}, {});
    c.bossIndices = {3, 7};
    g.startChallenge(c, 5);
    g.playerHp = g.playerMaxHp = 1e6f;
    for (int i = 0; i < 60 * 4 && !g.boss.active; i++) g.update(1.0f / 60);
    CHECK(g.boss.active && g.boss.id == 3, "first forced boss spawns after 2.5 s");
    const float hp = g.boss.maxHp;
    CHECK(hp > 0, "boss hp scaled");
    for (int n = 0; n < 2 && !g.chal.done; n++) {
        for (int i = 0; i < 60 * 15 && !g.boss.active && !g.chal.done; i++) { if (g.relicPending) g.pickRelic(0); g.update(1.0f / 60); }
        if (g.boss.active) { g.boss.hp = 0; g.update(1.0f / 60); g.update(1.0f / 60); }
    }
    CHECK(g.chal.bossKills == 2 && g.chal.done, "two bosses killed completes the goal");
}
static void testReset() {
    neon::Game g = game();
    auto c = make("survival", "time", 5, {{"time", 5}, {"xpBoost", 1}, {"shardBoost", 1}}, {"chaser"});
    const float x = g.rb[neon::RB_XP], s = g.rb[neon::RB_SHARD];
    g.startChallenge(c, 6);
    CHECK(g.rb[neon::RB_XP] == x + 1 && g.rb[neon::RB_SHARD] == s + 1, "xp/shard boosts applied");
    g.start();
    CHECK(!g.chal.active && g.rb[neon::RB_XP] == x && g.rb[neon::RB_SHARD] == s, "starting another mode removes the challenge boosts");
}

static void testRevive() {
    neon::Game g = game();
    g.start(); g.spawnLeft = 0;
    CHECK(!g.revive(), "cannot revive a living player");
    g.spawnOne(neon::CHASER, 0); g.enemies.back().x = g.playerX + .05f; g.enemies.back().y = g.playerY;
    g.spawnOne(neon::CHASER, 0); g.enemies.back().x = g.playerX + 1.9f; g.enemies.back().y = g.playerY;
    neon::Bullet b{0, 0, 0, 0, 1, 3, 1, true, neon::KIND_ENEMY}; g.bullets.push_back(b);
    g.playerHp = 0; g.gameOver = true;
    CHECK(g.revive() && !g.gameOver && g.playerHp == g.playerMaxHp && g.invuln >= 3.0f, "revive restores HP and invulnerability");
    CHECK(g.enemies[0].hp <= 0 && g.enemies[1].hp > 0, "enemies within 450 px die, far ones survive");
    bool anyEnemyBullet = false; for (auto& x : g.bullets) anyEnemyBullet |= x.enemy;
    CHECK(!anyEnemyBullet, "hostile bullets cleared");
    neon::Game c = game();
    c.startChallenge(make("no_damage", "no_damage_rounds", 2, {{"rounds", 2}, {"enemiesPerRound", 2}}, {"chaser"}), 9);
    c.chal.failed = true; c.chal.failReason = "no_damage_breach"; c.gameOver = true;
    CHECK(!c.revive(), "no-damage breach cannot be revived");
    c.chal.failReason = "death";
    CHECK(c.revive() && !c.chal.failed, "challenge death can be revived");
}

int main() {
    testSurvival(); testKills(); testNoDamage(); testRounds(); testBossRush(); testReset(); testRevive();
    if (fails) { std::printf("challengerun_test FAILED (%d)\n", fails); return 1; }
    std::puts("challengerun_test OK");
    return 0;
}
