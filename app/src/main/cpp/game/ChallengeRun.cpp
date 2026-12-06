// Daily challenge engine (js/systems/dailyChallenge.js): per-type spawner, goals, boss rush, rounds, no-damage fail.
#include "Game.h"
#include "GameInternal.h"

#include <cmath>

namespace neon {
namespace {
int enemyTypeOf(const std::string& n) {
    static const char* const names[13] = {"chaser", "speeder", "swarm", "shooter", "tank", "bomber", "splitter", "sniper", "orbiter", "healer", "ghost", "elite", "dasher"};
    static const int ids[13] = {CHASER, SPEEDER, SWARM, SHOOTER, TANK, BOMBER, SPLITTER, SNIPER, ORBITER, HEALER, GHOST, ELITE, DASHER};
    for (int i = 0; i < 13; i++) if (n == names[i]) return ids[i];
    return -1;
}
double P(const Challenge& c, const char* k, double d) { auto it = c.params.find(k); return it == c.params.end() ? d : it->second; }
}  // namespace

void Game::challengeEnd() {
    rb[RB_XP] -= chal.xpAdded; rb[RB_SHARD] -= chal.shardAdded;
    chal.xpAdded = chal.shardAdded = 0;
    chal.active = false;
}

void Game::startChallenge(const Challenge& c, unsigned seed) {
    if (chal.active) challengeEnd();
    rng_.seed(seed);
    start(); headStartQueue_ = false;  // head start (free level-ups) is for plain endless runs only
    spawnLeft = 0;
    chal = ChallengeRun{};
    chal.active = true;
    chal.c = c;
    if (double m = P(c, "playerHpMult", 0)) { playerMaxHp = std::floor(playerMaxHp * (float)m); playerHp = playerMaxHp; }
    if (double b = P(c, "xpBoost", 0)) { rb[RB_XP] += (float)b; chal.xpAdded = (float)b; }
    if (double b = P(c, "shardBoost", 0)) { rb[RB_SHARD] += (float)b; chal.shardAdded = (float)b; }
    const std::string& t = c.typeId;  // dailyChallengeStartRound
    chal.roundActive = true;
    chal.maxEnemiesThisRound = (t == "rounds" || t == "no_damage") ? (int)P(c, "enemiesPerRound", 8) : 0;
    chal.spawnTimer = .3f; chal.bossTimer = 2.5f;
}

double Game::challengeProgress(const ChallengeGoal& g) const {
    if (g.type == "time") return chal.timeSurvived;
    if (g.type == "kills") return chal.kills;
    if (g.type == "bosses") return chal.bossKills;
    if (g.type == "rounds") return chal.roundsCompleted;
    if (g.type == "shards") return chal.shardsEarned;
    if (g.type == "no_damage_rounds") return chal.noDamageRounds;
    return 0;
}

void Game::challengeOnKill(int type, bool isBoss) {
    if (!chal.active) return;
    chal.kills++;
    if (isBoss) chal.bossKills++;
    // enemy.js: baseShards (0.05 / elite 0.25 / boss 2.5) x relic shard bonus x challenge shardMult (meta/skin multipliers live on the Kotlin side)
    const double base = isBoss ? 2.5 : type == ELITE ? .25 : .05;
    chal.shardsEarned += (float)(base * (1 + rb[RB_SHARD]) * P(chal.c, "shardMult", 1));
}

void Game::updateChallenge(float dt) {
    if (!chal.active || chal.done || chal.failed) return;
    const Challenge& c = chal.c;
    const std::string& t = c.typeId;
    chal.timeSurvived += dt;
    auto allGoals = [&]() { for (const auto& g : c.goals) if (challengeProgress(g) < g.value) return false; return true; };
    chal.spawnTimer -= dt;
    if (chal.roundDelay > 0) {  // setTimeout(startRound, 800) after a completed round
        chal.roundDelay -= dt;
        if (chal.roundDelay <= 0) { chal.roundActive = true; chal.enemiesThisRound = 0; chal.spawnTimer = .3f; chal.bossTimer = 2.5f; }
    }
    if (t == "boss_rush") {
        int target = 1;
        for (const auto& g : c.goals) if (g.type == "bosses") target = (int)g.value;
        if (!boss.active) {
            chal.bossTimer -= dt;
            if (chal.bossTimer <= 0 && chal.bossSpawned < target) {
                const int idx = chal.bossSpawned < (int)c.bossIndices.size() ? c.bossIndices[chal.bossSpawned] : -1;
                spawnBoss(idx);
                const int num = chal.bossSpawned + 1;  // dailyChallengeComputeBossScale
                const float scale = 1.30f * (1 + (num - 1) * .10f) * (1 + std::max(0, level - 1) * .03f) * (c.difficulty == "hard" ? 1.4f : c.difficulty == "medium" ? 1.2f : 1.0f);
                boss.hp *= scale; boss.maxHp = boss.hp;
                const float dmgScale = 1 + (scale - 1) * .15f;
                boss.touchDmg = std::floor(boss.touchDmg * dmgScale);
                boss.bulletDmg = std::floor(boss.bulletDmg * dmgScale);
                chal.bossSpawned++;
                chal.bossTimer = (float)P(c, "bossDelay", 3.5) + 5;
            }
        } else chal.bossTimer = (float)P(c, "bossDelay", 3.5) + 5;
    } else if (chal.spawnTimer <= 0) {
        const bool hasLimit = t == "rounds" || t == "no_damage";
        const int alive = (int)enemies.size() + (boss.active ? 1 : 0);
        const bool canSpawn = alive < (int)P(c, "maxAlive", 15);
        const bool canMore = !hasLimit || chal.enemiesThisRound < chal.maxEnemiesThisRound;
        if (canSpawn && canMore && !c.enemyTypes.empty()) {
            int type = enemyTypeOf(c.enemyTypes[(int)rnd(0, (float)c.enemyTypes.size() - .001f)]);
            if (type < 0) type = CHASER;
            spawnOne(type, rnd(0, 2 * kPi));
            Enemy& e = enemies.back();  // dailyChallengeSpawnEnemy stats
            const EnemyDef& d = kEnemyDefs[type];
            const float roundBonus = 1 + std::max(0, chal.currentRound - 1) * (float)P(c, "hpCurve", .1);
            e.hp = e.maxHp = (d.hp + 20) * (float)P(c, "hpMult", 1) * roundBonus;
            e.speed = std::min(d.speed * (float)P(c, "speedMult", 1), 196.0f);
            chal.spawnTimer = (float)P(c, "spawnRate", .4);
            chal.enemiesThisRound++;
        } else if (!canMore) chal.spawnTimer = .5f;
    }
    if ((t == "rounds" || t == "no_damage") && chal.roundActive && chal.enemiesThisRound >= chal.maxEnemiesThisRound && enemies.empty()) {  // dailyChallengeCompleteRound
        chal.roundActive = false; chal.roundsCompleted++;
        if (t == "no_damage") chal.noDamageRounds++;
        if (!allGoals()) { chal.currentRound++; chal.roundDelay = .8f; }
    }
    if (allGoals()) { chal.done = true; gameOver = true; }
}

}  // namespace neon
