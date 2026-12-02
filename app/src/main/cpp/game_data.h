#pragma once
// Values copied from the original game: js/core/config.js, js/entities/player.js, enemy.js, enemyExtra.js.
// All distances are in density-independent pixels (the original's CSS pixels).
namespace nr {
constexpr float PI = 3.14159265358979323846f;
constexpr float PLAYER_R = 16, PLAYER_SPEED = 245, PLAYER_HP = 100;
constexpr float PISTOL_DMG = 18, PISTOL_INTERVAL = .5f, PISTOL_RANGE = 600, PISTOL_SPEED = 650;
constexpr float PISTOL_LIFE = 1.2f, PISTOL_R = 4, CRIT_CHANCE = .08f, CRIT_MUL = 1.5f;
constexpr float MAX_ENEMY_SPEED = PLAYER_SPEED * .8f;
constexpr int MAX_ENEMIES = 80;
constexpr float DASH_DIST = 210, DASH_TIME = .36f, DASH_COOLDOWN = 10, DASH_INVULN = 2;
// Enemy "val" (XP per orb), same order as Type.
constexpr float ENEMY_XP[] = {10,12,5,17,25,18,15,16,22,16,22,18,35,20,20,24,24,32};
constexpr float XP_BASE = 80, XP_MULT = 1.13f, XP_LINEAR_STEP = 300, MAGNET = 90;
constexpr int XP_LINEAR_AFTER = 30;
// Permanent upgrades ported so far, with the original per-level steps and caps.
enum Upgrade { U_RATE, U_DAMAGE, U_SPEED, U_HP, U_MULTI, U_MAGNET, U_CRIT, U_CRITDMG, U_GIANT,
               U_DURATION, U_PIERCE, U_LIFESTEAL, U_EXPLOSIVE, U_HOMING, U_REGEN, U_XPBOOST, UPGRADE_COUNT };
constexpr int UPGRADE_MAX[UPGRADE_COUNT] = {6,9,11,18,3,18,7,10,3, 6,5,3,5,5,5,5};
// Temporary powers (original POWER_* upgrades): their level resets when the timer runs out.
constexpr bool UPGRADE_TEMP[UPGRADE_COUNT] = {0,0,0,0,0,0,0,0,0, 0,1,1,1,1,1,1};
constexpr float TEMP_BASE_DURATION = 30, TEMP_DURATION_STEP = 10;

enum Type { CHASER, SPEEDER, SWARM, SHOOTER, TANK, BOMBER, SPLITTER, BERSERKER, SNIPER, ORBITER,
            HEALER, GHOST, ELITE, DASHER, MINELAYER, VORTEX, LANCER, HIVE, TYPE_COUNT };
struct EnemyDef { float r,hp,hpW,speed,spW,touch,bullet; int unlock,weight; float cr,cg,cb; bool ranged; };
constexpr EnemyDef ENEMIES[TYPE_COUNT] = {
 {13,45,7,78,1.8f,3,0,1,5,.32f,.97f,1.0f,false},   // chaser
 {10,28,4,155,2.2f,2,0,2,4,.30f,1.0f,.72f,false},  // speeder
 {8,18,3,105,2,2,0,3,3,.32f,.97f,1.0f,false},      // swarm
 {15,65,9,62,1,3,8,4,1,.78f,.49f,1.0f,true},       // shooter
 {26,200,22,40,.6f,7,0,6,2,1.0f,.62f,.26f,false},  // tank
 {16,55,6,95,1.5f,5,0,8,1,1.0f,.36f,.20f,false},   // bomber
 {18,85,9,70,1,3,0,11,2,1.0f,.82f,.40f,false},     // splitter
 {15,60,6,72,1.2f,4,0,5,2,1.0f,.48f,0,false},      // berserker
 {16,50,6,48,.8f,4,15,14,1,1.0f,.30f,.43f,true},   // sniper
 {14,60,6,120,1.5f,3,10,18,1,.61f,.42f,1.0f,true}, // orbiter
 {14,75,8,55,.8f,2,0,23,1,.49f,1.0f,.69f,false},   // healer
 {14,55,6,65,1,4,0,29,1,1.0f,1.0f,1.0f,false},     // ghost
 {20,150,16,88,1.5f,5,0,36,1,1.0f,0,1.0f,false},   // elite
 {15,70,7,70,1,6,0,44,1,1.0f,.43f,.78f,false},     // dasher
 {15,60,6,58,.8f,3,18,9,1,1.0f,.70f,0,true},       // minelayer
 {17,90,10,50,.8f,3,0,13,1,.48f,.36f,1.0f,false},  // vortex
 {15,70,7,55,.8f,4,14,17,1,1.0f,.18f,.39f,true},   // lancer
 {24,170,18,36,.5f,5,0,21,1,.24f,1.0f,.64f,false}, // hive
};
// Secondary weapon catalog copied from js/core/config.js (12 source definitions).
struct WeaponDef { const char* id; float interval,damage,speed,life,radius; int pellets,charges; float chargeTime,spread; };
const WeaponDef weapons[12]={
 {"shotgun",.70f,22,550,.55f,6,5,8,1.8f,.45f},
 {"smg",.10f,7,900,.60f,3,1,30,.4f,.12f},
 {"flame",.12f,5,400,.80f,8,1,20,.8f,.18f},
 {"railgun",1.5f,150,2500,.80f,4,1,6,2.8f,0},
 {"cryo",.70f,22,500,1.2f,6,1,10,1.6f,.10f},
 {"rocket",1.2f,70,420,3.0f,9,1,6,3.2f,0},
 {"disc",.9f,38,600,2.5f,6,1,6,3.0f,0},
 {"chain",.6f,50,700,.4f,5,1,5,3.5f,0},
 {"swarm",1.4f,26,500,2.5f,5,5,5,4.0f,.30f},
 {"grenade",2.0f,40,350,2.0f,8,1,5,3.8f,0},
 {"sniper",1.0f,150,1800,1.5f,4,1,4,4.5f,0},
 {"rift",2.5f,220,2000,2.0f,12,1,3,7.0f,0}
};
struct CompanionDef { const char* id; float damage,interval,range,orbit,hp; int behavior; float cr,cg,cb; };
const CompanionDef companions[12]={
 {"pixie",0,1.0f,0,55,35,0,.49f,1,.69f},{"drone",8,.8f,300,70,50,1,.32f,.95f,1},
 {"firefly",5,.4f,250,60,40,2,1,.82f,.40f},{"medic",0,3.5f,0,50,40,3,1,.36f,.60f},
 {"aegis",0,.4f,0,65,70,4,.30f,.62f,1},{"bat",12,.6f,130,85,45,5,1,.30f,.43f},
 {"wolf",25,1.2f,90,100,100,5,.63f,.85f,1},{"frost",18,3.8f,215,75,70,6,.60f,.90f,1},
 {"mortar",42,2.2f,400,80,70,7,1,.62f,.26f},{"owl",12,.6f,450,90,60,1,.78f,.49f,1},
 {"tesla",16,1.6f,280,70,55,8,1,.90f,.43f},{"phoenix",70,5,460,95,90,9,1,.42f,.17f}
};
}
