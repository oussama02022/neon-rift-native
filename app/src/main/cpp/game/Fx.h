// Visual effects state: biome background, particles, rings, screen shake and flashes.
// GL-free so it can be unit tested. Consumes Game::events once per frame.
#pragma once

#include <vector>

#include "Biome.h"
#include "Game.h"

namespace neon {

// Per-weapon bullet look (colours from WEAPONS[].color in config.js).
struct WeaponFx {
    Rgb color;
    float streak;  // streak length in units of bullet speed (seconds)
    float glow;    // glow radius multiplier
    float width;   // streak half-width multiplier
};
inline constexpr WeaponFx kWeaponFx[kWeaponCount] = {
    {hexRgb(0xff9f43), .020f, 2.6f, 1.0f},  // shotgun
    {hexRgb(0xff6ec7), .030f, 2.4f, .8f},   // smg
    {hexRgb(0xff3300), .010f, 3.6f, 1.6f},  // flame
    {hexRgb(0x52f7ff), .060f, 3.0f, .6f},   // railgun
    {hexRgb(0xa0d8ff), .025f, 3.0f, 1.0f},  // cryo
    {hexRgb(0xff4d6d), .035f, 3.2f, 1.2f},  // rocket
    {hexRgb(0xa78bfa), .015f, 3.0f, 1.4f},  // disc
    {hexRgb(0xffe66d), .030f, 3.0f, .8f},   // chain
    {hexRgb(0x00ffaa), .025f, 2.8f, 1.0f},  // swarm
    {hexRgb(0x4dffb8), .012f, 2.8f, 1.3f},  // grenade
    {hexRgb(0x9b6cff), .070f, 3.2f, .6f},   // sniper
    {hexRgb(0xff00ff), .050f, 4.0f, 1.0f}}; // rift

inline constexpr Rgb kCompanionColors[kCompanionCount] = {
    hexRgb(0x7dffb0), hexRgb(0x52f7ff), hexRgb(0xffd166), hexRgb(0xff5c9a), hexRgb(0x4d9fff), hexRgb(0xff4d6d),
    hexRgb(0xa0d8ff), hexRgb(0x9be7ff), hexRgb(0xff9f43), hexRgb(0xc77dff), hexRgb(0xffe66d), hexRgb(0xff6a2b)};

struct Particle {
    float x, y, vx, vy;      // world units (y up, 1 = half screen height)
    float life, maxLife;
    float size, grow;        // px, px/s
    float r, g, b;
    float drag;
    bool ring;               // expanding shockwave ring instead of a glow dot
};

struct BgStar { float u, v, size, phase, speed; int layer; };       // u,v in [0,1)
struct BgMote { float u, v, size, phase, angle, radius; };

class Fx {
public:
    Fx();
    void reset(const Game& g);
    void update(float dt, Game& g);  // consumes and clears g.events

    // --- read by Renderer ---
    float time = 0;
    int lastShotKind = 0; float lastShotAim = 0;  // kind of the latest Shot and its aim angle (muzzle effects)
    float lastShot = -10;                     // fx.time of the latest Shot event (lifeFX muzzle flash / recoil)
    // juice.js hitStop(ms): a short freeze of the simulation (player hit 45 ms, elite kill 60 ms, boss kill 140 ms; the longest wins).
    // The JNI frame loop skips the simulation while this is > 0 and counts it down with real time (main.js `_hitStopUntil`).
    float hitStop = 0;
    unsigned sfx = 0;  // sound bits (shoot,hit,die,xp,level,hurt,bossSpawn,bossDie); polled by Kotlin
    std::vector<Particle> particles;
    std::vector<BgStar> stars;
    size_t particleCap = 700;   // fixed visual budget (set by native-lib.cpp; owner 40 removed auto-quality)
    float starFraction = 1.0f;  // share of the background stars drawn (quality budget)
    std::vector<BgMote> motes;

    int biomeIndex = 0;
    int prevBiomeIndex = 0;  // biome we are fading away from
    float biomeBlend = 1;    // 0 -> previous biome, 1 -> current
    Rgb inner{}, outer{}, star{}, accent{}, moteColor{};
    MoteKind moteKind = MoteKind::Drift;
    float moteSpeed = .15f;
    // polish.js polishBossDeath: coloured screen flash (650 ms) + 9 delayed bursts 130 ms apart with a decaying shake
    struct BossBurst { float delay, x, y; Rgb col; int n; float speed, shake; };
    std::vector<BossBurst> bossBursts;
    Rgb pFlashCol{1, 1, 1};
    float wpT = 0;     // weaponProcs.js status particle timer (s.fx, 0.12 s)
    float pFlash = 0;  // seconds left of the 0.65 s flash
    struct BgLight { float x, y, t0, r, g, b, k; };  // world-space light flash from an explosion that lights the background fog/nebula
    std::vector<BgLight> bgLights;
    float biomeFlash = 0;    // 0..1 flash on biome change

    float shakeScale = 1;  // setting: 0..1 multiplier on the visible shake
    float shake = 0, shakeX = 0, shakeY = 0;  // NDC offset
    float damageFlash = 0;                    // red vignette pulse
    float lowHp = 0;                          // 0..1 red pulse when HP is low
    float waveBanner = 0;                     // seconds left for "wave N" accent pulse
    int bannerWave = 0;

private:
    void burst(const Game& g, float x, float y, int n, float speedPx, float size, Rgb c, float life);
    void ring(float x, float y, float sizePx, float growPx, Rgb c, float life);
    void applyBiome(int index, bool animate);
    float frand();
    float frand(float a, float b) { return a + (b - a) * frand(); }

    int prevIndex_ = 0;
    float trailAcc_ = 0;
    float lastPX_ = 0, lastPY_ = 0;
    Rgb fromInner_{}, fromOuter_{}, fromStar_{}, fromAccent_{}, fromMote_{};
    unsigned rng_ = 2463534242u;
};

}  // namespace neon
