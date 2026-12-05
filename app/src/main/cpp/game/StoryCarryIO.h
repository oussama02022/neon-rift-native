// Bridges Game::StoryCarry (the carried story player) and GameState.h's StoryPlayer so it is saved by saveStory/loadStory.
// Upgrade levels use the perks map: "up<i>" / "ub<i>" (rarity bonus) / "pending" / "carry" (marker = a level was won).
#pragma once
#include <algorithm>
#include <cmath>
#include <string>

#include "Game.h"
#include "GameState.h"

namespace neon {

inline void storyCarryToState(const Game& g, StoryState& s) {
    const Game::StoryCarry& c = g.storyCarry;
    if (!c.valid) return;
    StoryPlayer& p = s.persistent;
    p.level = c.level; p.xp = c.xp; p.next = c.xpNext; p.maxHp = c.maxHp;
    p.nuke.charge = c.nukeCharge; p.nuke.ready = c.nukeReady;
    p.perks.clear();
    p.perks["carry"] = 1;
    p.perks["pending"] = c.pending;
    for (int i = 0; i < kUpgradeCount; i++) {
        if (c.upLevel[i]) p.perks["up" + std::to_string(i)] = c.upLevel[i];
        if (c.upBonus[i] != 0) p.perks["ub" + std::to_string(i)] = c.upBonus[i];
    }
}

inline void storyCarryFromState(Game& g, const StoryState& s) {
    const StoryPlayer& p = s.persistent;
    const auto marker = p.perks.find("carry");
    if (marker == p.perks.end() || marker->second == 0) return;  // never won a level with this save
    Game::StoryCarry c;
    c.valid = true;
    c.level = std::max(1, (int)p.level); c.xp = std::max(0.0f, (float)p.xp);
    c.xpNext = p.next > 0 ? (float)p.next : (float)base::XP_BASE; c.maxHp = p.maxHp > 0 ? (float)p.maxHp : (float)base::HP;
    c.nukeCharge = (float)p.nuke.charge; c.nukeReady = (int)p.nuke.ready;
    if (const auto it = p.perks.find("pending"); it != p.perks.end()) c.pending = std::max(0, (int)it->second);
    for (int i = 0; i < kUpgradeCount; i++) {
        if (const auto it = p.perks.find("up" + std::to_string(i)); it != p.perks.end()) c.upLevel[i] = std::max(0, (int)it->second);
        if (const auto it = p.perks.find("ub" + std::to_string(i)); it != p.perks.end()) c.upBonus[i] = (float)it->second;
    }
    g.storyCarry = c;
}

}  // namespace neon
