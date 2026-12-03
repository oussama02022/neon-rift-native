// Savable game state, ported from js/core/state.js: story progress, the carried-over story player
// (storyPersistent), NG+ counters and per-run statistics. Defaults and load validation follow the original.
// Pure data (no GL, no Android, no file access): the caller stores the text returned by saveStory().
// The text format is native (line based), not the original JSON.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>

namespace neon {

inline constexpr int kStoryMaxLevel = 200;  // STORY_CONFIG.MAX_LEVEL

struct StoryNuke {  // storyPersistent.nuke
    bool unlocked = false;
    double charge = 0, ready = 0, maxReady = 1, chargeRate = 1.0, radius = 280, damage = 300;
    double nukeRateLvl = 0, nukeRadiusLvl = 0, nukeDamageLvl = 0, nukeChargesLvl = 0;
};

struct StoryPlayer {  // storyPersistent
    double damageMul = 1, speedMul = 1, rateMul = 1, magnetMul = 1;
    double maxHp = 100, level = 1, xp = 0, next = 80;
    double multi = 0, crit = 0.08, critDmg = 2;
    double bulletSize = 1, bulletSizeLevel = 0;
    double thornsLevel = 0, powerDuration = 30;
    StoryNuke nuke;
    bool doublePickUsed = false;
    std::string storyWeaponId = "pistol";
    std::map<std::string, double> perks;
};

struct StoryState {
    int unlocked = 1;          // storyProgress.unlocked
    std::map<int, int> stars;  // storyProgress.stars: level -> 0..3
    StoryPlayer persistent;
    int ngPlus = 0, ngPlusUnlocked = 0;

    int levelStars(int level) const {  // storyGetLevelStars
        const auto it = stars.find(level);
        return it == stars.end() ? 0 : it->second;
    }
    int totalStars() const {  // storyGetTotalStars
        int n = 0;
        for (const auto& s : stars) n += s.second;
        return n;
    }
    int completedCount() const { return (int)stars.size(); }  // storyGetCompletedCount
};

struct RunStats {  // _runStats
    double startTime = 0;
    int kills = 0, bossesKilled = 0;
    double shardsEarned = 0, damageTaken = 0;
    int waveReached = 1;
};

namespace state_detail {

// Calls f(key, field) for every numeric field of the story player.
template <class P, class F> void numbers(P& p, F&& f) {
    f("damageMul", p.damageMul); f("speedMul", p.speedMul); f("rateMul", p.rateMul); f("magnetMul", p.magnetMul);
    f("maxHp", p.maxHp); f("level", p.level); f("xp", p.xp); f("next", p.next);
    f("multi", p.multi); f("crit", p.crit); f("critDmg", p.critDmg);
    f("bulletSize", p.bulletSize); f("bulletSizeLevel", p.bulletSizeLevel);
    f("thornsLevel", p.thornsLevel); f("powerDuration", p.powerDuration);
    f("nuke.charge", p.nuke.charge); f("nuke.ready", p.nuke.ready); f("nuke.maxReady", p.nuke.maxReady);
    f("nuke.chargeRate", p.nuke.chargeRate); f("nuke.radius", p.nuke.radius); f("nuke.damage", p.nuke.damage);
    f("nuke.nukeRateLvl", p.nuke.nukeRateLvl); f("nuke.nukeRadiusLvl", p.nuke.nukeRadiusLvl);
    f("nuke.nukeDamageLvl", p.nuke.nukeDamageLvl); f("nuke.nukeChargesLvl", p.nuke.nukeChargesLvl);
}

inline bool number(const std::string& s, double& out) {
    char* end = nullptr;
    const double v = std::strtod(s.c_str(), &end);
    if (s.empty() || *end != '\0' || !std::isfinite(v)) return false;
    out = v;
    return true;
}

}  // namespace state_detail

inline std::string saveStory(const StoryState& s) {  // storyProgressSave
    std::ostringstream o;
    o.precision(17);
    o << "neon_story_v2\n";
    o << "unlocked=" << s.unlocked << "\nngPlus=" << s.ngPlus << "\nngPlusUnlocked=" << s.ngPlusUnlocked << '\n';
    for (const auto& st : s.stars) o << "star." << st.first << '=' << st.second << '\n';
    state_detail::numbers(s.persistent, [&](const char* k, const double& v) { o << "p." << k << '=' << v << '\n'; });
    o << "p.nuke.unlocked=" << (s.persistent.nuke.unlocked ? 1 : 0) << '\n';
    o << "p.doublePickUsed=" << (s.persistent.doublePickUsed ? 1 : 0) << '\n';  // saved, not restored (as in the original)
    o << "p.storyWeaponId=" << s.persistent.storyWeaponId << '\n';
    for (const auto& k : s.persistent.perks) o << "perk." << k.first << '=' << k.second << '\n';
    return o.str();
}

// storyProgressLoad: applies valid values over `s`; anything missing or invalid keeps the current value.
// Returns false (and leaves `s` untouched) when the text is not a story save.
inline bool loadStory(const std::string& text, StoryState& s) {
    std::istringstream in(text);
    std::string line;
    if (!std::getline(in, line) || line != "neon_story_v2") return false;
    std::map<std::string, std::string> kv;
    while (std::getline(in, line)) {
        const auto eq = line.find('=');
        if (eq != std::string::npos) kv[line.substr(0, eq)] = line.substr(eq + 1);
    }
    double v = 0;
    auto get = [&](const std::string& k) {
        const auto it = kv.find(k);
        return it != kv.end() && state_detail::number(it->second, v);
    };
    if (get("unlocked")) s.unlocked = (int)std::max(1.0, std::min(std::floor(v), (double)kStoryMaxLevel));
    std::map<int, int> stars;
    std::map<std::string, double> perks;
    for (const auto& e : kv) {
        double n = 0;
        if (!state_detail::number(e.second, n)) continue;
        if (e.first.rfind("star.", 0) == 0 && n >= 0) {
            double level = 0;
            if (state_detail::number(e.first.substr(5), level)) stars[(int)level] = (int)std::min(3.0, std::floor(n));
        } else if (e.first.rfind("perk.", 0) == 0) {
            perks[e.first.substr(5)] = n;
        }
    }
    s.stars = stars;
    StoryPlayer& p = s.persistent;
    state_detail::numbers(p, [&](const char* k, double& field) {
        if (!get(std::string("p.") + k)) return;
        const std::string key = k;
        if (key == "level" && v < 1) return;
        if (key == "xp" && v < 0) return;
        if ((key == "next" || key == "maxHp") && v <= 0) return;
        field = v;
    });
    if (get("p.nuke.unlocked")) p.nuke.unlocked = v != 0;
    const auto w = kv.find("p.storyWeaponId");
    if (w != kv.end() && !w->second.empty()) p.storyWeaponId = w->second;
    if (!perks.empty()) p.perks = perks;
    if (get("ngPlus")) s.ngPlus = (int)v;
    if (get("ngPlusUnlocked")) s.ngPlusUnlocked = (int)v;
    return true;
}

}  // namespace neon
