// Daily challenge generator (js/core/challenges.js): seeded RNG, 6 types, 8 modifiers, double challenges, smart reward.
// Pure logic (no game state). The V8 `[...].sort(() => rng() - 0.5)` shuffle is reproduced exactly (binary insertion sort).
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace neon {

struct ChallengeGoal { std::string type; double value = 0; };

struct Challenge {
    std::string id, typeId, secondaryTypeId, difficulty, modifierId;  // modifierId empty = none
    bool isDouble = false;
    std::vector<ChallengeGoal> goals;
    std::map<std::string, double> params;  // numeric params (time, count, spawnRate, hpMult, ...); noRevive as 1
    std::vector<std::string> enemyTypes;
    std::vector<int> bossIndices;
    int reward = 0;
};

struct SeededRandom {
    int64_t s;
    explicit SeededRandom(double seed);
    double operator()();
};

uint32_t challengeHashString(const std::string& str);                                 // hashString
int64_t challengeSeed(int year, int month, int day, const std::string& playerUuid);  // getTodayChallengeSeed (UTC date)
int computeChallengeReward(const Challenge& c);
// generateDailyChallenges(): `lastValues` is state.dailyChallenges.lastValues (read and updated).
std::vector<Challenge> generateDailyChallenges(int64_t seed, std::map<std::string, double>& lastValues);
bool parseChallenge(const std::string& line, Challenge& out);  // inverse of dumpChallenge
std::string dumpChallenge(const Challenge& c);  // stable text form used by tests/challenges_test.cpp and the JS comparison

}  // namespace neon
