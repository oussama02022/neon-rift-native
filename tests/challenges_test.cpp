// Daily challenge generator vs the original JS (tests/data/challenges_golden.txt, made by tools/gen_challenges_golden.js).
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include "Challenges.h"
using namespace neon;

int main() {
    std::ifstream f("tests/data/challenges_golden.txt");
    if (!f) { std::puts("challenges_test: golden file missing (run from repo root)"); return 1; }
    std::string line;
    int fails = 0, checked = 0;
    std::map<std::string, double> last;
    while (std::getline(f, line)) {
        if (line.rfind("hash ", 0) == 0) {
            std::istringstream ss(line.substr(5)); std::string key; unsigned long want; ss >> key >> want;
            if (challengeHashString(key) != want) { std::printf("hash %s: %u != %lu\n", key.c_str(), challengeHashString(key), want); fails++; }
            continue;
        }
        if (line.rfind("seed ", 0) == 0) {
            std::istringstream ss(line.substr(5)); int mode; long long seed; ss >> mode >> seed;
            if (mode == 0) last.clear();
            else if (seed == 20261204000000LL) last.clear();  // first seed of the carried pass
            const auto cs = generateDailyChallenges(seed, last);
            for (const auto& c : cs) {
                std::string want; std::getline(f, want);
                const std::string got = dumpChallenge(c);
                checked++;
                Challenge back;  // parse(dump(c)) must reproduce the challenge
                if (!parseChallenge(got, back) || dumpChallenge(back) != got) { if (fails < 5) std::printf("round trip failed: %s\n", got.c_str()); fails++; }
                if (got != want) { if (fails < 5) std::printf("seed %lld mismatch\n  got  %s\n  want %s\n", seed, got.c_str(), want.c_str()); fails++; }
            }
        }
    }
    if (checked < 900) { std::printf("only %d challenges checked\n", checked); return 1; }
    if (fails) { std::printf("challenges_test FAILED (%d)\n", fails); return 1; }
    std::printf("challenges_test OK (%d challenges)\n", checked);
    return 0;
}
