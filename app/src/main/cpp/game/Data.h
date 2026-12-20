// Static game data tables ported from js/core/config.js.
// Pure data: no GL, no Android. Safe to compile on the host for tests.
#pragma once
#include <vector>

namespace neon {

constexpr float kPi = 3.14159265358979323846f;

struct WeaponDef {
    const char* id;
    float interval, damage, speed, life, radius;
    int pellets, charges;
    float chargeTime, spread;
};

struct CompanionDef {
    const char* id;
    float damage, interval, range, orbit, hp;
    int behavior;
    float cr, cg, cb;
};

enum EnemyType { CHASER, SPEEDER, SWARM, SHOOTER, TANK, BOMBER, SPLITTER, BERSERKER, SNIPER, ORBITER, HEALER, GHOST, ELITE, DASHER, MINELAYER, VORTEX, LANCER, HIVE,
                 GRUNT, RANGER, GUARDIAN, WRAITH, BOMBER2, SORCERER, SHIFTER, ASSASSIN, COMMANDER, HEALER2,  // story-only (storyConfig.js)
                 REAPER, CARRIER, SHOCKER, JUGGERNAUT, PHANTOM, NOVABOMBER,  // endless, from expansion.js NEW_EN
                 kEnemyTypeCount };
// Logic family an enemy type behaves as (story types reuse the handlers of the base types)
inline constexpr int behaviorOf(int t) {
    switch (t) {
        case GRUNT: case GUARDIAN: case COMMANDER: return CHASER;
        case RANGER: case SORCERER: return SHOOTER;
        case WRAITH: return GHOST;
        case BOMBER2: return BOMBER;
        case SHIFTER: return SPLITTER;
        case ASSASSIN: return DASHER;
        case HEALER2: return HEALER;
        default: return t;
    }
}

struct EnemyDef {
    float r, hp, hpW, speed, spW, touch, bullet;
    int unlock, weight;
    float cr, cg, cb;
    bool ranged;
    float val;  // XP value of the orb(s) dropped on death (ENEMY_TYPES[].val)
};

inline constexpr int kWeaponCount = 12;
inline constexpr int kCompanionCount = 12;
inline constexpr int kMaxEnemies = 80;

// Secondary weapon catalog (12 definitions from js/core/config.js).
inline constexpr WeaponDef kWeapons[kWeaponCount] = {
    {"shotgun", .70f, 22, 550, .55f, 6, 5, 8, 1.8f, .45f},
    {"smg", .10f, 7, 900, .60f, 3, 1, 30, .4f, .12f},
    {"flame", .12f, 5, 400, .80f, 8, 1, 20, .8f, .18f},
    {"railgun", 1.5f, 150, 2500, .80f, 4, 1, 6, 2.8f, 0},
    {"cryo", .70f, 22, 500, 1.2f, 6, 1, 10, 1.6f, .10f},
    {"rocket", 1.2f, 70, 420, 3.0f, 9, 1, 6, 3.2f, 0},
    {"disc", .9f, 38, 600, 2.5f, 6, 1, 6, 3.0f, 0},
    {"chain", .6f, 50, 700, .4f, 5, 1, 5, 3.5f, 0},
    {"swarm", 1.4f, 26, 500, 2.5f, 5, 5, 5, 4.0f, .30f},
    {"grenade", 2.0f, 40, 350, 2.0f, 8, 1, 5, 3.8f, 0},
    {"sniper", 1.0f, 150, 1800, 1.5f, 4, 1, 4, 4.5f, 0},
    {"rift", 2.5f, 220, 2000, 2.0f, 12, 1, 3, 7.0f, 0}};

inline constexpr CompanionDef kCompanions[kCompanionCount] = {
    {"pixie", 0, 1.0f, 0, 55, 35, 0, .49f, 1, .69f},   {"drone", 8, .8f, 300, 70, 50, 1, .32f, .95f, 1},
    {"firefly", 5, .4f, 250, 60, 40, 2, 1, .82f, .40f}, {"medic", 0, 3.5f, 0, 50, 40, 3, 1, .36f, .60f},
    {"aegis", 0, .4f, 0, 65, 70, 4, .30f, .62f, 1},     {"bat", 12, .6f, 130, 85, 45, 5, 1, .30f, .43f},
    {"wolf", 25, 1.2f, 90, 100, 100, 5, .63f, .85f, 1}, {"frost", 18, 3.8f, 215, 75, 70, 6, .60f, .90f, 1},
    {"mortar", 42, 2.2f, 400, 80, 70, 7, 1, .62f, .26f}, {"owl", 12, .6f, 450, 90, 60, 1, .78f, .49f, 1},
    {"tesla", 16, 1.6f, 280, 70, 55, 8, 1, .90f, .43f}, {"phoenix", 70, 5, 460, 95, 90, 9, 1, .42f, .17f}};

inline constexpr EnemyDef kEnemyDefs[kEnemyTypeCount] = {
    {13, 45, 7, 78, 1.8f, 3, 0, 1, 5, .32f, .95f, 1.0f, false, 10},
    {10, 28, 4, 155, 2.2f, 2, 0, 2, 4, .30f, 1.0f, .72f, false, 12},
    {8, 18, 3, 105, 2, 2, 0, 3, 3, .32f, .95f, 1.0f, false, 5},
    {15, 65, 9, 62, 1, 3, 8, 4, 1, .78f, .49f, 1.0f, true, 17},
    {26, 200, 22, 40, .6f, 7, 0, 6, 2, 1.0f, .62f, .26f, false, 25},
    {16, 55, 6, 95, 1.5f, 5, 0, 8, 1, 1.0f, .30f, .20f, false, 18},
    {18, 85, 9, 70, 1, 3, 0, 11, 2, 1.0f, .82f, .40f, false, 15},
    {15, 60, 6, 72, 1.2f, 4, 0, 5, 2, 1.0f, .48f, .05f, false, 16},
    {16, 50, 6, 48, .8f, 4, 15, 14, 1, 1.0f, .30f, .43f, true, 22},
    {14, 60, 6, 120, 1.5f, 3, 10, 18, 1, .60f, .42f, 1.0f, true, 16},
    {14, 75, 8, 55, .8f, 2, 0, 23, 1, .49f, 1.0f, .69f, false, 22},   // healer
    {14, 55, 6, 65, 1, 4, 0, 29, 1, 1.0f, 1.0f, 1.0f, false, 18},     // ghost
    {20, 150, 16, 88, 1.5f, 5, 0, 36, 1, 1.0f, 0, 1.0f, false, 35},   // elite
    {15, 70, 7, 70, 1, 6, 0, 44, 1, 1.0f, .43f, .78f, false, 20},     // dasher
    {15, 60, 6, 58, .8f, 3, 18, 9, 1, 1.0f, .70f, 0, true, 20},       // minelayer
    {17, 90, 10, 50, .8f, 3, 0, 13, 1, .48f, .36f, 1.0f, false, 24},  // vortex
    {15, 70, 7, 55, .8f, 4, 14, 17, 1, 1.0f, .18f, .39f, true, 24},   // lancer
    {24, 170, 18, 36, .5f, 5, 0, 21, 1, .24f, 1.0f, .64f, false, 32},  // hive
    {14, 60, 6, 85, 1.8f, 5, 0, 99999, 0, .49f, .83f, .63f, false, 8},      // grunt
    {15, 80, 8, 65, 1.2f, 6, 14, 99999, 0, .37f, .66f, 1.0f, true, 12},     // ranger
    {24, 260, 22, 45, .8f, 9, 0, 99999, 0, .66f, .42f, 1.0f, false, 20},    // guardian
    {13, 75, 7, 75, 1.5f, 7, 0, 99999, 0, .88f, .88f, 1.0f, false, 14},     // wraith
    {15, 65, 6, 110, 2, 12, 0, 99999, 0, 1.0f, .36f, .20f, false, 15},      // bomber2
    {16, 95, 9, 60, 1.2f, 5, 18, 99999, 0, 1.0f, .82f, .40f, true, 18},     // sorcerer
    {16, 100, 10, 80, 1.5f, 5, 0, 99999, 0, .30f, 1.0f, .72f, false, 16},  // shifter
    {14, 85, 8, 80, 1.2f, 8, 0, 99999, 0, .102f, .102f, .180f, false, 22},     // assassin (#1a1a2e)
    {20, 300, 25, 95, 1.8f, 10, 0, 99999, 0, 1.0f, .62f, .26f, false, 35},  // commander
    {14, 95, 9, 60, 1.1f, 4, 0, 99999, 0, .49f, 1.0f, .69f, false, 25},    // healer2
    {15, 90, 9, 95, 1.4f, 8, 0, 55, 1, .85f, .08f, .29f, false, 30},  // reaper
    {24, 260, 26, 34, .4f, 6, 10, 70, 1, .18f, .83f, 1.0f, true, 45},  // carrier
    {16, 120, 12, 60, .8f, 5, 12, 90, 1, 1.0f, .95f, .24f, true, 36},  // shocker
    {34, 520, 48, 30, .35f, 14, 0, 110, 1, .69f, .72f, .78f, false, 70},  // juggernaut
    {15, 110, 11, 70, 1, 6, 14, 140, 1, .65f, .55f, .98f, true, 42},  // phantom
    {18, 130, 13, 80, 1.1f, 7, 0, 180, 1, 1.0f, .54f, .12f, false, 48}};  // novabomber


// ---- Player base stats and upgrades (BASE / UPGRADES in js/core/config.js) ----
namespace base {
inline constexpr float HP = 100, HP_STEP = 15, SPEED = 245, DMG = 18, RATE_BASE_SPS = 2.0f, RATE_SPS_STEP = .5f,
                       RATE_MIN = .2f, MAGNET = 90, MAGNET_STEP = .5f, DMG_STEP = .2f, SPEED_STEP = .1f,
                       CRIT = .08f, CRIT_STEP = .065f, CRITDMG = 1.5f, CRITDMG_STEP = .2f,
                       BULLET_SIZE_STEP = .35f, BULLET_SIZE_DMG_BONUS = .05f,
                       XP_BASE = 80, XP_MULT = 1.13f, XP_LINEAR_STEP = 300;
inline constexpr int XP_LINEAR_AFTER = 30;
inline constexpr float HP_CAP = 500, DMG_MUL_CAP = 3.8f, SPEED_MUL_CAP = 2.5f, MAGNET_MUL_CAP = 12, CRIT_CAP = .75f, CRITDMG_CAP = 4.5f;
}  // namespace base

enum UpgradeId { UP_OVERCLOCK, UP_CALIBER, UP_REACTOR, UP_ARMOR, UP_MULTISHOT, UP_MAGNET, UP_CRIT, UP_CRITDMG, UP_GIANT, UP_DURATION, UP_PIERCE, UP_LIFESTEAL, UP_EXPLOSIVE, UP_HOMING, UP_REGEN, UP_XPBOOST,
               UP_STREAK, UP_BRAINCHIP, UP_PLATING, UP_ADRENALINE, UP_SURGE, UP_ORBMAGNET, UP_LUCK, UP_BLADES,
               UP_NUKE_DMG, UP_NUKE_RADIUS, UP_NUKE_RATE, UP_NUKE_CHARGES,
               UP_THORNS, UP_DOUBLEPICK, UP_SCAVENGER, kUpgradeCount };
struct UpgradeDef { const char* id; int maxLevel; bool temp; };  // temp: expires after a duration
inline constexpr UpgradeDef kUpgrades[kUpgradeCount] = {
    {"overclock", 6, false}, {"caliber", 9, false}, {"reactor", 11, false}, {"armor", 18, false}, {"multishot", 3, false},
    {"magnet", 18, false},   {"crit", 7, false},    {"critdmg", 10, false}, {"giant", 3, false}, {"duration", 6, false},
    {"pierce", 5, true},     {"lifesteal", 3, true}, {"explosive", 5, true}, {"homing", 5, true},
    {"regen", 5, true},      {"xpboost", 5, true},
    {"streak", 5, false},    {"brainchip", 5, false}, {"plating", 5, false}, {"adrenaline", 5, false},
    {"surge", 5, false},     {"orbmagnet", 5, false}, {"luck", 4, false},    {"blades", 3, false},
    {"nukedmg", 8, false},   {"nukeradius", 6, false}, {"nukerate", 6, false}, {"nukecharges", 2, false},
    {"thorns", 5, false},    {"doublepick", 1, false}, {"scavenger", 3, false}};
inline constexpr float kBladeSeconds = 40.0f;
inline constexpr float kTempBaseDuration = 30.0f, kTempDurationStep = 10.0f;  // POWER_BASE_DURATION / STEP

}  // namespace neon

// levelup.js RARITY_VALUE_BONUS as a multiplier (config.js RARITY.mult is read by nothing in the original)
namespace neon {
inline constexpr float kRarityMult[4] = {1.0f, 1.03f, 1.06f, 1.10f};
// config.js PLAYER_SKINS stat bonuses, SkinData.kt order: default crimson frost emerald golden void inferno spectral
struct SkinBonus { float crit, fireRate, maxHp, xp, magnet, damage, speed, dodge; };
inline constexpr int kSkinCount = 8;
// owner 78: ships have no passive stat bonuses any more; each one only has its requested ability (poison/freeze/burn/black hole/gold fighter/ally)
inline constexpr SkinBonus kSkinBonus[kSkinCount] = {{}, {}, {}, {}, {}, {}, {}, {}};
enum { SKIN_DEFAULT, SKIN_CRIMSON, SKIN_FROST, SKIN_EMERALD, SKIN_GOLDEN, SKIN_VOID, SKIN_INFERNO, SKIN_SPECTRAL };
inline constexpr int kRecentUpgrades = 6;  // levelup.js RECENT_LIMIT
inline constexpr int kLuckFreeRerollLevel = 4;  // LUCK_FREE_REROLL_LEVEL
inline constexpr bool rarityScales(int id) {  // applyUpgrade: only these take the rarity bonus
    return id == UP_OVERCLOCK || id == UP_CALIBER || id == UP_REACTOR || id == UP_ARMOR || id == UP_MAGNET || id == UP_CRIT ||
           id == UP_CRITDMG || id == UP_ORBMAGNET || id == UP_LUCK;
}
}

// ---- Relics (js/systems/rebalance.js NEW_RELICS, which replaces config.js RELICS at startup) ----
namespace neon {
enum RelicStat { RB_MAXHP, RB_DAMAGE, RB_SPEED, RB_RATE, RB_MAGNET, RB_CRIT, RB_CRITDMG, RB_DR, RB_REGEN, RB_XP, RB_MULTI, RB_PIERCE,
                 RB_EXPLOSIVE, RB_FREEZE, RB_LIFESTEAL, RB_HOMING, RB_BSPEED, RB_BERSERK, RB_REFLECT, RB_CHAIN, RB_SHARD,
                 RB_CHARGE, RB_MAXCHARGE, RB_NUKEDMG, RB_NUKERATE, RB_CHAINJUMPS, RB_INSTAKILL, RB_DODGE, kRelicStatCount };
struct RelicDef { const char* id; int rarity; int k1; float v1; int k2; float v2; };  // rarity 0 common..3 legendary
inline constexpr int kRelicCount = 22;
inline constexpr RelicDef kRelics[kRelicCount] = {
    {"relic_vitality", 0, RB_MAXHP, 25, -1, 0},
    {"relic_shard_finder", 0, RB_SHARD, .15f, -1, 0},
    {"relic_data_chip", 0, RB_XP, .15f, -1, 0},
    {"relic_lucky_coin", 0, RB_CRITDMG, .20f, -1, 0},
    {"relic_magnet", 0, RB_MAGNET, .30f, -1, 0},
    {"relic_damage_amp", 1, RB_DAMAGE, .20f, -1, 0},
    {"relic_speed_loader", 1, RB_RATE, .20f, -1, 0},
    {"relic_piercing", 1, RB_PIERCE, 1, -1, 0},
    {"relic_explosive_rounds", 1, RB_EXPLOSIVE, .25f, -1, 0},
    {"relic_homing", 1, RB_HOMING, .50f, -1, 0},
    {"relic_overcharge", 1, RB_RATE, .15f, RB_BSPEED, .15f},
    {"relic_freeze_shot", 1, RB_FREEZE, .10f, -1, 0},
    {"relic_killer_instinct", 2, RB_CRITDMG, .60f, -1, 0},
    {"relic_sniper_eye", 2, RB_CRIT, .15f, RB_CRITDMG, .30f},
    {"relic_aegis", 2, RB_DR, 3, -1, 0},
    {"relic_vampiric", 2, RB_LIFESTEAL, .12f, -1, 0},
    {"relic_fusion_core", 2, RB_MULTI, 1, -1, 0},
    {"relic_nuke_core", 3, RB_NUKEDMG, .60f, RB_NUKERATE, .50f},
    {"relic_mirror_shield", 3, RB_REFLECT, .30f, RB_DR, 2},
    {"relic_chain_master", 3, RB_CHAIN, .25f, RB_CHAINJUMPS, 4},
    {"relic_death_mark", 3, RB_INSTAKILL, .10f, -1, 0},
    {"relic_god_mode", 3, RB_DODGE, .25f, RB_REGEN, 3}};
// NEW_RELICS drop weights, and RELICS_CONFIG / RELIC_MAX_LEVEL (config.js)
inline constexpr int kRelicWeight[kRelicCount] = {10, 10, 10, 10, 9, 6, 6, 5, 5, 5, 5, 5, 3, 3, 3, 3, 3, 1, 1, 1, 1, 1};
inline constexpr int kMaxRelicsPerRun = 6, kRelicMaxLevel = 3, kRelicMilestoneEvery = 25;
inline constexpr float kRelicEliteDropChance = .08f, kRelicLevelStep = .25f;
}  // namespace neon

// ---- Weapon evolutions (config.js WEAPON_EVOLUTIONS): secondary weapon + equipped relic = empowered weapon ----
namespace neon {
struct EvoDef { int weapon; int relic; const char* id; };  // indices into kWeapons / kRelics
inline constexpr int kEvoCount = 12;
inline constexpr EvoDef kEvos[kEvoCount] = {
    {0, 8, "meteor_shot"}, {3, 7, "infinity_beam"}, {7, 19, "storm_caller"}, {10, 13, "headhunter"}, {5, 17, "supernova"}, {9, 4, "black_hole"}, {1, 10, "minigun_madness"}, {2, 8, "inferno_breath"}, {6, 19, "returning_storm"}, {4, 11, "absolute_zero"}, {8, 16, "apocalypse"}, {11, 9, "singularity"}};
}  // namespace neon

// Story chapter enemy rosters (original storyConfig.js ids mapped onto the native enemy types)
namespace neon {
inline const std::vector<int> kChapterEnemies[20] = {
    {GRUNT, CHASER, SPEEDER, SWARM},  // chapter 1
    {GRUNT, CHASER, RANGER, SPEEDER, SWARM},  // chapter 2
    {GRUNT, RANGER, GUARDIAN, CHASER, SPEEDER, SHOOTER},  // chapter 3
    {RANGER, GUARDIAN, WRAITH, CHASER, SHOOTER, SPEEDER},  // chapter 4
    {GRUNT, GUARDIAN, WRAITH, BOMBER2, BOMBER, SWARM},  // chapter 5
    {RANGER, GUARDIAN, WRAITH, BOMBER2, SHOOTER, SPLITTER},  // chapter 6
    {GUARDIAN, WRAITH, BOMBER2, SORCERER, GHOST, CHASER},  // chapter 7
    {RANGER, BOMBER2, SORCERER, SHIFTER, BOMBER, TANK},  // chapter 8
    {GUARDIAN, SORCERER, SHIFTER, ASSASSIN, TANK, ELITE, SNIPER},  // chapter 9
    {GUARDIAN, WRAITH, SHIFTER, ASSASSIN, TANK, CHASER, ORBITER},  // chapter 10
    {WRAITH, SORCERER, ASSASSIN, COMMANDER, GHOST, ELITE, DASHER},  // chapter 11
    {GUARDIAN, SORCERER, SHIFTER, COMMANDER, TANK, SNIPER, ORBITER},  // chapter 12
    {WRAITH, SORCERER, ASSASSIN, COMMANDER, ORBITER, ELITE, HEALER},  // chapter 13
    {WRAITH, ASSASSIN, COMMANDER, HEALER2, SHOOTER, SNIPER, DASHER, ELITE},  // chapter 14
    {SORCERER, ASSASSIN, COMMANDER, HEALER2, GHOST, ORBITER, WRAITH, SPLITTER},  // chapter 15
    {WRAITH, SHIFTER, COMMANDER, HEALER2, SNIPER, DASHER, GHOST, TANK},  // chapter 16
    {SORCERER, ASSASSIN, COMMANDER, HEALER2, SPLITTER, ELITE, DASHER, SHOOTER},  // chapter 17
    {BOMBER2, SHIFTER, COMMANDER, HEALER2, TANK, DASHER, BOMBER, ORBITER, SNIPER},  // chapter 18
    {WRAITH, ASSASSIN, COMMANDER, HEALER2, GHOST, ELITE, DASHER, ORBITER, SPLITTER},  // chapter 19
    {GRUNT, CHASER, SPEEDER, SWARM, SHOOTER, TANK, BOMBER, SPLITTER, SNIPER, ORBITER, HEALER, GHOST, ELITE, DASHER, RANGER, GUARDIAN, WRAITH, BOMBER2, SORCERER, SHIFTER, ASSASSIN, COMMANDER, HEALER2},  // chapter 20
};
}  // namespace neon

// Random endless-mode wave events (js/systems/waveEvents.js)
namespace neon {
struct WaveEventDef { const char* id; float count, hp, speed, dmg, val, gap; int ring; bool supply; float cr, cg, cb; };
inline constexpr int kWaveEventCount = 6;
inline constexpr WaveEventDef kWaveEvents[kWaveEventCount] = {
    {"rush", 1.3f, .8f, 1.25f, 1, 1, .7f, 0, false, .32f, .97f, 1},       {"elite", .5f, 1.8f, 1, 1.2f, 2.2f, 1.2f, 0, false, 1, .82f, .40f},
    {"horde", 1.8f, .55f, .95f, .9f, .7f, .6f, 0, false, 1, .48f, .35f}, {"surround", 1, 1, 1, 1, 1, 1, 8, false, 1, .30f, .43f},
    {"bounty", .8f, 1.15f, 1, 1, 3, 1, 0, false, 1, .88f, .40f},         {"supply", .9f, .9f, 1, 1, 1, 1.1f, 0, true, .49f, 1, .69f}};
}  // namespace neon

// ---- Synergies (docs/SYNERGY_PLAN.md): element tags per weapon / relic / companion / ship; status reactions read them ----
namespace neon {
enum SynTag : unsigned { SYN_FIRE = 1, SYN_FROST = 2, SYN_SHOCK = 4, SYN_BLAST = 8, SYN_PIERCE = 16, SYN_GRAV = 32, SYN_LIFE = 64, SYN_GUARD = 128 };
inline constexpr int kSynTagCount = 8;
// weapons: shotgun smg flame railgun cryo rocket disc chain swarm grenade sniper rift
inline constexpr unsigned kSynWeapon[kWeaponCount] = {SYN_BLAST, 0, SYN_FIRE, SYN_PIERCE, SYN_FROST, SYN_FIRE | SYN_BLAST, 0, SYN_SHOCK, SYN_BLAST, SYN_BLAST, SYN_PIERCE, SYN_GRAV};
// relics (kRelics order)
inline constexpr unsigned kSynRelic[kRelicCount] = {0, 0, 0, 0, 0, 0, 0, SYN_PIERCE, SYN_FIRE | SYN_BLAST, 0, SYN_SHOCK, SYN_FROST, 0, SYN_PIERCE, SYN_GUARD, SYN_LIFE, 0, SYN_BLAST, SYN_GUARD, SYN_SHOCK, SYN_PIERCE, SYN_GUARD};
// companions (kCompanions order): pixie drone firefly medic aegis bat wolf frost mortar owl tesla phoenix
inline constexpr unsigned kSynComp[kCompanionCount] = {0, 0, 0, SYN_LIFE | SYN_GUARD, SYN_GUARD, SYN_LIFE, 0, SYN_FROST, SYN_BLAST, SYN_PIERCE, SYN_SHOCK, SYN_FIRE};
// ships: default crimson frost emerald golden void inferno spectral
inline constexpr unsigned kSynSkin[kSkinCount] = {0, SYN_FIRE, SYN_FROST, SYN_LIFE, SYN_PIERCE, SYN_GRAV, SYN_FIRE | SYN_BLAST, SYN_SHOCK};
inline constexpr float kSynCooldown = .5f, kSynCapFrac = .25f;  // per-enemy reaction cooldown; one reaction deals at most 25% of the enemy's max HP
inline constexpr int kSynPerFrame = 6;
// named combos: bit index = id. needs: weapon (secondary) index list, relic index list, companion, skin; -1 = not needed.
enum SynCombo { SC_DEEPFREEZE, SC_STORMNET, SC_BARRAGE, SC_PHOENIX, SC_BLOODBANK, SC_HORIZON, SC_MARKSMAN, SC_IRONWALL, kSynComboCount };
}  // namespace neon
