// Game simulation: no OpenGL, no Android. Compiles and runs on the host (see tests/).
// World units: x spans [-aspect, aspect], y spans [-1, 1] (y up). Pixel/"dp" constants from
// the original JS game are converted with `px * 2 / height`.
#pragma once
#include <cmath>
#include <string>

#include <random>
#include <vector>

#include "Challenges.h"
#include "Data.h"
#include "EnemyAI.h"
#include "BulletGrid.h"
#include "WaveThemes.h"
#include "WeaponUpgrades.h"

namespace neon {

// weaponProcs.js status on a target hit by a ship-skin pistol proc
struct WpStatus {
    float dotT = 0, dps = 0, tick = .5f, slowT = 0, base = 0, applied = 0;
    int color = 0;  // skin index that applied it (for visuals)
    bool active() const { return dotT > 0 || slowT > 0; }
};

struct Enemy {
    int type;
    float x, y, hp, r, speed, touch, bullet, shot, phase, touchCd;
    int uid = 0;
    float ox = NAN, oy = NAN;  // render interpolation: position before the last fixed step (main.js _interpCapture)
    float maxHp = 0, timer = 0;  // timer: heal / teleport / dash state timer
    int state = 0;               // dasher: 0 chase/1 wind-up/2 dash; lancer: 0 move/1 aim/2 fire
    int burst = 0;               // lancer shots left in the burst
    int owner = 0;               // uid of the hive that spawned this drone
    float bladeT = 0;            // blade hit cooldown
    float burn = 0;              // seconds of burning left (flame weapon)
    float frozen = 0;            // seconds frozen solid (freeze pickup)
    float freezeImm = 0;         // frost-ship proc: seconds before this enemy can be frozen again (no chain-lock)
    float slow = 0;              // seconds of frost slow left
    // boss elite guard (boss.js bossSpawnEliteGuards / bossGuardUpdate): orbits the boss, melee only
    bool guard = false, orbitActive = false;
    float orbitAngle = 0, orbitRadius = 0, orbitSpeed = 0;
    // tank cannon (tankCannon.js): tk 0 = moving, 1 = aiming, 2 = recovering; tkCd < 0 = not started yet
    int tk = 0;
    float tkCd = -1, tkT = 0, tkAng = 0, tkAim = 0;
    int guardIndex = 0;  // boss guard slot 0..9 (boss.js guardIndex)
    AiEnemy ai = AiEnemy();  // enemyAI.js director data
    float goldHead = 0;      // extras.js _gHead: flight direction the golden enemy faces (world y-up angle)
    bool golden = false;     // extras.js golden enemy (Extras.cpp)
    bool defect = false;     // owner 78: spectral ship charmed this enemy (moves to Game::allies at the next updateAllies)
    bool realAi = false;     // owner 78: the real enemy AI drove this ally this frame (updateAllies then skips its hover/shoot fallback)
    bool ally = false;       // owner 78: lives in Game::allies; goldLife = seconds left, goldVx/goldVy = last velocity (trail)
    float sndT = 0;          // owner: per-enemy sound timer (heavy steps)
    bool byNuke = false;     // owner: killed by a nuke blast: that kill does not charge the next nuke
    bool goldConv = false;   // owner 78: turned gold by the golden ship; fights normally (does not flee) and pays the golden reward when killed
    bool xDrop = false;      // titan hunt target: always drops a power-up
    float goldLife = 0, goldDir = 1, goldVx = 0, goldVy = 0;
    float ptCd = 0;          // story teleporter: seconds of "post-teleport" calm (storyEnemy.js _postTeleportCd)
    bool noAi = false;       // object that is not in enemyAI's kind tables in JS (e.g. 'shifter_mini' children)
    float val = -1;          // XP value override (< 0 = kEnemyDefs[type].val)
    WpStatus wp = WpStatus();
    float synCd = 0, synMark = 0;  // synergy reaction cooldown; marksman mark (seconds left)
    float burnT = 0, burnD = 0, burnTick = 0;  // companionApplyBurn: 3 s, tick every 0.5 s
};

// extras.js wave events (Game::extraEvent / extraBannerId); XE_GOLDEN / XE_LOOT are banners only
enum ExtraEventId : int { XE_FRENZY, XE_GOLD, XE_SUPPLY, XE_AMBUSH, XE_METEOR, XE_HUNT, XE_GOLDEN, XE_LOOT };

// Bullet::kind — drives visuals only (see Fx.h kWeaponFx).
enum BulletKind : int { KIND_PRIMARY = 0, KIND_COMPANION = 1, KIND_ENEMY = 2, KIND_BOSS = 3, KIND_MINE = 4, KIND_LANCER = 5, KIND_SHELL = 6 /* tank cannon shell */, KIND_WEAPON = 100 /* + weapon index */ };

struct Bullet {
    float x, y, vx, vy, life, r, damage;
    bool enemy;
    int kind = KIND_PRIMARY;
    bool crit = false;
    int pierce = 0, lastUid = -1;
    bool mine = false;           // stationary enemy mine
    float arm = 0;               // seconds before a mine becomes dangerous
    bool seek = false;           // sorcerer bolt: steers towards the player
    float homing = 0;            // boss homing shot (boss.js): turn rate factor, 0 = straight
    bool shell = false;          // tank cannon shell (tankCannon.js): blasts on impact/expiry
    float blast = 0;             // shell blast radius (px)
    int bounce = 0, bounceCount = 0; float bounceRange = 0;  // disc / infinity beam: redirect to the next enemy (bullet.js infinityBeam)
    std::vector<int> bounceHit;  // uids already bounced off
    int lockUid = -1;            // owner: homing bullets keep their target until it dies, then pick the next one
    float fireCd = 0;            // flame trail: seconds until the next fire patch (bullet.js leaveFire)
    bool aiMine = false;         // enemyAI.js zone mine (counted against its own cap)
    float exR = 0, exDmg = 0;    // mortar shell (companions.js explodeOnHit): blast radius px / damage on first hit or when it expires
    float pHoming = 0;           // companion bolts (firefly 0.4 / owl 0.6): na = cur + diff * pHoming * dt * 4 towards the nearest enemy
    float ox = NAN, oy = NAN;    // render interpolation (previous step position)
    float spiral = 0;            // rocket: corkscrew turn rate (rad/s) while flying
    float sAge = 0;              // rocket: seconds flown (the corkscrew offset is sin(14 t) * spiral / 14: zero at launch, zero mean)
    float burnD = 0;             // firefly (companions.js burnOnHit): burn damage per 0.5 s tick applied on hit, 0 = none
    int bStyle = 0;              // VISUAL ONLY: designed-boss bullet look = endless boss id + 1 (0 = shared red dot), see render/BossArt.cpp
};

struct Orb { float x, y, v; int kind; float ox = NAN, oy = NAN; };  // kind 0 = XP
// Ground power-ups dropped by enemies (original extras.js): timed (overdrive/shield/magnet), instant (nova/heal/freeze/bolt/coins), temp upgrades
enum PickupKind { PK_OVERDRIVE, PK_SHIELD, PK_MAGNET, PK_NOVA, PK_HEAL, PK_FREEZE, PK_BOLT, PK_COINS,
                  PK_PIERCE, PK_LIFESTEAL, PK_EXPLOSIVE, PK_HOMING, PK_REGEN, PK_XPMULT, kPickupKinds };
struct Pickup { int kind; float x, y, life, t; };

// Gameplay events consumed by Fx (particles, shake, audio later). Game never reads them back.
enum class EvType : unsigned char { Shot, EnemyHit, EnemyKill, PlayerHit, BossHit, BossKill, WaveStart, LevelUp, OrbPickup, Heal, Teleport, Explosion, PlayerDeath, Cue /* sound only: a = CueId */ };
// Cue sounds the original plays directly with sfx(name)
enum CueId : int { CUE_DASH, CUE_DASH_READY, CUE_EXTRA_EVENT /* flags = ExtraEventId */, CUE_COIN, CUE_SKIN_SHIELD, CUE_SKIN_BLOCK, CUE_SKIN_PHASE, CUE_SKIN_PULSE, CUE_COMP_HIT, CUE_COMP_DOWN, CUE_PROC /* flags = proc type: bleed, slow, poison, arc, pull, burn, stun = 1..7 */,
                   CUE_ENEMY_SHOOT, CUE_BOSS_SHOOT, CUE_BOSS_PHASE, CUE_NUKE_FIRE, CUE_NUKE_READY, CUE_METEOR_WARN, CUE_METEOR_FALL, CUE_METEOR_ALERT,
                   CUE_WEAPON_CHARGE, CUE_WEAPON_OUT, CUE_POWER,
                   CUE_COMP_SND /* flags = CompSndId (companionSfx.js) */, CUE_UNLOCK, CUE_MOVE /* owner: soft engine hum while the ship moves */, CUE_ENEMY_SPAWN /* enemy warps in */, CUE_BOSS_RUMBLE /* low pulse while a boss is alive */, CUE_HEARTBEAT /* low-HP warning pulse */,
                   CUE_TANK_AIM /* owner: tank starts to aim */, CUE_TANK_FIRE /* owner: tank cannon boom */, CUE_ENEMY_SNIPE /* owner: sniper rail shot */, CUE_ENEMY_DASH /* owner: dasher charges */,
                   CUE_ENEMY_STOMP /* owner: heavy enemy step */, CUE_ENEMY_BUZZ /* owner: swarm drone hum */, CUE_SYNERGY /* flags = reaction 1..6 */, kCueCount };
// companionSfx.js sounds: 0..11 = skill_<companion> (kCompanions order), then the action sounds
enum CompSndId : int { CS_SKILL0 = 0, CS_DRONE_SHOT = 12, CS_FIREFLY_SHOT, CS_WOLF_BITE, CS_BAT_SWOOP, CS_OWL_SHOT, CS_MORTAR_FIRE, CS_TESLA_ZAP, CS_FROST_NOVA, CS_PHOENIX_CALL, CS_MEDIC_HEAL, CS_AEGIS_BLOCK, CS_COMP_RETURN, kCompSndCount };
struct Event {
    EvType type;
    float x, y, r;     // position and radius (px)
    float cr, cg, cb;  // colour of the source
    int a;             // type specific (wave number, bullet kind, ...)
    int flags = 0;     // EvFlag bits
};
enum EvFlag : int { EV_BIG = 1, EV_CRIT = 2, EV_POWERUP = 4, EV_SILENT = 8 /* visuals only */ };  // multi-shot / critical hit / power-up (not an XP orb)

struct Boss {
    WpStatus wp;
    bool active = false;
    float x = 0, y = 0, hp = 0, maxHp = 0, r = 52, speed = 58, shot = 1.5f, spiral = 0, touchCd = 0;
    int phase = 1, id = 0;
    int burstLeft = 0;
    float frozen = 0;
    float burstT = 0;
    // --- part C: boss.js state machine (Bosses.cpp). All times in seconds, positions in world units.
    bool ready = false, chargeActive = false;
    int pat = 0, strafeDir = 1, rank = 1;
    float phaseFlash = 0, entrance = 0, telegraph = 0, specialT = 4, chargeT = 0, chargeX = 0, chargeY = 0;
    float strafeT = 0, postTeleport = 0, attackMotion = 0, aggression = 1, angle = 0, clock = 0;
    float touchDmg = 7, bulletDmg = 12, prevPX = 0, prevPY = 0, pvx = 0, pvy = 0;  // pv: player velocity (world/s)
    bool story = false;   // chapter boss of story mode (storyBoss.js, StoryBosses.cpp); id = index into kStoryBosses
    float teleT = 0;      // story 'teleport' pattern timer
    struct Delayed { float t = 0; int kind = 0; float a = 0, b = 0; int n = 0; };   // JS setTimeout replacement
    std::vector<Delayed> delayed;
};

struct JoystickGeometry {
    float cx, cy, size, nub, maxTravel;  // pixels, origin top-left
};

class Game {
public:
    explicit Game(unsigned seed = std::random_device{}());

    void start();                                   // reset run + begin wave 1
    void resize(int width, int height, float density);
    void touch(float x, float y, int action);       // action: 0 down, 1 move, 2 up
    // input.js control modes: 0 joystick-static, 1 direct-touch, 2 joystick-dynamic; joyRight mirrors the static stick; sens = directSensitivity (0.5..5)
    void moveInput(float& dx, float& dy) const;  // inputGetMovement: stick / direct-touch vector (y up), length <= 1 before the cap
    int controlMode = 0; bool joyRight = false; float directSens = 1.0f;
    float uiScale = 1.0f;  // settings "buttonsSize" (60..150 %): scales the joystick like hudCustomizer applies it to the control buttons
    void setUiScale(float k) { uiScale = std::clamp(k, .6f, 1.5f); }
    float touchSX = 0, touchSY = 0;                 // where the current touch started (dp); the dynamic stick is centred there
    int fireMode = 0; bool manualFireHeld = false;  // state.weaponFireMode (0 auto, 1 manual, 2 hybrid) / state.manualFireHeld
    void setControls(int mode, bool right, float sens) { controlMode = std::clamp(mode, 0, 2); joyRight = right; directSens = std::clamp(sens, 0.5f, 5.0f); touchActive = false; }
    void update(float dt);
    bool dash();  // dash button (Dash.cpp): short burst without damage, 10 s cooldown
    bool dashAuto = false;             // setting: dodge automatically (not reset by start())
    float dashGrace = 0;
    void updateDash(float dt);
    bool dashTrigger(bool threat, float tx, float ty);
    bool dashMoveDir(float& x, float& y) const;
    bool dashNearest(float& x, float& y) const;
    bool dashFindThreat(float& x, float& y) const;
    void dashPickDir(bool threat, float tx, float ty, float& x, float& y);
    void dashSmartDir(bool threat, float tx, float ty, float& x, float& y);
    // perks (ported from the original perks.js)
    int streakN = 0; float streakT = 0, bladeAngle = 0;
    int bladeCount() const { return upLevel[UP_BLADES] > 0 ? std::min(3, upLevel[UP_BLADES]) : 0; }
    void bladePos(int i, float& x, float& y) const;
    int bladeStartWave = 1;            // endless: blades fade 3 waves after they were picked (perks.js BLADE_WAVES)
    float omCd = 20, omActive = 0;     // orbmagnet lv5 pull pulse: cooldown to next pulse / seconds of pull left
    void updateOrbMagnetPulse(float dt);
    float dashCd = 0, dashT = 0, invuln = 0;
    float bossRumbleT = 0, heartT = 0;
    float moveHumT = 0;  // owner: engine-hum timer (sound only)
    float dashDx = 0, dashDy = 1, moveDx = 0, moveDy = 1;

    JoystickGeometry joystick() const;
    float shipAngle() const { return visAngle; }  // p._visAngle (world frame, y up) for the renderer

    // --- progression ---
    float damageMul() const;
    float speedMul() const;
    float fireInterval() const;
    float magnetRadius() const;  // px
    float critChance() const;
    float critMul() const;
    int multiShot() const { return upLevel[UP_MULTISHOT] + (int)rb[RB_MULTI]; }
    float bulletSizeMul() const { return 1.0f + base::BULLET_SIZE_STEP * eff(UP_GIANT); }
    void bossAttack();        // boss.js bossExecuteAttack
    void updateBlades(float dt);
    std::vector<Pickup> pickups;
    float tOverdrive = 0, tShield = 0, tMagnet = 0;
    int sinceDrop = 0;
    float shards = 0;  // coins pickup total (meta currency, read by the shop)
    void maybeDrop(const Enemy& e);
    void updateExpansionEnemy(Enemy& e, float dt, float distPx, float angle);  // expansion.js enemies
    void onEnemyKilled(const Enemy& e);  // C: per-type death effects (Enemies.cpp)
    void updatePickups(float dt);
    void applyPickup(int kind);
    // Nuke (original: unlocks at level 10, +6 charge per kill, 100 charge = 1 ready, max 3 ready)
    float nukeCharge = 0; int nukeReady = 0;
    float swarmBuzzCd_ = 0;  // owner: one swarm hum at a time
    bool nukeUnlocked() const { return level >= 10; }
    int nukeMaxReady() const { return 1 + (int)metaEff(M_NUKESTART) + upLevel[UP_NUKE_CHARGES]; }  // owner: 1 nuke at level 10; shop nukeStart lv1/2/3 -> 2/3/4 stored
    bool nuke();
    // Story mode (js/modes/story.js + core/storyConfig.js): 200 levels, 20 chapters, boss every 10th, elite every 10th-1.
    int storyLevel = 0;            // 0 = endless
    bool storyWon = false;
    int storyStars = 0;            // 1..3 from remaining HP (>=0 / .5 / .85)
    // storyPersistent (story.js storyPersistentSync / playerCreateFromPersistent): the player carried from one story level to the next.
    // Written when a level is won; a failed level leaves it untouched; endless runs never read it. In-memory only (disk save: D7).
    struct StoryCarry {
        bool valid = false;
        int level = 1, pending = 0, upLevel[kUpgradeCount] = {};
        float xp = 0, xpNext = base::XP_BASE, maxHp = base::HP, nukeCharge = 0, upBonus[kUpgradeCount] = {};
        int nukeReady = 0;
    } storyCarry;
    void resetStoryCarry() { storyCarry = StoryCarry{}; }
    float storyHpMul = 1, storyDmgMul = 1, storySpeedMul = 1, storyEliteMul = 1;
    void startStory(int level, int ngPlus = 0);   // ngPlus: 0 normal, 1+ = harder replay (HP x2, damage x1.5, speed x1.15, XP x1.5 (fixed, not per cycle))
    int ngPlus = 0;
    // Daily challenge: same seed = same mutator and spawn pattern for everyone that day
    // Random wave events (waveEvents.js): -1 none, else index into kWaveEvents; multipliers apply to enemies spawned this wave
    int waveEvent = -1, lastEventWave = 0;
    float runTime = 0;      // seconds of unpaused play this run (runSummary.js RS.sec)
    int eventsCleared = 0;  // waveEventsOnClear count this run (the app shows the 'we_cleared' banner when it grows)
    float evHp = 1, evSpeed = 1, evDmg = 1, evVal = 1, evGap = 1;
    int dailyMutator = -1;  // -1 none; 0 glass cannon, 1 swarm, 2 armored, 3 fast, 4 frail healing
    float spawnRateMul = 1;
    // difficulty.js: normal / hard / nightmare scale the enemies spawned in endless runs (hp x1/1.35/1.8, speed x1/1.07/1.14,
    // damage x1/1.2/1.45). Story mode and the daily challenge run on their own scaling and ignore it. Kept across restarts.
    int difficulty = 0;
    float diffHp = 1, diffSpeed = 1, diffDmg = 1;
    void setDifficulty(int d) {
        static const float kT[3][3] = {{1.0f, 1.0f, 1.0f}, {1.35f, 1.07f, 1.2f}, {1.8f, 1.14f, 1.45f}};
        difficulty = d < 0 ? 0 : (d > 2 ? 2 : d);
        diffHp = kT[difficulty][0]; diffSpeed = kT[difficulty][1]; diffDmg = kT[difficulty][2];
    }
    void startDaily(unsigned seed);
    // Daily challenge run (systems/dailyChallenge.js): own spawner + goals; ChallengeRun.cpp
    struct ChallengeRun {
        bool active = false, done = false, failed = false;
        Challenge c;
        std::string failReason;
        float timeSurvived = 0, spawnTimer = .4f, bossTimer = 2.5f, roundDelay = 0, shardsEarned = 0, chaosTimer = 10, xpAdded = 0, shardAdded = 0;
        int kills = 0, bossKills = 0, bossSpawned = 0, currentRound = 1, roundsCompleted = 0, noDamageRounds = 0, enemiesThisRound = 0, maxEnemiesThisRound = 0;
        bool roundActive = false;
    } chal;
    void startChallenge(const Challenge& c, unsigned seed);
    void updateChallenge(float dt);
    void challengeOnKill(int enemyType, bool isBoss);
    // revivePlayerWithExplosion (gameover.js): full HP, 3 s invulnerability, enemies within 450 px die, hostile bullets cleared. False when not dead / run already won.
    bool revive();
    void challengeEnd();                       // undoes the relic-bonus changes of the modifiers
    double challengeProgress(const ChallengeGoal& g) const;
    void finishStory();
    // meta.js permanent shop upgrades (levels in MetaData.kt order). Effects are read live, like metaGet* in the original.
    enum MetaId { M_VITALITY, M_PRECISION, M_AGILITY, M_WISDOM, M_MAGNET, M_HEADSTART, M_NUKESTART, M_DROPLUCK, M_EXTRALIFE, M_LOOTXP, M_LOOTSHARD,
                  M_LOOTHEAL, M_LOOTRARE, M_LOOTNUKE, M_RANGE, M_BULLETSPEED, M_FIRERATE, M_CRIT, M_ARMOR, kMetaCount };
    int metaLvl[kMetaCount] = {};
    void setMeta(const int* levels, int n);
    float metaEff(int id) const;       // META_UPGRADES[id].effect(level) with the caps of metaGet*
    float metaPlayer(int id) const { return metaEff(id); }  // story too: its carried stats = default player + delta of every purchase (metaApplyDeltaToStory)
    float metaShardMul() const { return 1.0f + metaEff(M_LOOTSHARD); }  // metaGetShardMultiplier
    float shardKillMul() const;        // meta x relic x skin (midas) x NG+ x difficulty
    float baseHp() const { return std::min(base::HP_CAP, base::HP + metaEff(M_VITALITY)); }  // metaApplyToPlayer: vitality
    bool headStartQueue_ = false;      // endlessApplyHeadStart: free level-ups right after a plain endless start
    // save.js saveGame/loadGame (endless only): a snapshot of the player taken at the start of every wave; Kotlin keeps the text.
    int runSaveSeq = 0;               // grows each time a wave starts in a plain endless run (the app persists saveRun() when it changes)
    // hud.js _hudEnemyCounter: enemies left in the wave (still to spawn + alive, golden excluded) / the largest value seen this wave.
    // left < 0 = hidden (challenge run, or nothing to show). Call at most every frame; the total resets when the wave / level changes.
    void enemyCounter(int& left, int& total) {
        if (chal.active || gameOver) { left = -1; total = 0; return; }
        const long key = storyLevel > 0 ? 1000000L + storyLevel * 10L + ngPlus : (long)wave * 10;
        int alive = 0; for (const Enemy& e : enemies) if (e.hp > 0 && !e.golden) alive++;
        const int l = std::max(0, spawnLeft) + alive;
        if (key != ecKey_) { ecKey_ = key; ecTotal_ = 0; }
        ecTotal_ = std::max(ecTotal_, l);
        left = (l == 0 && ecTotal_ == 0) ? -1 : l; total = ecTotal_;
    }
    long ecKey_ = -1; int ecTotal_ = 0;
    // vfx.js combo: +1 per kill, 2.6 s window, halved when the player is hit (<3 resets); milestones give XP and a pop-up (HUD: x N + bar)
    struct Combo { int n = 0, best = 0; float t = 0; int popSeq = 0, popN = 0, popBonus = 0; static constexpr float kMax = 2.6f; } combo;
    void comboKill();
    void comboHit() { if (combo.n > 0) { combo.n /= 2; if (combo.n < 3) { combo.n = 0; combo.t = 0; } } }
    bool saveable() const { return storyLevel == 0 && !chal.active && dailyMutator < 0 && !gameOver && playerHp > 0; }
    std::string saveRun() const;
    bool loadRun(const std::string& text);  // false (state untouched) when the text is invalid
    void restart() { if (storyLevel > 0) startStory(storyLevel, ngPlus); else start(); }
    // Relics: indices into kRelics. Bonuses persist across restarts until changed.
    float rb[kRelicStatCount] = {};
    bool relicOn[kRelicCount] = {};
    bool evolved(int weapon) const {  // true when the matching relic for this weapon's evolution is equipped
        for (const EvoDef& e : kEvos) if (e.weapon == weapon) return relicOn[e.relic];
        return false;
    }
    int relicLevel[kRelicCount] = {};  // shop upgrade level 1..kRelicMaxLevel (0 counts as 1); +25% per level
    std::vector<int> runRelics;        // picked up during this run: removed again by the next start()
    void addRelicBonus(int i, float sign) {  // computeRelicBonus (config.js): whole-number stats do not scale
        const RelicDef& r = kRelics[i];
        const float mul = 1 + (std::max(1, std::min(relicLevel[i], kRelicMaxLevel)) - 1) * kRelicLevelStep;
        auto add = [&](int k, float v) { if (k >= 0) rb[k] += sign * v * (k == RB_CHAINJUMPS || k == RB_PIERCE || k == RB_MULTI ? 1 : mul); };
        add(r.k1, r.v1); add(r.k2, r.v2);
    }
    void setRelicLevels(const int* levels, int n) {
        for (int i = 0; i < kRelicCount; i++) if (relicOn[i]) addRelicBonus(i, -1);
        for (int i = 0; i < kRelicCount; i++) relicLevel[i] = i < n ? levels[i] : 1;
        for (int i = 0; i < kRelicCount; i++) if (relicOn[i]) addRelicBonus(i, 1);
    }
    void equipRelics(const int* idx, int n) {
        for (float& v : rb) v = 0;
        for (bool& b : relicOn) b = false;
        runRelics.clear();
        for (int i = 0; i < n; i++) if (idx[i] >= 0 && idx[i] < kRelicCount && !relicOn[idx[i]]) {
            relicOn[idx[i]] = true;
            addRelicBonus(idx[i], 1);
        }
    }
    // relics.js drops (Relics.cpp): boss / every 25th endless wave offer a choice of 3, elites drop one directly.
    bool relicPending = false;  // choice screen open: the run is paused until pickRelic
    int relicChoices[3] = {0, 0, 0};
    int relicChoiceCount = 0;
    int relicFound = -1;  // last relic picked up; the UI clears it after showing the toast
    int relicCount() const { int n = 0; for (bool b : relicOn) n += b; return n; }
    int skin = 0;  // equipped ship skin (SkinData.kt order); decides the pistol proc, kept across runs
    void setSkin(int i);
    const SkinBonus& skinBonus() const { return kSkinBonus[skin >= 0 && skin < kSkinCount ? skin : 0]; }
    // skinAbilities.js: the special ability of each ship skin
    float skinT = 0, skinPhaseCd = 0, skinBoost = 0, skinBoomCd = 0;
    bool skinShield = false;
    void updateSkinAbility(float dt);
    bool skinAbsorbHit();
    void skinOnKill(const Enemy* e);  // nullptr: the boss
    void resetSkinAbility() { skinT = skinPhaseCd = skinBoost = skinBoomCd = 0; skinShield = false; }
    void weaponProcOnHit(const Bullet& b, Enemy* e);  // e == nullptr: the boss
    void updateWeaponProcs(float dt);
    bool pickupRelic(int i);
    static int relicEvolution(int relic) {  // relicsEvolutionFor: kEvos index of the first evolution this relic enables, or -1
        for (int e = 0; e < kEvoCount; e++) if (kEvos[e].relic == relic) return e;
        return -1;
    }
    // Synergies (docs/SYNERGY_PLAN.md). Off by default in the core (the tests and the original rules are untouched); the app turns it on from the setting.
    bool synergyOn = false;
    unsigned synCombos = 0;           // active named combos (bit = SynCombo), refreshed with the counts
    unsigned synFound = 0;            // combos that were active at some point this session (the app persists them)
    int synFired[7] = {};             // reactions fired per kind 1..6 (index 0 unused); balance probe / stats
    int synHits_ = 0, synHits2_ = 0; float synHeal_ = 0;
    int synBudget_ = 0;               // reactions left this update
    int synCount[kSynTagCount] = {};  // active items per tag (weapon + relics + companion + ship), refreshed twice a second
    bool synergyActive() const { return synergyOn && storyLevel == 0 && !chal.active && dailyMutator < 0; }
    void synergyRefresh();
    void synergyOnHit(const Bullet& b, Enemy& e);
    bool relicEvolvesCurrent(int relic) const { const int e = relicEvolution(relic); return e >= 0 && kEvos[e].weapon == secondaryIndex_; }
    bool offerRelicChoice();
    void pickRelic(int slot);
    void relicDropFromEnemy(int type);
    void relicsEndRun();
    float relicOfferT_ = 0;  // > 0: a choice is waiting to be shown
    // Weapon model of the original (player.js playerWeaponEquip / playerWeaponSwitch / _playerWeaponTickCharge + weaponSelect.js):
    // the player starts with the pistol only; at endless levels 5, 10, 15… a choice of 3 weapons opens (weaponPending, run paused).
    // Only one weapon fires at a time; the secondary spends charges that refill over time and falls back to the pistol when empty.
    float lastAim() const { return lastAim_; }
    float rocketLockT() const { return rocketLockT_; }
    void rocketLockPos(float& x, float& y) const { x = rocketLockX_; y = rocketLockY_; }
    bool hasSecondary() const { return secondaryIndex_ >= 0; }
    bool secondaryActive() const { return secondaryCurrent_ && secondaryIndex_ >= 0; }
    int secondaryWeapon() const { return secondaryIndex_; }
    int secondaryChargeCount() const { return secondaryCharges_; }
    bool secondaryExhausted() const { return exhausted_; }
    void equipWeapon(int idx) {  // playerWeaponEquip: charges = max(2, ceil(max / 2))
        secondaryIndex_ = idx % kWeaponCount; secondaryCurrent_ = true; exhausted_ = false; chargeTimer_ = 0;
        secondaryCharges_ = std::max(2, (maxCharges(secondaryIndex_) + 1) / 2);
    }
    void setSecondary(int idx) { equipWeapon(idx); secondaryCharges_ = maxCharges(secondaryIndex_); }  // tests / loadouts: full charges
    bool switchWeapon();  // playerWeaponSwitch: pistol <-> secondary (false when there is no secondary or it is empty)
    bool weaponPending = false;  // weaponSelect open: the run is paused until pickWeapon
    int weaponChoices[3] = {0, 0, 0};
    int weaponChoiceCount = 0;
    bool weaponForced() const { return weaponForcePick_ && secondaryIndex_ >= 0; }
    void pickWeapon(int slot);  // slot < 0 = skip / keep the current one
    bool isWeaponLevel(int lv) const { return storyLevel == 0 && dailyMutator < 0 && !chal.active && lv >= 5 && lv % 5 == 0; }
    // Shop weapon upgrades (WeaponUpgrades.h); they persist across restarts until changed.
    int weaponUp[kWeaponCount][kWeaponUpSlots] = {};
    void setWeaponUpgrades(const int* levels, int n) {  // n = kWeaponCount * kWeaponUpSlots, weapon by weapon
        for (int i = 0; i < kWeaponCount * kWeaponUpSlots; i++)
            weaponUp[i / kWeaponUpSlots][i % kWeaponUpSlots] = i < n ? std::max(0, std::min(levels[i], kWeaponUpMax)) : 0;
        if (secondaryCharges_ > 0) secondaryCharges_ = maxCharges(secondaryIndex_);
    }
    int maxCharges(int w) const { return kWeapons[w].charges + (w == 1 ? 3 * weaponUp[1][2] : 0); }  // smg_mag
    float weaponDamageUp(int w) const {  // upgrades with stat 'damage'
        if (w == 3) return 1 + .12f * weaponUp[3][0];    // railgun_overcharge
        if (w == 6) return 1 + .12f * weaponUp[6][2];    // disc_razor
        if (w == 7) return 1 + .12f * weaponUp[7][2];    // chain_voltage
        if (w == 10) return 1 + .15f * weaponUp[10][0];  // sniper_headhunter
        return 1;
    }
    void weaponUpgradesPostFire(size_t start, float aim);
    // damagePlayer (player.js): relic dodge, flat damage reduction and reflect. False when the hit was dodged.
    bool hurtPlayer(float damage);
    void playCue(int id) { emit(EvType::Cue, playerX, playerY, 0, 1, 1, 1, id); }
    void relicChain(const Enemy& first, float damage);
    void weaponHit(Bullet& b, float x, float y, int uid);  // secondary-weapon on-hit effects
    // --- enemyAI.js (EnemyAI.cpp): tactical layer. ai.style = what the reader thinks of the player's movement.
    AiState ai;
    void aiTick(float dt);
    void aiDirector();
    struct AiEnemyCtx { bool on = false; int kind = 0; float x0 = 0, y0 = 0; size_t n0 = 0; };
    AiEnemyCtx aiEnemyPre(Enemy& e, float dt);
    // wraps one enemy iteration: aiEnemyPre now, aiEnemyPost when the scope ends (also on `continue`)
    struct AiEnemyScope {
        Game& g; Enemy& e; float dt; AiEnemyCtx c;
        AiEnemyScope(Game& g_, Enemy& e_, float dt_) : g(g_), e(e_), dt(dt_), c(g_.aiEnemyPre(e_, dt_)) {}
        ~AiEnemyScope() { g.aiEnemyPost(e, c, dt); }
    };
    void aiEnemyPost(Enemy& e, const AiEnemyCtx& c, float dt);
    struct AiBossCtx { bool on = false; float x0 = 0, y0 = 0; size_t n0 = 0; };
    AiBossCtx aiBossPre(float dt);
    void aiBossPost(const AiBossCtx& c, float dt);
    void aiGuard(Enemy& g, float dt);
    void bossAimedVolley();   // boss.js bossPredictiveAimed (count/spread from the argument-less default)
    void spawnBoss(int forcedIdx = -1);  // boss.js bossSpawn
    void bossSpecial();
    // storyBoss.js (StoryBosses.cpp)
    void spawnStoryBoss(int level);
    void updateStoryBoss(float dt);
    void storyBossSpecial();
    void storyRunDelayed(const Boss::Delayed& d);
    void storyBossShoot(float angle, float speedPx);
    void storyBossRadial(int count);
    void storyBossAimed(int count, float spread);
    void storyBossShotgun(int count, float spread);
    void storyBossCross();
    void storyBossHoming(int count);
    std::vector<float> sandstorm;  // seconds left of each active sandstorm slow (x0.6 player speed each)
    void bossShoot(float angle, float speedPx);
    void bossRadial(int count);
    void bossPredictive(int count, float spread);
    void bossHoming(int count);
    void bossRunDelayed(const Boss::Delayed& d);
    void bossSpawnGuards();
    void updateGuard(Enemy& g, float dt);
    void guardMove(Enemy& g, float dt);
    void guardCannon(Enemy& g, float dt);
    // storyEnemy.js (StoryEnemies.cpp): the ten story-only enemies (GRUNT..HEALER2) have their own update
    void updateStoryEnemy(Enemy& e, float dt, float damageMul);
    void storyEnemyShoot(const Enemy& e, float angle, bool homing);
    void storyEnemySplit(const Enemy& e, std::vector<Enemy>& out);
    bool updateTankCannon(Enemy& e, float dt, float dpx);  // true while the tank stands still to aim/recover
    void tankFire(Enemy& e, float ang, bool recoil);
    void tankShellImpact(const Bullet& b, bool expired);
    bool tooManyTanks();
    enum { REROLL_LUCK, REROLL_FREE, REROLL_AD, REROLL_USED };
    int rerollState() const;
    bool rerollLevelUp(bool adWatched = false);  // new cards for the open level-up screen
    void pickUpgrade(int slot);  // slot in [0, choiceCount); resumes the game
    // levelup.js getRarityWeights(): weights of common/rare/epic/legendary (55/28/13/4) after the luck perk moves
    // 4% of the total per luck power from common to the higher rarities (in proportion to their weights; common keeps >= 1)
    static void rarityWeights(float luckPower, float out[4]);
    void rollWaveEvent();
    void emit(EvType t, float x, float y, float r, float cr, float cg, float cb, int a = 0, int flags = 0);

    // --- state (read by the renderer / tests) ---
    int width = 1, height = 1;
    float density = 1.0f;   // always 1: sizes are already in dp
    float pxPerDp = 1.0f;   // real pixels per dp (set by resize)
    int wave = 1, spawnLeft = 0;
    float touchX = .5f, touchY = .5f;
    bool touchActive = false;
    float playerX = 0, playerY = 0, playerHp = 100, hitTimer = 0;
    // main.js _interpCapture/_interpApply/_interpRestore: render-only interpolation between the last two fixed steps
    float opx = NAN, opy = NAN, ocx = NAN, ocy = NAN;
    void interpCapture();
    void interpApply(float alpha, float maxJump);
    void interpRestore();
    int companionIndex = 1;
    bool companionOn = true;  // state.companions.active is non-empty (the app sets it from the equipped companion; tests keep the drone)
    float companionAngle = 0;
    // companions.js _compMove: free roaming inside a ring around the player (world units); compPlaced = position initialised
    float compFx = 0, compFy = 1, compDrift = 0;  // owner: personality stance (smoothed facing, drift clock)
    float compX = 0, compY = 0, compVx = 0, compVy = 0, compGa = 0, compGr = 0, compGt = -1, compPan = 0, compDashCd = 0, compStrafeT = 0, compStrafeDir = 1;
    bool compPlaced = false;
    struct WpArc { float x1, y1, x2, y2, t, r, g, b; };  // weaponProcs.js _wpArcs: visible lightning of the ARC proc (0.18 s)
    std::vector<WpArc> wpArcs;
    unsigned compRng_ = 12345u;
    // read-only view of the companion skill state for Renderer (companionSkills.js draws charge ring / dome / state halos)
    float compChargeNow() const { return compCharge_; }
    float compDomeNow() const { return compDome_; }
    bool compEmpowered() const { return compOc_ > 0 || compFren_ > 0 || compRage_ > 0; }
    bool compFrenzy() const { return compFren_ > 0; }
    // companionSkills.js FX layer (rings 'r', flashes 'f', lightning 'b', pieces 'p'); positions in world units, sizes in px; at most 220 live
    struct SkFx {
        char k = 'r'; int kind = 0;
        float x = 0, y = 0, vx = 0, vy = 0, rot = 0, vr = 0, s = 0, t = 0, max = 1, drag = 2, r0 = 0, r1 = 0, w = 3, cr = 1, cg = 1, cb = 1;
        std::vector<std::pair<float, float>> pts;
    };
    std::vector<SkFx> skFx;
    void skRing(float x, float y, float r0, float r1, float t, int hex, float w = 3);
    void skFlash(float x, float y, float r, float t, int hex);
    void skBolt(const std::vector<std::pair<float, float>>& pts, float t, int hex);
    void skPieces(float x, float y, int n, int kind, float sp, float life, float s, int hex, float drag = 2, float up = 0);
    void companionSkillFx(int ci, float cx, float cy);
    std::vector<std::pair<float, float>> compTrail;  // companionSkills.js _tr: recent positions while moving (>40 px/s), sampled every 0.03 s
    float compTrailT = 0, compPrevX = 0, compPrevY = 0, compSpeed = 0;
    float compSpawnT = .8f;  // companions.js _spawnT: spawn scene (pop-in with bounce, spinning, ring burst) for 0.8 s at the start of a run
    // companions.js health model: contact damage (0.8 s cooldown), regen 2%/s after 3 s without a hit, death -> gone for 20 s then back at full health
    float compMaxHp = 0, compHp = 0, compSinceHit = 0, compTouchCd = 0, compHitFlash = 0, compDeadT = 0;  // compDeadT > 0: dead, seconds until it returns
    float compFireAnim = 0;  // companions.js _fireAnim: 0.2 s after an attack, 0.3 s after a skill (drives the launch scale/halo in Renderer)
    std::vector<Enemy> enemies;
    int tgtKind_ = 0;           // owner 78: what the enemy being updated is attacking: 0 player, 1 companion, 2 ally, 3 (ally pass) a hostile enemy
    Enemy* allyTgt_ = nullptr;  // tgtKind_ == 3: the hostile under attack (null = the boss)
    std::vector<Enemy> allies;  // owner 78: enemies charmed by the spectral ship (fight enemies for ~20 s)
    void updateAllies(float dt);
    // info.js infoMarkSeen: bit per enemy type / endless boss index / story boss index ever spawned (never reset; Kotlin persists them)
    uint64_t seenEnemies = 0, seenBosses = 0, seenStoryBosses = 0;
    std::vector<Bullet> bullets;
    Boss boss;
    std::vector<Event> events;  // cleared by Fx::update()
    std::vector<Orb> orbs;
    struct Meteor { float x, y, r /*px*/, t; bool hit, fallSfx; float dirX, dirY; bool extra = false; };  // hazards.js: warning circle until t = 1.3 s, then impact
    std::vector<Meteor> meteors;
    // extras.js (Extras.cpp): wave events + golden enemy
    int extraEvent = -1, extraBannerId = -1, extraBannerSeq = 0;
    int extraLastWave = 0;  // wave of the last extras event (never two in a row)
    float goldTimer = 120;  // seconds of eligible play until the next golden enemy
    void extrasOnWave(); void goldenSpawn(); void goldenReward(const Enemy& e);
    // Area effects of bullet.js (state.firePatches / state.blackHoles) + delayed shockwave. Radii are px, like the original.
    struct FirePatch { float x, y, r, life, max, dmg, tick; };
    struct BlackHole { float x, y, r, strength, life, max, dmg, tick, rot; };
    struct Shock { float x, y, t, dmg; };
    std::vector<FirePatch> firePatches;
    std::vector<BlackHole> blackHoles;
    std::vector<Shock> shocks;
    float stormT_ = 0;  // storm_caller auto-strike timer
    void spawnFirePatch(float x, float y, float rPx, float duration, float dmg);
    void spawnBlackHole(float x, float y, float rPx, float strengthPx, float duration, float dmg);
    bool hazAlertPending = false;  // set when the wave's "METEOR SHOWER!" banner is due; the UI clears it after showing
    int kills = 0;
    // Run counters for the lifetime achievements (achievements.js achTrack): read at game over via nativeRunStats().
    struct RunStats { int bossKills = 0, nukes = 0, noDamageWaves = 0; int weaponKills[kWeaponCount] = {}; unsigned weaponsUsed = 0; };
    RunStats run;
    bool waveHurt_ = false;  // damage taken during the current wave (currentRun.damageTaken)
    bool gameOver = false;
    bool endlessVictory = false;            // endless.js endlessVictory(): wave 200 cleared (gameOver is also set)
    static constexpr int kEndlessMaxWave = 200;  // ENDLESS_MAX_WAVE
    float tempTimer[kUpgradeCount] = {};  // seconds left for temporary upgrades
    float playerMaxHp = base::HP;
    int level = 1;
    float xp = 0, xpNext = base::XP_BASE;
    int upLevel[kUpgradeCount] = {};
    bool rollChoices();  // fills choices / rarities; false when everything is maxed
    bool rerollUsed_ = false, rerollAdUsed_ = false, rerollLuckUsed_ = false;
    std::vector<int> recentUp_;  // last cards shown on level-up screens
    float upBonus[kUpgradeCount] = {};  // extra effective levels from card rarity
    int choiceRarity[3] = {0, 0, 0};    // 0 common .. 3 legendary
    float eff(int id) const { return (float)upLevel[id] + upBonus[id]; }
    bool levelUpPending = false;
    int choices[3] = {0, 0, 0};
    int choiceCount = 0;

private:
    float rnd(float a, float b);
    int maxRanged() const;
    // waveThemes.js (endless, wave >= 6): planned formations
    WaveThemeState theme;
    bool themeUnlocked(int type) const;
    std::vector<int> themeAvail(int role) const;
    float themeGeoAngle(int geo, int k, int n, float c, float mir);
    void themeBuildPlan(int total);
    int themePick();
    bool themesOn() const { return storyLevel == 0 && !chal.active; }
    Enemy makeEnemy(int type, float x, float y);
    void spawnOne(int type, float angle, float extra = 0);
    void spawnEnemy();
    void beginWave();
    void updatePlayer(float dt, float aspect);
    // player.js nearestVisibleEnemy(): the nearest enemy (or boss) inside half the screen + meta range margin + its radius
    bool nearestVisibleTarget(float aspect, float& tx, float& ty) const;
    // p.angle = aim at that target, else the movement heading (kept when idle); p._visAngle chases it (main.js _updatePlayerVisualAngle)
    float playerAngle = 0, visAngle = 0, turnVel = 0;
    void updateCompanion(float dt);
    void updateAreas(float dt);
    void extrasReset(); void extrasBanner(int id); void updateExtraMeteors(float dt); void extraMeteorImpact(const Meteor& m);
    void goldenMove(Enemy& e, float dt); void updateGolden(float dt); void spawnPickup(float x, float y, int kind);
    int extraMeteors_ = 0; float extraMeteorT_ = 0;
    void hazardsReset(); void hazardsOnWave(int w); void updateHazards(float dt); bool spawnMeteor(); void meteorImpact(Meteor& m);
    int hazNextWave_ = 6, hazLeft_ = 0; float hazAlert_ = 0, hazSpawnT_ = 0, hazGap_ = .9f, hazPvx_ = 0, hazPvy_ = 0, hazLx_ = 0, hazLy_ = 0;
    void moveCompanion(float dt);
    void updateCompanionSkill(float dt, float cx, float cy);  // companionSkills.js: charge meter + special skill
    void updatePlayerWeapons(float dt, float aspect);
    void updateBoss(float dt);
    void updateEnemies(float dt);
    void updateBullets(float dt);
    void cleanup();
    void updateOrbs(float dt);
    void dropOrbs(const Enemy& e);
    void gainXp(float v);
    void openLevelUp();
    float orbMergeTimer_ = .5f;
    int pendingLevels_ = 0;
    int nextUid_ = 1;
    BulletGrid enemyGrid_;  // rebuilt by updateBullets
    void explode(float x, float y, float radiusPx, float damage);

    std::mt19937 rng_;
    float spawnTimer_ = .2f, fireTimer_ = 0;
    float synT_ = 0;
    int secondaryIndex_ = -1, secondaryCharges_ = 0;  // -1: pistol only
    float lastAim_ = 0;
    float rocketLockT_ = -1, rocketLockX_ = 0, rocketLockY_ = 0;  // rocket: aiming lock-on (reticle) before the launch
    bool secondaryCurrent_ = false, exhausted_ = false, weaponForcePick_ = false;
    float chargeTimer_ = 0, companionTimer_ = .6f;
    void tickWeaponCharge(float dt);
    void openWeaponOffer();
    // companion skill state (companionSkills.js: _charge/_uses/_skCd and the per-skill timers)
    float compCharge_ = 0, compSkCd_ = 0, compOc_ = 0, compFren_ = 0, compRage_ = 0, compRegen_ = 0, compDome_ = 0, compSurge_ = 0;
    int compUses_ = 0;
    struct CompStrike { float x, y, t, r, dmg; float fireR = 55, fireDur = 2, fireDmg = 6; };  // delayed mortar shell
    std::vector<CompStrike> compStrikes_;
    int compClear(float x, float y, float rPx);    // removes enemy bullets (not mines) within rPx; returns count
};

}  // namespace neon
