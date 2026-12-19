// Game core: lifecycle, game modes/waves, cleanup and the main update loop.
// Other responsibilities live in units (moved verbatim, A1) that are #included at the end of this file:
//   Player.cpp  Enemies.cpp  Bosses.cpp  Companions.cpp  Weapons.cpp  Bullets.cpp  Orbs.cpp  Progression.cpp
#include "Game.h"

#include <algorithm>
#include <cmath>

#include "GameInternal.h"

namespace neon {

Game::Game(unsigned seed) : rng_(seed) {}

void Game::emit(EvType t, float x, float y, float r, float cr, float cg, float cb, int a, int flags) {
    if (events.size() < 512) events.push_back({t, x, y, r, cr, cg, cb, a, flags});
}

float Game::rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng_); }

void Game::resize(int w, int h, float d) {
    // The whole simulation and renderer work in dp (the original game's CSS px), so sprites and distances match the original
    // on every screen: real pixels are converted once here (and in touch()).
    pxPerDp = std::max(.5f, d);
    width = std::max(1, (int)std::lround(w / pxPerDp));
    height = std::max(1, (int)std::lround(h / pxPerDp));
    density = 1.0f;
}

void Game::touch(float x, float y, int action) {
    touchX = std::clamp(x / pxPerDp, 0.0f, (float)width);
    touchY = std::clamp(y / pxPerDp, 0.0f, (float)height);
    touchActive = action == 0 || action == 1;
    if (action == 0) { touchSX = touchX; touchSY = touchY; }
}

// Mirrors the CSS joystick-static layout of the original game (see controls.css).
JoystickGeometry Game::joystick() const {
    if (controlMode == 2) {  // joystick-dynamic: appears where the finger lands (kept fully on screen), 70 px travel (DYNAMIC_JOY_RADIUS)
        const float half = 70.0f * density;
        const float cx = std::clamp(touchSX, half + 4, std::max(half + 4, (float)width - half - 4));
        const float cy = std::clamp(touchSY, half + 4, std::max(half + 4, (float)height - half - 4));
        return {cx, cy, half * 2, 52.0f * density, half};
    }
    const float dpW = (float)width / density, dpH = (float)height / density;
    const bool portrait = dpW < dpH;
    float size, left, bottom, nub;
    if (portrait) {
        if (dpW <= 520.0f) { size = 140; left = 18; bottom = 24; nub = 52; }
        else { size = 128; left = 24; bottom = 30; nub = 52; }
    } else if (dpH < 400.0f) { size = 92; left = 12; bottom = 12; nub = 38; }
    else if (dpW >= 900.0f) { size = 140; left = 30; bottom = 30; nub = 58; }
    else { size = 110; left = 16; bottom = 16; nub = 46; }
    size *= density * uiScale; left *= density; bottom *= density; nub *= density * uiScale;
    const float cx = joyRight ? (float)width - left - size * .5f : left + size * .5f;  // joyPos: right mirrors the stick
    return {cx, (float)height - bottom - size * .5f, size, nub, (size - nub) * .5f};
}

void Game::startStory(int level, int ng) {
    level = std::clamp(level, 1, 200);
    start(); headStartQueue_ = false;  // head start (free level-ups) is for plain endless runs only
    ngPlus = std::max(0, ng);
    storyLevel = level; storyWon = false; storyStars = 0;
    wave = level;
    const float l = (float)(level - 1), chapter = (float)((level + 9) / 10);
    storyHpMul = 1 + l * .15f + std::pow(l, 1.5f) * .01f;
    storyDmgMul = 1 + l * .08f + std::pow(l, 1.3f) * .005f;
    storySpeedMul = 1 + l * .008f;
    const bool bossLevel = level % 10 == 0, elite = level % 10 == 9;
    storyEliteMul = elite ? 1.5f : 1.0f;
    if (ngPlus > 0) { storyHpMul *= 2.0f; storyDmgMul *= 1.5f; storySpeedMul *= 1.15f; }  // getNGPlusMultipliers: fixed for any NG+ level
    spawnTimer_ = .5f;
    if (storyCarry.valid) {  // playerCreateFromPersistent
        const StoryCarry& c = storyCarry;
        this->level = c.level; xp = c.xp; xpNext = c.xpNext; pendingLevels_ = c.pending;
        playerMaxHp = c.maxHp + rb[RB_MAXHP]; playerHp = playerMaxHp;
        for (int i = 0; i < kUpgradeCount; i++) { upLevel[i] = c.upLevel[i]; upBonus[i] = c.upBonus[i]; }
        nukeCharge = c.nukeCharge; nukeReady = c.nukeReady;
        if (pendingLevels_ > 0) openLevelUp();  // storyProcessPendingUpgrade
    }
    emit(EvType::WaveStart, playerX, playerY, 0, 1, 1, 1, level);
    if (bossLevel) {
        spawnLeft = 0;
        spawnStoryBoss(level);  // storySpawnBoss + storyBossUpdate (StoryBosses.cpp)
        storyDmgMul = 1;  // boss damage comes from its own table
    } else {
        const int base = 12 + ((int)chapter - 1) * 2;
        spawnLeft = elite ? (int)(base * .7f) : base;
    }
}

void Game::startDaily(unsigned seed) {
    rng_.seed(seed);
    start(); headStartQueue_ = false;  // head start (free level-ups) is for plain endless runs only
    dailyMutator = (int)(seed % 5);
    switch (dailyMutator) {
        case 0: playerMaxHp = playerHp = 50; for (int i = 0; i < 3; i++) upLevel[UP_CALIBER]++; break;   // glass cannon
        case 1: spawnRateMul = 1.7f; break;                                                         // swarm
        case 2: storyHpMul = 1.5f; storyDmgMul = 1.3f; break;                                       // armored
        case 3: storySpeedMul = 1.3f; break;                                                        // fast
        default: rb[RB_REGEN] += 1.0f; playerMaxHp = playerHp = 70; break;                          // frail but regenerating
    }
}

void Game::finishStory() {
    storyWon = true;
    // storyLevelComplete: orbs left on the field turn into XP (level-ups become upgrades offered at the start of the next level)
    float orbXp = 0;
    for (const Orb& o : orbs) orbXp += o.v;
    orbs.clear();
    if (orbXp > 0) {
        if (ngPlus > 0) orbXp *= 1.5f;  // storyLevelComplete: ngMult.xp
        xp += orbXp * (1.0f + rb[RB_XP]) * (1.0f + .3f * eff(UP_XPBOOST)) * (1.0f + .08f * eff(UP_BRAINCHIP));
        while (xp >= xpNext) {
            xp -= xpNext;
            xpNext = level < base::XP_LINEAR_AFTER ? std::floor(xpNext * base::XP_MULT) : xpNext + base::XP_LINEAR_STEP;
            level++; pendingLevels_++;
        }
    }
    // storyPersistentSync (maxHp without the relic bonus, which is re-applied by the relics themselves)
    StoryCarry& c = storyCarry;
    c.valid = true; c.level = level; c.xp = xp; c.xpNext = xpNext; c.pending = pendingLevels_;
    c.maxHp = std::max(1.0f, playerMaxHp - rb[RB_MAXHP]);
    for (int i = 0; i < kUpgradeCount; i++) { c.upLevel[i] = upLevel[i]; c.upBonus[i] = upBonus[i]; }
    c.nukeCharge = nukeCharge; c.nukeReady = nukeReady;
    const float ratio = playerHp / std::max(1.0f, playerMaxHp);
    storyStars = ratio >= .85f ? 3 : (ratio >= .5f ? 2 : 1);
    emit(EvType::LevelUp, playerX, playerY, 24, .4f, 1.0f, .6f, storyLevel);
}

void Game::rollWaveEvent() {  // endless only: 35% chance from wave 4, never on boss waves or two waves in a row
    evHp = evSpeed = evDmg = evVal = evGap = 1; waveEvent = -1;
    if (storyLevel > 0 || dailyMutator >= 0 || wave < 4 || wave % 10 == 0 || wave - lastEventWave < 2 || rnd(0, 1) >= .35f) return;
    waveEvent = std::min(kWaveEventCount - 1, (int)rnd(0, (float)kWaveEventCount));
    const WaveEventDef& ev = kWaveEvents[waveEvent];
    lastEventWave = wave;
    evHp = ev.hp; evSpeed = ev.speed; evDmg = ev.dmg; evVal = ev.val; evGap = ev.gap;
    spawnLeft = std::max(1, std::min(80, (int)std::lround(spawnLeft * ev.count)));
    emit(EvType::Heal, playerX, playerY, 160, ev.cr, ev.cg, ev.cb);
    if (ev.supply) {  // supply drop: a heal pickup and some XP near the player
        pickups.push_back({PK_HEAL, playerX + 60 * 2.0f / height, playerY - 40 * 2.0f / height, 14.0f, 0});
        for (int j = 0; j < 5; j++) { const float a = rnd(0, 2 * kPi), r = rnd(70, 150) * 2.0f / height; orbs.push_back({playerX + std::cos(a) * r, playerY + std::sin(a) * r, 12, 0}); }
    }
    if (ev.ring > 0) {  // surround: a ring of chasers around the player
        const float rad = (std::max(width, height) * .62f + 80) * 2.0f / height;
        const int n = std::min(ev.ring, std::max(0, kMaxEnemies - (int)enemies.size()));
        for (int i = 0; i < n; i++) { const float a = 2 * kPi / n * i; enemies.push_back(makeEnemy(CHASER, playerX + std::cos(a) * rad, playerY + std::sin(a) * rad)); }
        spawnLeft = std::max(0, spawnLeft - n);
    }
}

void Game::beginWave() {
    spawnLeft = (wave % 10 == 0) ? 0 : std::min(8 + wave * 2, 80);
    spawnTimer_ = .2f;
    rollWaveEvent();
    hazardsOnWave(wave);
    extrasOnWave();
    emit(EvType::WaveStart, playerX, playerY, 0, 1, 1, 1, wave);
    if (wave % 5 == 0) playerHp = playerMaxHp;
    if (wave % 10 == 0) spawnBoss();  // Bosses.cpp: bossSpawn (endless order, hp scaling, entrance, guards)
    if (saveable()) runSaveSeq++;  // endlessStartWave -> saveGame
}

void Game::start() {
    if (chal.active) challengeEnd();
    synCombos = 0; for (int& f : synFired) f = 0; synHits_ = synHits2_ = 0; synHeal_ = 0; for (int& c : synCount) c = 0;
    relicsEndRun();
    resetSkinAbility();
    ai = AiState{};  // enemyAI.js reader/brain restart with the run
    theme = WaveThemeState{};
    wave = 1;
    waveEvent = -1; lastEventWave = 0; eventsCleared = 0; runTime = 0; evHp = evSpeed = evDmg = evVal = evGap = 1;
    ngPlus = 0; dailyMutator = -1; spawnRateMul = 1;
    storyLevel = 0; storyWon = false; storyStars = 0; storyHpMul = storyDmgMul = storySpeedMul = storyEliteMul = 1;
    level = 1; xp = 0; xpNext = base::XP_BASE; playerMaxHp = baseHp() + rb[RB_MAXHP] + skinBonus().maxHp;
    if (const int hs = (int)metaEff(M_HEADSTART); hs > 0) { level = 1 + hs; xpNext = std::floor(base::XP_BASE * std::pow(1.15f, (float)hs)); }  // metaApplyToPlayer: headStart (JS uses 1.15 here)
    headStartQueue_ = metaLvl[M_HEADSTART] > 0;
    for (int& l : upLevel) l = 0;
    for (float& b : upBonus) b = 0;
    recentUp_.clear();
    rerollUsed_ = rerollAdUsed_ = rerollLuckUsed_ = false;
    streakN = 0; streakT = 0; bladeAngle = 0; bladeStartWave = 1; omCd = 20; omActive = 0;
    levelUpPending = false; choiceCount = 0; pendingLevels_ = 0;
    gameOver = false; endlessVictory = false; kills = 0; combo = Combo{};
    for (float& t : tempTimer) t = 0;
    orbs.clear(); pickups.clear(); tOverdrive = tShield = tMagnet = 0; sinceDrop = 0; shards = 0;
    playerX = playerY = 0;
    playerAngle = visAngle = turnVel = 0;  // player.js angle: 0 = facing right until a target or movement sets it
    playerHp = playerMaxHp;  // a new run starts at full health, bonuses included
    hitTimer = 0;
    nukeCharge = 0; nukeReady = 0;
    dashCd = dashT = dashGrace = invuln = 0;
    enemies.clear(); allies.clear();
    bullets.clear();
    bullets.reserve(1024);  // object pool: slots are reused without reallocating during play
    boss = Boss{};
    fireTimer_ = 0;
    secondaryIndex_ = -1; secondaryCharges_ = 0; secondaryCurrent_ = exhausted_ = weaponForcePick_ = false; chargeTimer_ = 0;
    weaponPending = false; weaponChoiceCount = 0;
    companionTimer_ = .6f; compSpawnT = .8f; skFx.clear(); wpArcs.clear(); compPlaced = false; compMaxHp = 0; compDeadT = compSinceHit = compTouchCd = compHitFlash = 0;
    run = RunStats{}; waveHurt_ = false;
    compCharge_ = compSkCd_ = compOc_ = compFren_ = compRage_ = compRegen_ = compDome_ = compSurge_ = 0; compUses_ = 0; compStrikes_.clear();
    extrasReset(); hazardsReset(); firePatches.clear(); blackHoles.clear(); shocks.clear();
    companionAngle = 0;
    // owner: the shop's nukeStart upgrade no longer pre-loads charges: it raises the number of nukes that can be stored (nukeMaxReady)
    beginWave();
}

bool Game::revive() {
    if (!gameOver || storyWon || chal.done || (chal.active && chal.failReason == "no_damage_breach")) return false;
    gameOver = false;
    chal.failed = false; chal.failReason.clear();
    playerHp = playerMaxHp;
    invuln = 3.0f;
    const float rad = 450 * 2.0f / height;
    for (auto& e : enemies) if (e.hp > 0 && std::hypot(e.x - playerX, e.y - playerY) < rad) e.hp = 0;
    bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const Bullet& b) { return b.enemy; }), bullets.end());
    emit(EvType::Explosion, playerX, playerY, 450, .3f, 1.0f, .72f, 0, EV_SILENT);
    playCue(CUE_NUKE_FIRE);
    return true;
}

void Game::cleanup() {
    std::vector<Enemy> splitChildren;
    for (auto it = enemies.begin(); it != enemies.end();) {
        if (it->hp <= 0) {
            emit(EvType::EnemyKill, it->x, it->y, it->r, kEnemyDefs[it->type].cr, kEnemyDefs[it->type].cg, kEnemyDefs[it->type].cb, it->type);
            if (extraEvent == XE_GOLD) it->val = (it->val >= 0 ? it->val : kEnemyDefs[it->type].val) * 2;
            if (it->golden || it->goldConv) goldenReward(*it);
            dropOrbs(*it);
            maybeDrop(*it);
            onEnemyKilled(*it);
            relicDropFromEnemy(it->type);
            skinOnKill(&*it);
            kills++;
            shards += (it->type == ELITE ? .25f : .05f) * shardKillMul();  // enemy.js: metaAddShards(base * totalMult)
            challengeOnKill(it->type, false);
            if (secondaryActive()) { run.weaponKills[secondaryIndex_]++; run.weaponsUsed |= 1u << secondaryIndex_; }  // enemy_kill: attributed to the equipped weapon
            if (nukeUnlocked() && !it->byNuke && nukeReady < nukeMaxReady()) {  // owner: a nuke kill never charges the next nuke
                nukeCharge += 6.0f * (1.0f + .25f * upLevel[UP_NUKE_RATE]) * (1.0f + rb[RB_NUKERATE]) * (1.0f + metaEff(M_LOOTNUKE));
                while (nukeCharge >= 100 && nukeReady < nukeMaxReady()) { nukeCharge -= 100; nukeReady++; playCue(CUE_NUKE_READY); }
                if (nukeReady >= nukeMaxReady()) nukeCharge = 0;
            }
            if (upLevel[UP_STREAK] > 0) { streakN = std::min(10, streakN + 1); streakT = 3; }
            if (upLevel[UP_LIFESTEAL] > 0) playerHp = std::min(playerMaxHp, playerHp + (float)upLevel[UP_LIFESTEAL]);
            if (it->type == SHIFTER && it->r > 8) storyEnemySplit(*it, splitChildren);  // storyEnemyDeath
            else if (behaviorOf(it->type) == SPLITTER && it->type != SHIFTER) {
                for (int n = 0, cnt = 3; n < cnt && (int)(enemies.size() + splitChildren.size()) < kMaxEnemies; n++) {
                    Enemy child = *it;
                    child.type = SWARM;
                    child.r = 7;
                    child.hp = 18 + wave * 3;
                    child.speed = 105 + std::min(wave, 40) * 2;
                    child.x += rnd(-40, 40) * 2.0f / height;
                    child.y += rnd(-40, 40) * 2.0f / height;
                    child.touchCd = 0;
                    child.uid = nextUid_++;
                    child.maxHp = child.hp;
                    splitChildren.push_back(child);
                }
            }
            it = enemies.erase(it);
        } else {
            ++it;
        }
    }
    enemies.insert(enemies.end(), splitChildren.begin(), splitChildren.end());
    bullets.erase(std::remove_if(bullets.begin(), bullets.end(),
                                 [this](const Bullet& b) { return b.life <= 0 || std::abs(b.x - playerX) > 2.5f || std::abs(b.y - playerY) > 2; }),
                  bullets.end());
    if (boss.active && boss.hp <= 0) {
        run.bossKills++;
        shards += 2.5f * shardKillMul();
        challengeOnKill(-1, true);
        emit(EvType::BossKill, boss.x, boss.y, boss.r, 1.0f, .3f, .55f);
        pickups.push_back({PK_HEAL, boss.x - 24 * 2.0f / height, boss.y, 14.0f, 0});
        pickups.push_back({(int)rnd(0, kPickupKinds - .01f), boss.x + 24 * 2.0f / height, boss.y, 14.0f, 0});
        for (int i = 0; i < 15 && orbs.size() < 600; i++) {
            float v = 50.0f * (1.0f + metaEff(M_LOOTXP)); int kind = 0;
            if (metaEff(M_LOOTRARE) > 0 && rnd(0, 1) < metaEff(M_LOOTRARE)) { v *= 5; kind = 1; }
            orbs.push_back({boss.x + rnd(-40, 40) * 2.0f / height, boss.y + rnd(-40, 40) * 2.0f / height, v, kind});
        }
        if (metaEff(M_LOOTHEAL) > 0) orbs.push_back({boss.x + rnd(-20, 20) * 2.0f / height, boss.y + rnd(-20, 20) * 2.0f / height, 0, 2});  // boss always drops a heart
        skinOnKill(nullptr);
        boss.active = false;
        offerRelicChoice();  // relicsTryDropFromEnemy: bossDropChance 1.0
        bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const Bullet& b) { return b.enemy; }), bullets.end());
    }
    if (playerHp <= 0) {
        if (chal.active && !chal.done) { chal.failed = true; chal.failReason = "death"; }
        gameOver = true;
        emit(EvType::PlayerDeath, playerX, playerY, 16, .08f, .88f, 1.0f);
        return;
    }
    if (spawnLeft <= 0 && enemies.empty() && !boss.active && storyLevel > 0) { finishStory(); return; }
    if (spawnLeft <= 0 && enemies.empty() && !boss.active && !chal.active) {
        if (waveEvent >= 0) {  // event cleared: small XP reward scaled with the risk
            const int id = waveEvent, n = (id == 1 || id == 3 || id == 0) ? 6 : 3;
            for (int i = 0; i < n; i++) { const float a = rnd(0, 2 * kPi), r = rnd(50, 120) * 2.0f / height; orbs.push_back({playerX + std::cos(a) * r, playerY + std::sin(a) * r, 12, 0}); }
            waveEvent = -1; eventsCleared++;
        }
        if (!waveHurt_) run.noDamageWaves++;  // wave_complete without taking damage
        waveHurt_ = false;
        wave++;
        if (storyLevel == 0 && wave > kEndlessMaxWave) {  // endlessVictory: clearing the last wave ends the run as a win
            wave = kEndlessMaxWave; endlessVictory = true; gameOver = true;
            emit(EvType::LevelUp, playerX, playerY, 24, .4f, 1.0f, .6f, wave);
            return;
        }
        if (storyLevel == 0 && wave % kRelicMilestoneEvery == 0) offerRelicChoice();  // endlessStartWave: milestone drop
        if (storyLevel == 0) shards += .5f * metaShardMul();  // endlessStartWave: metaAddShards(0.5 * mult)
        beginWave();
    }
}

void Game::update(float dt) {
    if (headStartQueue_ && !gameOver && !storyWon) {  // endlessApplyHeadStart / ProcessHeadStartQueue: weapon pick first (level >= 5), then one free level-up per level
        headStartQueue_ = false;
        pendingLevels_ = (int)metaEff(M_HEADSTART);
        if (level >= 5) { openWeaponOffer(); if (!weaponPending && pendingLevels_ > 0) openLevelUp(); }
        else if (pendingLevels_ > 0) openLevelUp();
    }
    if (levelUpPending || relicPending || weaponPending || gameOver || storyWon) return;  // paused: picking an upgrade or relic / run finished / level cleared
    if (relicOfferT_ > 0 && (relicOfferT_ -= dt) <= 0) { relicPending = true; return; }  // relicsOfferChoice: 600 ms later
    dt = std::clamp(dt, 0.0f, .05f);
    runTime += dt;
    synBudget_ = kSynPerFrame;
    if (synHeal_ > 0) synHeal_ -= dt;
    if (synergyOn && (synT_ -= dt) <= 0) { synT_ = .5f; synergyRefresh(); }
    if (combo.n > 0) { combo.t -= dt; if (combo.t <= 0) { combo.n = 0; combo.t = 0; } }
    const float hpBefore = playerHp;
    if (dashCd > 0 && dashCd <= dt) emit(EvType::Cue, playerX, playerY, 0, 1, 1, 1, CUE_DASH_READY);
    dashCd = std::max(0.0f, dashCd - dt);
    invuln = std::max(0.0f, invuln - dt);
    const float aspect = (float)width / height;
    updatePlayer(dt, aspect);

    updateChallenge(dt);
    spawnTimer_ -= dt;
    if (spawnLeft > 0 && spawnTimer_ <= 0 && (int)enemies.size() < (storyLevel > 0 ? 30 : kMaxEnemies)) {
        spawnEnemy();
        spawnLeft--;
        // storyUpdate: gap max(0.25, 0.7 - chapter * 0.02) and a cap of 30 live enemies (endless: kMaxEnemies, wave-based gap)
        spawnTimer_ = storyLevel > 0 ? std::max(.25f, .7f - (float)((storyLevel + 9) / 10) * .02f) : std::max(.1f, .6f - wave * .008f) * evGap / spawnRateMul * (themesOn() && theme.active && theme.hasCur ? theme.cur.gap : 1.0f);
    }

    updatePlayerWeapons(dt, aspect);
    updateBoss(dt);
    updateEnemies(dt);
    updateBullets(dt);
    updateExtraMeteors(dt);
    updateHazards(dt);
    updateGolden(dt);
    updateAreas(dt);
    if (bullets.size() > 1400) {  // hard cap: drop the oldest hostile bullets first (keeps frame time bounded in bullet hells)
        size_t drop = bullets.size() - 1400;
        std::vector<Bullet> kept; kept.reserve(1400);
        for (auto& b : bullets) { if (drop > 0 && b.enemy) { drop--; continue; } kept.push_back(b); }
        bullets.swap(kept);
    }
    if (playerHp < hpBefore) waveHurt_ = true;
    if (chal.active && !chal.done && !chal.failed && chal.c.typeId == "no_damage" && playerHp < hpBefore) { chal.failed = true; chal.failReason = "no_damage_breach"; gameOver = true; }  // dailyChallengeOnPlayerDamage
    if (playerHp < hpBefore) {  // dash i-frames, then plating damage reduction
        const float red = (invuln > 0 || tShield > 0) ? 1.0f : std::min(.28f, .04f * eff(UP_PLATING));
        playerHp = hpBefore - (hpBefore - playerHp) * (1.0f - red);
    }
    streakT -= dt; if (streakT <= 0) streakN = 0;
    if (upLevel[UP_THORNS] > 0) {  // thorns: contact aura (the original applies it every frame; scaled by dt*60 to stay frame-rate independent)
        const float rad = (45.0f + 15.0f * upLevel[UP_THORNS]) * 2.0f / height, dmg = (2.0f + 2.0f * upLevel[UP_THORNS]) * dt * 60.0f;
        for (auto& e : enemies) if (e.hp > 0 && std::hypot(e.x - playerX, e.y - playerY) < rad) e.hp -= dmg;
    }
    if (rb[RB_REGEN] > 0) playerHp = std::min(playerMaxHp, playerHp + rb[RB_REGEN] * dt);
    if (playerHp < 0) playerHp = 0;  // overkill damage (meteors/areas) never leaves negative HP; death is detected at the next frame
    // (no recycling of far enemies: the original has none; they keep chasing from where they are — owner review #4)
    updateBlades(dt);
    updateOrbMagnetPulse(dt);
    updatePickups(dt);
    cleanup();
    updateOrbs(dt);
    for (int i = 0; i < kUpgradeCount; i++)  // temporary upgrades expire
        if ((kUpgrades[i].temp || i == UP_BLADES) && upLevel[i] > 0) {
            // blades last 3 waves in endless and 40 s in the other modes (perks.js BLADE_WAVES / BLADE_SECS)
            if (i == UP_BLADES && storyLevel == 0 && dailyMutator < 0) { if (wave >= bladeStartWave + 3) upLevel[i] = 0; continue; }
            tempTimer[i] -= dt;
            if (tempTimer[i] <= 0) upLevel[i] = 0;
        }
    if (upLevel[UP_REGEN] > 0) playerHp = std::min(playerMaxHp, playerHp + .8f * eff(UP_REGEN) * dt);
}


// Units (see list at the top). They are part of this translation unit until the build lists them separately.

// ---- render interpolation (main.js _interpCapture / _interpApply / _interpRestore) ----
namespace {
struct InterpSave { std::vector<std::pair<float, float>> e, b, o; float px, py, cx, cy; bool on = false; };
InterpSave g_is;
}
void Game::interpCapture() {
    opx = playerX; opy = playerY; ocx = compX; ocy = compY;
    for (auto& e : enemies) { e.ox = e.x; e.oy = e.y; }
    for (auto& b : bullets) { b.ox = b.x; b.oy = b.y; }
    for (auto& o : orbs) { o.ox = o.x; o.oy = o.y; }
}
void Game::interpApply(float a, float maxJump) {
    auto lp = [&](float& v, float prev) {
        if (std::isnan(prev) || std::fabs(v - prev) > maxJump) return;
        v = prev + (v - prev) * a;
    };
    g_is.px = playerX; g_is.py = playerY; g_is.cx = compX; g_is.cy = compY;
    lp(playerX, opx); lp(playerY, opy); lp(compX, ocx); lp(compY, ocy);
    g_is.e.clear(); g_is.b.clear(); g_is.o.clear();
    for (auto& e : enemies) { g_is.e.emplace_back(e.x, e.y); lp(e.x, e.ox); lp(e.y, e.oy); }
    for (auto& b : bullets) { g_is.b.emplace_back(b.x, b.y); lp(b.x, b.ox); lp(b.y, b.oy); }
    for (auto& o : orbs) { g_is.o.emplace_back(o.x, o.y); lp(o.x, o.ox); lp(o.y, o.oy); }
    g_is.on = true;
}
void Game::interpRestore() {
    if (!g_is.on) return;
    g_is.on = false;
    playerX = g_is.px; playerY = g_is.py; compX = g_is.cx; compY = g_is.cy;
    for (size_t i = 0; i < enemies.size() && i < g_is.e.size(); i++) { enemies[i].x = g_is.e[i].first; enemies[i].y = g_is.e[i].second; }
    for (size_t i = 0; i < bullets.size() && i < g_is.b.size(); i++) { bullets[i].x = g_is.b[i].first; bullets[i].y = g_is.b[i].second; }
    for (size_t i = 0; i < orbs.size() && i < g_is.o.size(); i++) { orbs[i].x = g_is.o[i].first; orbs[i].y = g_is.o[i].second; }
}
}  // namespace neon
