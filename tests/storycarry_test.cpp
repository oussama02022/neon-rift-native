// Carried story player survives saveStory -> loadStory (StoryCarryIO.h).
#include <cstdio>
#include "Game.h"
#include "GameState.h"
#include "StoryCarryIO.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)

int main() {
    {   // Owner 39: a story level ends (storyWon) when every stage enemy is dead; no endless wave++.
        neon::Game g(9); g.resize(1920, 1080, 2); g.startStory(1);
        g.playerHp = g.playerMaxHp = 1e9f;
        int w0 = g.wave; int guard = 0;
        while (!g.storyWon && guard++ < 60 * 300) {
            for (auto& e : g.enemies) e.hp = 0;
            g.update(1.f / 60);
        }
        CHECK(g.storyWon, "story level 1 reaches storyWon");
        CHECK(g.wave == w0, "story does not advance endless waves");
    }
    neon::Game a(3);
    a.resize(1920, 1080, 2);
    neon::StoryState st;
    neon::storyCarryToState(a, st);
    CHECK(st.persistent.perks.find("carry") == st.persistent.perks.end(), "no carry -> nothing written");

    a.storyCarry.valid = true; a.storyCarry.level = 7; a.storyCarry.xp = 12.5f; a.storyCarry.xpNext = 300; a.storyCarry.maxHp = 130;
    a.storyCarry.pending = 2; a.storyCarry.upLevel[neon::UP_CALIBER] = 3; a.storyCarry.upBonus[neon::UP_CRIT] = 0.5f;
    a.storyCarry.nukeReady = 2; a.storyCarry.nukeCharge = 40;
    neon::storyCarryToState(a, st);
    const std::string text = neon::saveStory(st);

    neon::StoryState loaded;
    CHECK(neon::loadStory(text, loaded), "save text loads");
    neon::Game b(4);
    b.resize(1920, 1080, 2);
    neon::storyCarryFromState(b, loaded);
    const auto& c = b.storyCarry;
    CHECK(c.valid && c.level == 7 && c.xp == 12.5f && c.xpNext == 300 && c.maxHp == 130, "level/xp/maxHp round-trip");
    CHECK(c.pending == 2 && c.upLevel[neon::UP_CALIBER] == 3 && c.upBonus[neon::UP_CRIT] == 0.5f && c.upLevel[neon::UP_CRIT] == 0, "upgrades round-trip");
    CHECK(c.nukeReady == 2 && c.nukeCharge == 40, "nuke round-trip");

    neon::Game d(5);
    neon::storyCarryFromState(d, neon::StoryState{});
    CHECK(!d.storyCarry.valid, "a fresh save carries nothing");

    b.startStory(2);  // the restored player is the one that starts the level
    CHECK(b.level == 7 && b.upLevel[neon::UP_CALIBER] == 3 && b.playerMaxHp >= 130, "startStory uses the loaded carry");
    std::puts(fails ? "FAILED" : "storycarry_test OK");
    return fails ? 1 : 0;
}
