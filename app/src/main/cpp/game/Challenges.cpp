#include "Challenges.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>

namespace neon {
namespace {

const char* const kEnemyTypes[13] = {"chaser", "speeder", "swarm", "shooter", "tank", "bomber", "splitter", "sniper", "orbiter", "healer", "ghost", "elite", "dasher"};

struct Modifier { const char* id; int weight; };
const Modifier kModifiers[8] = {{"xp_boost", 3}, {"shard_boost", 3}, {"fast_enemies", 3}, {"tank_enemies", 2}, {"rush", 2}, {"glass_cannon", 2}, {"bonus_shards", 3}, {"one_life", 1}};

struct Range { const char* key; int lo[3], hi[3]; };  // easy / medium / hard
struct Type { const char* id; Range range; };
const Type kTypes[6] = {
    {"survival", {"time", {60, 120, 180}, {90, 150, 240}}},
    {"kills", {"count", {30, 70, 120}, {50, 100, 180}}},
    {"boss_rush", {"count", {1, 2, 3}, {1, 3, 5}}},
    {"rounds", {"rounds", {5, 8, 12}, {7, 10, 15}}},
    {"no_damage", {"rounds", {3, 5, 7}, {4, 6, 9}}},
    {"shards", {"amount", {100, 150, 220}, {120, 180, 260}}},
};
const char* const kDiffs[3] = {"easy", "medium", "hard"};
const char* const kPairs[5][2] = {{"survival", "kills"}, {"kills", "shards"}, {"survival", "shards"}, {"rounds", "kills"}, {"no_damage", "shards"}};

const Type& typeById(const char* id) { for (const Type& t : kTypes) if (std::string(id) == t.id) return t; return kTypes[0]; }

// V8 Array.prototype.sort for n < 64: countAndMakeRun + binaryInsertionSort, comparator = rng() - 0.5 (called in V8's order).
template <class T>
void v8ShuffleSort(std::vector<T>& a, SeededRandom& rng) {
    const int n = (int)a.size();
    if (n < 2) return;
    auto cmp = [&]() { return rng() - 0.5; };
    int runLength = 2;
    {
        const int low = 1;
        const bool desc = cmp() < 0;  // compare(a[1], a[0])
        int idx = low + 1;
        for (; idx < n; idx++) {
            const double order = cmp();  // compare(a[idx], a[idx-1])
            if (desc) { if (order >= 0) break; } else { if (order < 0) break; }
            runLength++;
        }
        if (desc) std::reverse(a.begin(), a.begin() + runLength);
    }
    for (int start = runLength; start < n; start++) {
        int left = 0, right = start;
        const T pivot = a[right];
        while (left < right) {
            const int mid = left + ((right - left) >> 1);
            if (cmp() < 0) right = mid; else left = mid + 1;  // compare(pivot, a[mid])
        }
        for (int p = start; p > left; p--) a[p] = a[p - 1];
        a[left] = pivot;
    }
}

int pickSmartValue(int lo, int hi, std::map<std::string, double>& last, const std::string& key, SeededRandom& rng) {
    const bool has = last.count(key) > 0;
    const double lv = has ? last[key] : 0;
    if (lo == hi) return lo;
    for (int i = 0; i < 10; i++) {
        const int cand = (int)std::floor(rng() * (hi - lo + 1)) + lo;
        if (!has) return cand;
        if (std::fabs(cand - lv) / std::max(lv, 1.0) > 0.15) return cand;
    }
    return (int)std::floor(rng() * (hi - lo + 1)) + lo;
}

void genParams(const Type& t, int value, int d, SeededRandom& rng, Challenge& out) {  // generateParams + getGoal source
    const std::string id = t.id;
    const bool hard = d == 2, med = d == 1;
    std::vector<std::string> pool(kEnemyTypes, kEnemyTypes + 13);
    auto pickEnemies = [&](int n) { v8ShuffleSort(pool, rng); out.enemyTypes.assign(pool.begin(), pool.begin() + n); };
    auto& p = out.params;
    if (id == "survival") {
        const int n = 3 + (int)std::floor(rng() * 3);
        pickEnemies(n);
        p["time"] = value; p["spawnRate"] = 0.3 + (hard ? 0.15 : 0); p["maxAlive"] = 15 + (hard ? 10 : 5);
        p["hpMult"] = hard ? 1.3 : med ? 1.1 : 1.0;
    } else if (id == "kills") {
        const int n = 4 + (int)std::floor(rng() * 4);
        pickEnemies(n);
        p["count"] = value; p["spawnRate"] = 0.15; p["maxAlive"] = 30; p["hpMult"] = hard ? 1.2 : 1.0;
    } else if (id == "boss_rush") {
        std::vector<int> idx(20);
        for (int i = 0; i < 20; i++) idx[i] = i;
        v8ShuffleSort(idx, rng);
        out.bossIndices.assign(idx.begin(), idx.begin() + value);
        p["count"] = value; p["bossDelay"] = hard ? 2.5 : 3.5; p["hpMult"] = hard ? 1.5 : med ? 1.3 : 1.0;
    } else if (id == "rounds") {
        const int n = 5 + (int)std::floor(rng() * 3);
        pickEnemies(n);
        p["rounds"] = value; p["enemiesPerRound"] = 6 + (hard ? 4 : 0); p["hpCurve"] = 0.10 + (hard ? 0.08 : 0); p["speedCurve"] = 0.05;
    } else if (id == "no_damage") {
        std::vector<std::string> weak = {"chaser", "speeder", "swarm", "shooter"};
        const int n = 2 + (int)std::floor(rng() * 3);
        v8ShuffleSort(weak, rng);
        out.enemyTypes.assign(weak.begin(), weak.begin() + n);
        p["rounds"] = value; p["enemiesPerRound"] = 6; p["hpMult"] = 1.0; p["playerHpMult"] = 1.3;
    } else {  // shards
        const int n = 4 + (int)std::floor(rng() * 3);
        pickEnemies(n);
        p["amount"] = value; p["shardMult"] = 10; p["spawnRate"] = 0.15; p["maxAlive"] = 35; p["hpMult"] = 0.8;
    }
}

ChallengeGoal goalOf(const Type& t, const Challenge& c) {
    const std::string id = t.id;
    if (id == "survival") return {"time", c.params.at("time")};
    if (id == "kills") return {"kills", c.params.at("count")};
    if (id == "boss_rush") return {"bosses", c.params.at("count")};
    if (id == "rounds") return {"rounds", c.params.at("rounds")};
    if (id == "no_damage") return {"no_damage_rounds", c.params.at("rounds")};
    return {"shards", c.params.at("amount")};
}

void applyModifier(const std::string& id, Challenge& c) {
    auto& p = c.params;
    auto get = [&](const char* k, double d) { return p.count(k) ? p[k] : d; };
    if (id == "xp_boost") p["xpBoost"] = 1.0;
    else if (id == "shard_boost") p["shardBoost"] = 1.0;
    else if (id == "fast_enemies") { p["speedMult"] = get("speedMult", 1) * 1.5; p["rewardBonus"] = get("rewardBonus", 0) + 5; }
    else if (id == "tank_enemies") { p["hpMult"] = get("hpMult", 1) * 2.0; p["rewardBonus"] = get("rewardBonus", 0) + 5; }
    else if (id == "rush") { p["spawnRate"] = get("spawnRate", 0.4) * 0.5; p["maxAlive"] = get("maxAlive", 15) + 15; p["rewardBonus"] = get("rewardBonus", 0) + 3; }
    else if (id == "glass_cannon") { p["playerHpMult"] = get("playerHpMult", 1) * 0.7; p["rewardBonus"] = get("rewardBonus", 0) + 10; }
    else if (id == "bonus_shards") p["rewardBonus"] = get("rewardBonus", 0) + 15;
    else if (id == "one_life") { p["noRevive"] = 1; p["rewardBonus"] = get("rewardBonus", 0) + 13; }
}

double crGoalSeconds(const ChallengeGoal& g) {
    const double v = g.value;
    if (g.type == "time") return v;
    if (g.type == "kills") return v * 1.6;
    if (g.type == "bosses") return v * 75;
    if (g.type == "rounds" || g.type == "no_damage_rounds") return v * 28;
    if (g.type == "shards") return v * 0.9;
    return v;
}

double typeFactor(const std::string& t) {
    if (t == "no_damage") return 1.7;
    if (t == "boss_rush") return 1.35;
    if (t == "rounds") return 1.1;
    if (t == "shards") return 0.9;
    return 1.0;
}

bool isValid(const Challenge&) { return true; }  // isChallengeValid: forceWeapon/lockSecondaryWeapons/playerHP never occur in generated params

}  // namespace

SeededRandom::SeededRandom(double seed) {
    s = (int64_t)std::fabs(std::floor(seed)) % 2147483647;
    if (s == 0) s = 1;
}
double SeededRandom::operator()() {
    s = (s * 16807) % 2147483647;
    return (double)(s - 1) / 2147483646.0;
}

uint32_t challengeHashString(const std::string& str) {
    int32_t hash = 5381;
    for (unsigned char ch : str) {  // charCodeAt (ASCII keys only)
        hash = (int32_t)((uint32_t)hash * 33u + ch);  // ((hash << 5) + hash) + c, wrapped to int32 by the bit-op below
        hash &= 0x7fffffff;
    }
    return (uint32_t)hash;
}

int64_t challengeSeed(int year, int month, int day, const std::string& playerUuid) {
    const int64_t dateSeed = (int64_t)year * 10000 + month * 100 + day;
    const std::string uuid = playerUuid.empty() ? "default_player" : playerUuid;
    return dateSeed * 1000000 + (int64_t)(challengeHashString(uuid) % 1000000);
}

int computeChallengeReward(const Challenge& c) {
    std::vector<double> secs;
    for (const auto& g : c.goals) secs.push_back(crGoalSeconds(g));
    std::sort(secs.begin(), secs.end(), [](double a, double b) { return a > b; });
    const double time = secs.empty() ? 0 : secs[0] + (secs.size() > 1 && secs[1] != 0 ? secs[1] * 0.5 : 0);
    const double diffF = c.difficulty == "medium" ? 1.2 : c.difficulty == "hard" ? 1.45 : 1.0;
    double tf = typeFactor(c.typeId);
    if (c.isDouble && !c.secondaryTypeId.empty()) tf = (tf + typeFactor(c.secondaryTypeId)) / 2 + 0.1;
    auto P = [&](const char* k) { auto it = c.params.find(k); return it == c.params.end() ? 1.0 : it->second; };
    const double hp = std::pow(std::max(0.5, P("hpMult")), 0.5);
    const double spd = std::pow(std::max(0.5, P("speedMult")), 0.6);
    const double php = std::pow(1 / std::max(0.4, P("playerHpMult")), 0.7);
    const double mf = c.modifierId == "rush" ? 1.15 : c.modifierId == "one_life" ? 1.3 : 1.0;
    double E = time * diffF * tf * hp * spd * php * mf;
    if (c.isDouble) E *= 1.2;
    const double t = std::max(0.0, std::min(1.0, (E - 45) / (900 - 45)));
    double r = 15 + (100 - 15) * t;
    if (c.modifierId == "bonus_shards") r += 10;
    r = std::floor(r / 5 + 0.5) * 5;  // Math.round
    return (int)std::max(15.0, std::min(100.0, r));
}

std::vector<Challenge> generateDailyChallenges(int64_t seed, std::map<std::string, double>& last) {
    SeededRandom rng((double)seed);
    std::vector<Challenge> picked;
    std::set<std::string> used;
    for (int d = 0; d < 3; d++) {
        const std::string diff = kDiffs[d];
        if (rng() < 0.12) {  // double challenge
            const auto& pair = kPairs[(int)std::floor(rng() * 5)];
            const Type& pt = typeById(pair[0]);
            const Type& st = typeById(pair[1]);
            used.insert(pt.id); used.insert(st.id);
            const std::string pk = std::string(pt.id) + "_" + diff + "_d", sk = std::string(st.id) + "_" + diff + "_d";
            const int pv = pickSmartValue(pt.range.lo[d], pt.range.hi[d], last, pk, rng);
            const int sv = pickSmartValue(st.range.lo[d], st.range.hi[d], last, sk, rng);
            last[pk] = pv; last[sk] = sv;
            Challenge a, b;
            genParams(pt, pv, d, rng, a);
            genParams(st, sv, d, rng, b);
            Challenge c;
            c.params = a.params;
            for (const auto& kv : b.params) c.params[kv.first] = kv.second;  // Object.assign
            std::vector<std::string> types;
            for (const auto* src : {&a.enemyTypes, &b.enemyTypes})
                for (const auto& e : *src) if (std::find(types.begin(), types.end(), e) == types.end()) types.push_back(e);
            c.enemyTypes = types;
            if (a.params.count("shardMult") || b.params.count("shardMult"))
                c.params["shardMult"] = std::max(a.params.count("shardMult") ? a.params["shardMult"] : 1, b.params.count("shardMult") ? b.params["shardMult"] : 1);
            c.bossIndices = !a.bossIndices.empty() ? a.bossIndices : b.bossIndices;
            c.goals = {goalOf(pt, a), goalOf(st, b)};
            c.id = std::string("double_") + pt.id + "_" + st.id + "_" + diff + "_" + std::to_string((int)std::floor(rng() * 100000));
            c.typeId = pt.id; c.secondaryTypeId = st.id; c.isDouble = true; c.difficulty = diff;
            c.reward = computeChallengeReward(c);
            picked.push_back(c);
            continue;
        }
        int ti = 0, tries = 0;
        do { ti = (int)std::floor(rng() * 6); tries++; } while (used.count(kTypes[ti].id) && tries < 30);
        const Type& t = kTypes[ti];
        used.insert(t.id);
        const std::string key = std::string(t.id) + "_" + diff;
        const int value = pickSmartValue(t.range.lo[d], t.range.hi[d], last, key, rng);
        last[key] = value;
        Challenge c;
        genParams(t, value, d, rng, c);
        c.goals = {goalOf(t, c)};
        c.id = std::string(t.id) + "_" + diff + "_" + std::to_string((int)std::floor(rng() * 100000));
        c.typeId = t.id; c.difficulty = diff;
        // pickRandomModifier
        if (!(rng() > 0.75)) {
            int total = 0;
            for (const auto& m : kModifiers) total += m.weight;
            double n = rng() * total;
            const char* pick = kModifiers[0].id;
            for (const auto& m : kModifiers) { n -= m.weight; if (n <= 0) { pick = m.id; break; } }
            c.modifierId = pick;
            applyModifier(c.modifierId, c);
        }
        c.reward = computeChallengeReward(c);
        (void)isValid(c);
        picked.push_back(c);
    }
    return picked;
}

std::string dumpChallenge(const Challenge& c) {
    auto num = [](double v) { char b[40]; std::snprintf(b, sizeof b, "%.10g", v); return std::string(b); };
    std::string s = c.id + "|" + c.typeId + "|" + c.secondaryTypeId + "|" + (c.isDouble ? "1" : "0") + "|" + c.difficulty + "|" + std::to_string(c.reward) + "|" + c.modifierId + "|";
    for (const auto& g : c.goals) s += g.type + ":" + num(g.value) + ",";
    s += "|";
    for (const auto& kv : c.params) s += kv.first + "=" + num(kv.second) + ",";  // std::map = sorted keys
    s += "|";
    for (const auto& e : c.enemyTypes) s += e + ",";
    s += "|";
    for (int b : c.bossIndices) s += std::to_string(b) + ",";
    return s;
}

bool parseChallenge(const std::string& line, Challenge& o) {
    std::vector<std::string> f;
    size_t s = 0;
    for (;;) { const size_t i = line.find('|', s); f.push_back(line.substr(s, i == std::string::npos ? i : i - s)); if (i == std::string::npos) break; s = i + 1; }
    if (f.size() != 11) return false;
    auto items = [](const std::string& t) { std::vector<std::string> v; size_t a = 0; while (a < t.size()) { size_t b = t.find(',', a); if (b == std::string::npos) b = t.size(); v.push_back(t.substr(a, b - a)); a = b + 1; } return v; };
    o = Challenge{};
    o.id = f[0]; o.typeId = f[1]; o.secondaryTypeId = f[2]; o.isDouble = f[3] == "1"; o.difficulty = f[4]; o.reward = std::atoi(f[5].c_str()); o.modifierId = f[6];
    for (const auto& g : items(f[7])) { const size_t k = g.find(':'); if (k == std::string::npos) return false; o.goals.push_back({g.substr(0, k), std::atof(g.c_str() + k + 1)}); }
    for (const auto& p : items(f[8])) { const size_t k = p.find('='); if (k == std::string::npos) return false; o.params[p.substr(0, k)] = std::atof(p.c_str() + k + 1); }
    o.enemyTypes = items(f[9]);
    for (const auto& b : items(f[10])) o.bossIndices.push_back(std::atoi(b.c_str()));
    return !o.goals.empty();
}

}  // namespace neon
