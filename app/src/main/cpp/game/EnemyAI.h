// State of the tactical AI layer (js/entities/enemyAI.js, "NR_AI"): player-style reader, melee director, boss brain.
// The logic lives in EnemyAI.cpp as Game members. Positions here are pixels, times are milliseconds of game time
// (the JS used performance.now()).
#pragma once

#include <unordered_map>
#include <vector>

namespace neon {

struct Enemy;

enum class AiStyle : int { Mixed, Still, Hugger, Circler, Kiter, Zigzag };

struct AiSample { float x, y, vx, vy; bool th; float tx, ty; };  // one reader sample (every 0.1 s)

// Per-enemy director data (enemy._ai in JS)
struct AiEnemy {
    bool init = false;
    int flank = 0;               // -1 / 0 / +1 side to flank from
    bool token = true;           // attack token: only the nearest K melee enemies press, the rest circle
    float d2 = 0;                // squared distance to the player (px^2)
    int orb = 1;                 // circling direction while waiting for a token
    float dodgeCd = 0, dodgeT = 0, sx = 0, sy = 0;  // ranged dodge (px direction of the sidestep)
    bool lockOn = false;         // dasher: dash direction locked at the end of the wind-up
    float lockX = 0, lockY = 0;
};

// Boss brain (boss._brain in JS)
struct AiBrain {
    bool valid = false;
    int base = 0, cur = 0;       // BossPat ids; kAiZone for the ring-of-mines pseudo pattern
    double moveUntil = 0, confusedUntil = 0, sideUntil = 0, sideCd = 0, zoneCd = 0, confCd = 0;
    std::vector<int> hist;       // last 4 picks
    float L[24] = {};            // learned weight per pattern (0 = untouched = 1)
    int hits = 0;
    int committed = -1;          // style the current pick counters, -1 none
    float sx = 0, sy = 0, scanAcc = 0;
};

struct AiState {
    bool enabled = true;
    double now = 0;              // ms of game time
    // reader
    std::vector<AiSample> buf;
    float acc = 0;
    AiStyle style = AiStyle::Mixed, pending = AiStyle::Mixed;
    int pendingN = 0;
    float since = 0, h = 0, hEff = 0, omega = 0, bias = 0, zig = 0, speedNorm = 0, avgDist = 9999;
    float vx = 0, vy = 0;        // smoothed player velocity (px/s)
    double mercyUntil = 0;
    float lastX = 0, lastY = 0, hp0 = 0;
    bool havePos = false;
    bool touchHit = false;       // set by contact damage sites: the next hp loss counts as a touch hit
    // director
    float K = 6;
    double lastRangedFire = -1e9;  // JS: performance.now() is already large at the start
    int nextFlank = 1;
    std::unordered_map<int, std::vector<Enemy*>> grid;
    AiBrain brain;
};

}  // namespace neon
