// Static game data tables ported from js/core/config.js.
// Pure data: no GL, no Android. Safe to compile on the host for tests.
#pragma once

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

enum EnemyType { CHASER, SPEEDER, SWARM, SHOOTER, TANK, BOMBER, SPLITTER, BERSERKER, SNIPER, ORBITER, kEnemyTypeCount };

struct EnemyDef {
    float r, hp, hpW, speed, spW, touch, bullet;
    int unlock, weight;
    float cr, cg, cb;
    bool ranged;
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
    {13, 45, 7, 78, 1.8f, 3, 0, 1, 5, .32f, .95f, 1.0f, false},
    {10, 28, 4, 155, 2.2f, 2, 0, 2, 4, .30f, 1.0f, .72f, false},
    {8, 18, 3, 105, 2, 2, 0, 3, 3, .32f, .95f, 1.0f, false},
    {15, 65, 9, 62, 1, 3, 8, 4, 1, .78f, .49f, 1.0f, true},
    {26, 200, 22, 40, .6f, 7, 0, 6, 2, 1.0f, .62f, .26f, false},
    {16, 55, 6, 95, 1.5f, 5, 0, 8, 1, 1.0f, .30f, .20f, false},
    {18, 85, 9, 70, 1, 3, 0, 11, 2, 1.0f, .82f, .40f, false},
    {15, 60, 6, 72, 1.2f, 4, 0, 5, 2, 1.0f, .48f, .05f, false},
    {16, 50, 6, 48, .8f, 4, 15, 14, 1, 1.0f, .30f, .43f, true},
    {14, 60, 6, 120, 1.5f, 3, 10, 18, 1, .60f, .42f, 1.0f, true}};

}  // namespace neon
