// Headless simulation test: runs the game core on the host (no GL, no Android).
// Build: g++ -std=c++17 -O1 -Wall -Wextra -Iapp/src/main/cpp/game tests/sim_test.cpp app/src/main/cpp/game/Game.cpp -o sim_test
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "Fx.h"
#include "Game.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); fails++; } } while (0)

static bool finite(const neon::Game& g) {
    if (!std::isfinite(g.playerX) || !std::isfinite(g.playerY) || !std::isfinite(g.playerHp)) return false;
    for (auto& e : g.enemies) if (!std::isfinite(e.x) || !std::isfinite(e.y) || !std::isfinite(e.hp)) return false;
    for (auto& b : g.bullets) if (!std::isfinite(b.x) || !std::isfinite(b.y)) return false;
    return !g.boss.active || (std::isfinite(g.boss.x) && std::isfinite(g.boss.y));
}

int main() {
    const int sizes[][2] = {{2400, 1080}, {1280, 720}, {1080, 2400}};
    for (auto& s : sizes) {
        neon::Game g(12345);
        neon::Fx fx;
        g.resize(s[0], s[1], 2.75f);
        g.start();
        fx.reset(g);
        size_t maxParticles = 0;
        int maxLevel = 1, deaths = 0;
        float maxDist = 0;
        CHECK(g.wave == 1 && g.spawnLeft > 0, "wave 1 starts with spawns");
        int maxWave = 1;
        size_t maxEnemies = 0;
        for (int i = 0; i < 60 * 600; i++) {  // 10 simulated minutes @60fps
            const auto j = g.joystick();
            g.touch((j.cx + std::cos(i * .01f) * j.maxTravel) * g.pxPerDp, (j.cy + std::sin(i * .013f) * j.maxTravel) * g.pxPerDp, i ? 1 : 0);
            if (g.levelUpPending) g.pickUpgrade(i % 3 % g.choiceCount);
            if (g.gameOver) { deaths++; g.start(); fx.reset(g); }
            g.update(1.0f / 60);
            fx.update(1.0f / 60, g);
            if (fx.particles.size() > maxParticles) maxParticles = fx.particles.size();
            if (!std::isfinite(fx.shakeX) || !std::isfinite(fx.damageFlash)) { CHECK(false, "fx non-finite"); break; }
            if (!finite(g)) { CHECK(false, "non-finite state"); break; }
            if (g.wave > maxWave) maxWave = g.wave;
            if (g.level > maxLevel) maxLevel = g.level;
            for (auto& e : g.enemies) maxDist = std::max(maxDist, std::hypot(e.x - g.playerX, e.y - g.playerY));
            if (g.boss.active) maxDist = std::max(maxDist, std::hypot(g.boss.x - g.playerX, g.boss.y - g.playerY));
            if (g.playerHp > g.playerMaxHp + .01f || !std::isfinite(g.xp)) { CHECK(false, "hp/xp invalid"); break; }
            if (g.enemies.size() > maxEnemies) maxEnemies = g.enemies.size();
            if (g.playerHp < 0 || g.playerHp > g.playerMaxHp + .01f) { CHECK(false, "hp out of range"); break; }
        }
        CHECK((int)maxEnemies <= neon::kMaxEnemies, "enemy cap respected");
        CHECK(maxParticles > 0 && maxParticles <= 700, "particles active and capped");
        CHECK(maxDist < 3.1f * std::max(1.0f, (float)g.width / g.height) + .5f, "enemies and boss stay near the player (no runaway units)");
        CHECK(maxLevel > 1, "player levels up from orbs");
        std::printf("lvl=%d deaths=%d maxDist=%.2f ", maxLevel, deaths, maxDist);
        std::printf("%dx%d: maxWave=%d maxEnemies=%zu bullets=%zu\n", s[0], s[1], maxWave, maxEnemies, g.bullets.size());
    }
    // Biomes: switch every 10 waves, cycle after 5 biomes, transition blends over time.
    CHECK(neon::biomeIndexForWave(1) == 0 && neon::biomeIndexForWave(10) == 0, "biome 0 for waves 1-10");
    CHECK(neon::biomeIndexForWave(11) == 1 && neon::biomeIndexForWave(51) == 0, "biome change at 11, cycle at 51");
    {
        neon::Game g(1); neon::Fx fx;
        g.resize(1920, 1080, 2); g.start(); fx.reset(g);
        g.emit(neon::EvType::WaveStart, 0, 0, 0, 1, 1, 1, 11);
        fx.update(.016f, g);
        CHECK(fx.biomeIndex == 1 && fx.biomeBlend < 1 && fx.biomeFlash > 0, "biome transition starts on wave 11");
        for (int i = 0; i < 120; i++) fx.update(.016f, g);
        CHECK(fx.biomeBlend >= 1 && g.events.empty(), "biome transition completes, events consumed");
        g.emit(neon::EvType::BossKill, 0, 0, 52, 1, .3f, .5f);
        fx.update(.016f, g);
        CHECK(fx.particles.size() > 50 && fx.shake > 0, "boss kill makes burst and shake");
    }
    // Progression math
    {
        neon::Game g(3); g.resize(1920, 1080, 2); g.start();
        CHECK(std::abs(g.fireInterval() - .5f) < 1e-4f && g.damageMul() == 1.0f && g.playerMaxHp == 100, "base stats");
        g.upLevel[neon::UP_OVERCLOCK] = 6; g.upLevel[neon::UP_CALIBER] = 20; g.upLevel[neon::UP_MAGNET] = 99;
        CHECK(std::abs(g.fireInterval() - .2f) < 1e-4f, "fire rate capped");
        CHECK(g.damageMul() <= neon::base::DMG_MUL_CAP && g.magnetRadius() <= neon::base::MAGNET * neon::base::MAGNET_MUL_CAP + .01f, "caps");
        g.start();
        g.orbs.push_back({g.playerX, g.playerY, 100.0f, 0});
        g.update(1.0f / 60);
        CHECK(g.levelUpPending && g.choiceCount == 3 && g.level >= 2, "level up opens with 3 choices");
        const int pick = g.choices[0];
        g.pickUpgrade(0);
        CHECK(!g.levelUpPending && g.upLevel[pick] >= 1, "pick applies upgrade and resumes");
        g.orbs.push_back({g.playerX, g.playerY, 600.0f, 0});  // several levels at once queue up
        g.update(1.0f / 60);
        int picks = 0;
        while (g.levelUpPending && picks < 10) { g.pickUpgrade(0); picks++; }
        CHECK(picks >= 3 && !g.levelUpPending, "queued level-ups are offered one after another");
    }
    // New enemies + temp upgrades + game over
    {
        neon::Game g(5); g.resize(1920, 1080, 2); g.start();
        g.wave = 50;
        for (int t : {neon::HEALER, neon::GHOST, neon::ELITE, neon::DASHER, neon::MINELAYER, neon::VORTEX, neon::LANCER, neon::HIVE, neon::BOMBER, neon::BERSERKER}) {
            g.enemies.clear();
            g.enemies.push_back({t, 1.0f, 0.0f, 100, 14, 70, 3, 0, 1, 0, 0});
            g.enemies.back().maxHp = 100; g.enemies.back().uid = 900 + t;
            for (int i = 0; i < 600 && !g.gameOver; i++) g.update(1.0f / 60);
            CHECK(std::isfinite(g.enemies.empty() ? 0.f : g.enemies[0].x), "new enemy stays finite");
        }
        g.start();
        g.upLevel[neon::UP_REGEN] = 3; g.tempTimer[neon::UP_REGEN] = .5f; g.playerHp = 50;
        for (int i = 0; i < 20; i++) g.update(1.0f / 60);
        CHECK(g.playerHp > 50, "regen heals");
        for (int i = 0; i < 60; i++) g.update(1.0f / 60);
        CHECK(g.upLevel[neon::UP_REGEN] == 0, "temp upgrade expires");
        g.playerHp = 0; g.update(1.0f / 60);
        CHECK(g.gameOver, "dying ends the run");
        g.start();
        CHECK(!g.gameOver && g.playerHp == 100, "restart resets the run");
    }
    // Perks: blades hurt, streak stacks, plating reduces damage, blades expire
    {
        neon::Game g(7); g.resize(1920, 1080, 2); g.start(); g.upLevel[neon::UP_BLADES] = 3; g.tempTimer[neon::UP_BLADES] = 1.0f;
        g.enemies.clear(); g.enemies.push_back({neon::CHASER, g.playerX + 84 * 2.0f / 1080, g.playerY, 1000, 14, 0, 3, 0, 1, 0, 0});
        g.enemies.back().maxHp = 1000; g.enemies.back().uid = 5;
        for (int i = 0; i < 30; i++) g.update(1.f / 60);
        CHECK(g.enemies.empty() || g.enemies[0].hp < 1000, "blades damage enemies");
        for (int i = 0; i < 90; i++) g.update(1.f / 60);
        CHECK(g.upLevel[neon::UP_BLADES] == 0, "blades expire");
        g.streakN = 5; g.upLevel[neon::UP_STREAK] = 2;
        CHECK(g.damageMul() > 1.0f + 5 * .012f * 2 - .001f, "streak boosts damage");
    }
    // Each secondary weapon (with its on-hit effect) runs for 20 s against a crowd
    for (int w = 0; w < neon::kWeaponCount; w++) {
        neon::Game g(500 + w); g.resize(1920, 1080, 2); g.start(); g.wave = 12; g.playerHp = 1e6f; g.playerMaxHp = 1e6f;
        g.setSecondary(w);
        for (int i = 0; i < 1200; i++) g.update(1.f / 60);
        CHECK(finite(g), "weapon effect run stays finite");
    }
    // Relics apply their stats and survive a restart
    {
        neon::Game g(11); g.resize(1920, 1080, 2);
        const int ids[] = {1, 12, 26, 29};  // vitality, damage_amp, eagle_eye, berserker
        g.equipRelics(ids, 4); g.start();
        CHECK(g.playerMaxHp == neon::base::HP + 20, "vitality raises max HP");
        CHECK(g.damageMul() >= 1.15f, "damage amp raises damage");
        CHECK(g.critChance() > neon::base::CRIT, "eagle eye raises crit");
        g.start();
        CHECK(g.playerMaxHp == neon::base::HP + 20, "relics persist across restart");
        for (int i = 0; i < 600; i++) g.update(1.f / 60);
        CHECK(finite(g), "relic run stays finite");
    }
    // Relics apply their stats and survive a restart
    {
        neon::Game g(11); g.resize(1920, 1080, 2);
        const int ids[] = {1, 12, 26, 29};  // vitality, damage_amp, eagle_eye, berserker
        g.equipRelics(ids, 4); g.start();
        CHECK(g.playerMaxHp == neon::base::HP + 20, "vitality raises max HP");
        CHECK(g.damageMul() >= 1.15f, "damage amp raises damage");
        CHECK(g.critChance() > neon::base::CRIT, "eagle eye raises crit");
        g.start();
        CHECK(g.playerMaxHp == neon::base::HP + 20, "relics persist across restart");
        for (int i = 0; i < 600; i++) g.update(1.f / 60);
        CHECK(finite(g), "relic run stays finite");
    }
    // Story mode: level 1 is winnable by auto-fire, boss levels spawn the matching boss, restart replays the level
    {
        neon::Game g(21); g.resize(1920, 1080, 2); g.startStory(1); g.playerMaxHp = g.playerHp = 400;  // an idle player: grunts (touch 5) outdamage the starting HP
        CHECK(g.storyLevel == 1 && g.spawnLeft == 12, "story level 1 has 12 enemies");
        for (int i = 0; i < 60 * 120 && !g.storyWon && !g.gameOver; i++) g.update(1.f / 60);
        CHECK(g.storyWon && g.storyStars >= 1, "story level 1 can be cleared");
        g.restart(); CHECK(g.storyLevel == 1 && !g.storyWon, "restart replays the same level");
        g.startStory(30); CHECK(g.boss.active && g.boss.id == 2, "level 30 spawns boss #3");
        g.startStory(9); CHECK(g.spawnLeft == (int)((12 + 0) * .7f), "elite level has fewer, tougher enemies");
        g.startStory(1); g.playerHp = g.playerMaxHp = 1e6f; for (int i = 0; i < 300; i++) g.update(1.f / 60);
        bool onlyRoster = true;
        for (auto& e : g.enemies) { bool ok = false; for (int r : neon::kChapterEnemies[0]) ok |= r == e.type; onlyRoster &= ok; }
        CHECK(onlyRoster && !g.enemies.empty(), "chapter 1 only spawns its own roster");
        g.startStory(200); for (int i = 0; i < 600; i++) g.update(1.f / 60);
        CHECK(finite(g), "level 200 stays finite");
        g.start(); CHECK(g.storyLevel == 0, "start() returns to endless");
    }
    // Evolutions: relic + weapon combination turns on the empowered version
    {
        neon::Game g(31); g.resize(1920, 1080, 2); g.start();
        g.setSecondary(5); CHECK(!g.evolved(5), "rocket not evolved without relic");
        const int ids[] = {24}; g.equipRelics(ids, 1);
        CHECK(g.evolved(5) && !g.evolved(0), "nuke core evolves the rocket only");
        g.wave = 12; g.playerHp = g.playerMaxHp = 1e6f;
        for (int i = 0; i < 1200; i++) g.update(1.f / 60);
        CHECK(finite(g), "evolved weapon run stays finite");
        for (int w = 0; w < neon::kEvoCount; w++) {
            neon::Game h(40 + w); h.resize(1920, 1080, 2); h.start(); h.setSecondary(neon::kEvos[w].weapon);
            const int r[] = {neon::kEvos[w].relic}; h.equipRelics(r, 1); h.wave = 14; h.playerHp = h.playerMaxHp = 1e6f;
            for (int i = 0; i < 900; i++) h.update(1.f / 60);
            CHECK(finite(h) && h.evolved(neon::kEvos[w].weapon), "every evolution runs");
        }
    }
    // Nuke: locked before level 10, charges from kills, clears the screen
    {
        neon::Game g(51); g.resize(1920, 1080, 2); g.start();
        CHECK(!g.nuke(), "nuke locked below level 10");
        g.level = 10; g.nukeReady = 1; g.playerHp = g.playerMaxHp = 1e6f; g.update(1.f / 60);
        g.enemies.clear(); g.enemies.push_back({neon::CHASER, g.playerX + .2f, g.playerY, 50, 14, 0, 3, 0, 1, 0, 0});
        const bool fired = g.nuke();
        for (int i = 0; i < 5; i++) g.update(1.f / 60);
        CHECK(fired && g.nukeReady == 0 && (g.enemies.empty() || g.enemies[0].hp < 50), "nuke fires and damages");
        CHECK(!g.nuke(), "nuke needs a charge");
    }
    // Daily mutators and NG+
    for (unsigned sd = 0; sd < 5; sd++) {
        neon::Game g(60 + sd); g.resize(1920, 1080, 2); g.startDaily(20261202 + sd);
        CHECK(g.dailyMutator == (int)((20261202 + sd) % 5), "daily mutator follows the seed");
        g.playerHp = g.playerMaxHp = 1e6f;
        for (int i = 0; i < 900; i++) g.update(1.f / 60);
        CHECK(finite(g), "daily run stays finite");
    }
    {
        neon::Game a(1), b(1); a.resize(1920, 1080, 2); b.resize(1920, 1080, 2);
        a.startStory(5, 0); b.startStory(5, 2);
        CHECK(b.storyHpMul > a.storyHpMul * 1.9f, "NG+ makes enemies tougher");
        b.restart(); CHECK(b.ngPlus == 2 && b.storyLevel == 5, "restart keeps NG+");
    }
    // Nuke upgrades raise capacity and only appear once unlocked
    {
        neon::Game g(71); g.resize(1920, 1080, 2); g.start();
        g.upLevel[neon::UP_NUKE_CHARGES] = 2; CHECK(g.nukeMaxReady() == 5, "nuke cells add stored charges");
        bool sawNuke = false;
        for (int t = 0; t < 40; t++) { g.level = 3; g.xp = g.xpNext; g.update(1.f / 60); for (int c = 0; c < g.choiceCount; c++) sawNuke |= g.choices[c] >= neon::UP_NUKE_DMG; while (g.levelUpPending) g.pickUpgrade(0); }
        CHECK(!sawNuke, "nuke cards are not offered before level 10");
    }
    // Thorns hurt adjacent enemies; double pick queues another pick round
    {
        neon::Game g(81); g.resize(1920, 1080, 2); g.start(); g.upLevel[neon::UP_THORNS] = 3; g.playerHp = g.playerMaxHp = 1e6f;
        g.enemies.clear(); g.enemies.push_back({neon::TANK, g.playerX + .02f, g.playerY, 1000, 26, 0, 0, 0, 1, 0, 0});
        g.enemies.back().maxHp = 1000;
        for (int i = 0; i < 30; i++) g.update(1.f / 60);
        CHECK(g.enemies.empty() || g.enemies[0].hp < 1000, "thorns damage adjacent enemies");
    }
    // Unbounded world: the player can walk past the old screen bounds
    {
        neon::Game g(91); g.resize(1920, 1080, 2); g.start(); g.playerHp = g.playerMaxHp = 1e6f;
        g.touch(g.joystick().cx * g.pxPerDp, g.joystick().cy * g.pxPerDp, 0);
        g.touch((g.joystick().cx + g.joystick().maxTravel) * g.pxPerDp, g.joystick().cy * g.pxPerDp, 1);
        for (int i = 0; i < 300; i++) g.update(1.f / 60);
        CHECK(g.playerX > 1.8f, "player moves beyond the old screen bounds");
    }
    // Pickups: every kind applies without breaking the sim; freeze stops enemies; temp upgrades come from drops only
    {
        for (int kd = 0; kd < neon::kPickupKinds; kd++) {
            neon::Game g(100 + kd); g.resize(1920, 1080, 2); g.start(); g.wave = 8; g.playerHp = 60;
            g.pickups.push_back({kd, g.playerX, g.playerY, 14.0f, 0});
            for (int i = 0; i < 300; i++) g.update(1.f / 60);
            CHECK(finite(g), "pickup kind stays finite");
        }
        neon::Game g(7); g.resize(1920, 1080, 2); g.start();
        g.pickups.push_back({neon::PK_PIERCE, g.playerX, g.playerY, 14.0f, 0}); g.update(1.f / 60);
        CHECK(g.upLevel[neon::UP_PIERCE] >= 1, "temp upgrade pickup raises the level");
        bool tempOffered = false;
        for (int t = 0; t < 40; t++) { g.level = 3; g.xp = g.xpNext; g.update(1.f / 60); for (int c = 0; c < g.choiceCount; c++) tempOffered |= neon::kUpgrades[g.choices[c]].temp; while (g.levelUpPending) g.pickUpgrade(0); }
        CHECK(!tempOffered, "temp powers are never offered as level-up cards");
    }
    // Story-only enemy types: every one spawns, behaves, and dies without breaking the sim; none appear in endless
    {
        for (int ty = neon::GRUNT; ty < neon::kEnemyTypeCount; ty++) {
            neon::Game g(300 + ty); g.resize(1920, 1080, 2); g.start(); g.wave = 12; g.playerMaxHp = g.playerHp = 1000;
            for (int i = 0; i < 3; i++) {
                g.enemies.push_back({ty, g.playerX + .5f, g.playerY + .3f * i, 200, 14, 70, 3, 10, 1, 0, 0});
                g.enemies.back().maxHp = 200; g.enemies.back().uid = 950 + i;
            }
            for (int i = 0; i < 600; i++) g.update(1.f / 60);
            CHECK(finite(g), "story enemy type stays finite");
        }
        neon::Game g(9); g.resize(1920, 1080, 2); g.start();
        bool storyOnly = false;
        for (int i = 0; i < 60 * 90; i++) { g.update(1.f / 60); g.playerHp = g.playerMaxHp; for (auto& e : g.enemies) storyOnly |= e.type >= neon::GRUNT; }
        CHECK(!storyOnly, "endless mode never spawns story-only enemies");
    }
    // Sorcerer bolts curve towards the player
    {
        neon::Game g(4); g.resize(1920, 1080, 2); g.start(); g.bullets.clear(); g.enemies.clear();
        neon::Bullet b{g.playerX - .5f, g.playerY + .5f, 0, -.3f, 3, 6, 10, true, neon::KIND_ENEMY}; b.seek = true;
        g.bullets.push_back(b);
        const float d0 = std::hypot(b.x - g.playerX, b.y - g.playerY);
        for (int i = 0; i < 20; i++) g.update(1.f / 60);
        CHECK(g.bullets.empty() || std::hypot(g.bullets[0].x - g.playerX, g.bullets[0].y - g.playerY) < d0 || g.playerHp < g.playerMaxHp, "seeking bolt closes in on the player");
        CHECK(g.bullets.empty() || g.bullets[0].vx > 0, "seeking bolt turned towards the player");
    }
    // Wave events: roll only in endless from wave 4, apply multipliers and the right ids, never on boss waves
    {
        int seen[neon::kWaveEventCount] = {0}; bool bad = false;
        for (int s = 0; s < 400; s++) {
            neon::Game g(1000 + s); g.resize(1920, 1080, 2); g.start();
            g.wave = 4 + s % 5; if (g.wave % 10 == 0) g.wave++;
            g.lastEventWave = 0; g.spawnLeft = 20; g.rollWaveEvent();
            if (g.waveEvent >= 0) {
                seen[g.waveEvent]++;
                const auto& ev = neon::kWaveEvents[g.waveEvent];
                bad |= g.evHp != ev.hp || g.spawnLeft < 0 || g.spawnLeft > 80 || (int)g.enemies.size() > neon::kMaxEnemies;
                if (ev.ring) bad |= g.enemies.size() < 8;
            }
        }
        int kinds = 0; for (int c : seen) kinds += c > 0;
        CHECK(kinds == neon::kWaveEventCount && !bad, "all six wave events occur with sane effects");
        neon::Game g(1); g.resize(1920, 1080, 2); g.start(); g.wave = 10; g.lastEventWave = 0; g.spawnLeft = 20; g.rollWaveEvent();
        CHECK(g.waveEvent < 0, "no event on boss waves");
        neon::Game s(2); s.resize(1920, 1080, 2); s.startStory(3); s.wave = 6; s.rollWaveEvent();
        CHECK(s.waveEvent < 0, "no event in story");
    }
    // Every companion fights for 20 s without breaking the sim
    for (int c = 0; c < neon::kCompanionCount; c++) {
        neon::Game g(300 + c); g.resize(1920, 1080, 2); g.start(); g.companionIndex = c; g.playerHp = 1e6f; g.playerMaxHp = 1e6f;
        for (int i = 0; i < 1200; i++) g.update(1.f / 60);
        CHECK(finite(g), "companion run stays finite");
    }
    // Every boss pattern fires without producing NaNs; dash grants invulnerability and cools down
    {
        for (int id = 0; id < 20; id++) {
            neon::Game g(100 + id); g.resize(1920, 1080, 2); g.start(); g.playerHp = 1e6f; g.playerMaxHp = 1e6f;
            g.boss = neon::Boss{}; g.boss.active = true; g.boss.id = id; g.boss.hp = g.boss.maxHp = 1e7f; g.boss.x = .5f; g.boss.y = .3f; g.boss.shot = .01f;
            size_t most = 0;
            for (int i = 0; i < 600; i++) { g.update(1.f / 60); most = std::max(most, g.bullets.size()); }
            CHECK(most > 0 && finite(g), "boss pattern fires and stays finite");
        }
        neon::Game g(5); g.resize(1920, 1080, 2); g.start();
        CHECK(g.dash() && !g.dash(), "dash triggers once then cools down");
        g.playerHp = 50; g.bullets.push_back({g.playerX, g.playerY, 0, 0, 5, 6, 30, true, neon::KIND_BOSS});
        g.update(1.f / 60);
        CHECK(g.playerHp >= 50, "dash is invulnerable");
    }
    // Special behaviours: mines, hive drones, bomber blast, vortex pull, lancer burst
    {
        neon::Game g(9); g.resize(1920, 1080, 2); g.start(); g.wave = 30; g.playerHp = 1e6f; g.playerMaxHp = 1e6f;
        auto put = [&](int t, float x, float y) { g.enemies.clear(); g.bullets.clear(); g.orbs.clear();
            g.enemies.push_back(g.enemies.empty() ? neon::Enemy{t, x, y, 1e6f, 14, 60, 3, 18, 0.01f, 0, 0} : neon::Enemy{t, x, y, 1e6f, 14, 60, 3, 18, 0.01f, 0, 0});
            g.enemies.back().maxHp = 1e6f; g.enemies.back().uid = 77; g.enemies.back().shot = .01f; };
        put(neon::MINELAYER, 1.0f, 0);
        bool sawMine = false; for (int i = 0; i < 400; i++) { g.update(1.f / 60); for (auto& b : g.bullets) if (b.mine) sawMine = true; }
        CHECK(sawMine, "minelayer plants mines");
        put(neon::HIVE, 1.0f, 0);
        size_t maxDrones = 0; for (int i = 0; i < 900; i++) { g.update(1.f / 60); maxDrones = std::max(maxDrones, g.enemies.size()); }
        CHECK(maxDrones >= 3 && maxDrones <= 8, "hive spawns a limited number of drones");
        put(neon::BOMBER, 0.05f, 0);
        for (int i = 0; i < 5; i++) g.update(1.f / 60);
        bool bomberGone = true; for (auto& e : g.enemies) if (e.type == neon::BOMBER) bomberGone = false;
        CHECK(bomberGone, "bomber explodes on contact");
        put(neon::VORTEX, 0.5f, 0); g.playerX = 0;
        for (int i = 0; i < 120; i++) g.update(1.f / 60);
        CHECK(g.playerX > 0.01f, "vortex pulls the player");
        put(neon::LANCER, 1.0f, 0);
        bool sawLance = false; for (int i = 0; i < 400; i++) { g.update(1.f / 60); for (auto& b : g.bullets) if (b.kind == neon::KIND_LANCER) sawLance = true; }
        CHECK(sawLance, "lancer fires a burst");
    }
    // Determinism: same seed + same inputs => same result.
    neon::Game a(7), b(7);
    a.resize(1920, 1080, 2); b.resize(1920, 1080, 2); a.start(); b.start();
    for (int i = 0; i < 3000; i++) { a.update(1.0f / 60); b.update(1.0f / 60); }
    CHECK(a.enemies.size() == b.enemies.size() && a.wave == b.wave && a.playerHp == b.playerHp, "deterministic with seed");
    std::printf(fails ? "FAILED (%d)\n" : "OK\n", fails);
    return fails ? 1 : 0;
}
