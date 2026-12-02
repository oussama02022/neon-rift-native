// Biome definitions ported from BIOMES / BIOME_CONFIG in js/core/config.js.
#pragma once

namespace neon {

struct Rgb { float r, g, b; };
constexpr Rgb hexRgb(unsigned v) { return {((v >> 16) & 255) / 255.0f, ((v >> 8) & 255) / 255.0f, (v & 255) / 255.0f}; }
inline Rgb mix(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }

enum class MoteKind { Drift, Rise, Fall, Pulse, Orbit };

struct BiomeDef {
    const char* id;
    Rgb inner, outer, star, accent, mote;
    MoteKind moteKind;
    int moteCount;
    float moteSpeed;
};

inline constexpr int kBiomeCount = 5;
inline constexpr int kWavesPerBiome = 10;
inline constexpr float kBiomeTransition = 1.2f;  // seconds (BIOME_CONFIG.transitionDur)

inline constexpr BiomeDef kBiomes[kBiomeCount] = {
    {"rift",     hexRgb(0x101936), hexRgb(0x03040a), hexRgb(0x9eeaff), hexRgb(0x52f7ff), hexRgb(0x52f7ff), MoteKind::Drift, 12, .15f},
    {"volcanic", hexRgb(0x2a0f08), hexRgb(0x0a0302), hexRgb(0xffb380), hexRgb(0xff5c33), hexRgb(0xff9f43), MoteKind::Rise,  18, .40f},
    {"frozen",   hexRgb(0x0d1f2a), hexRgb(0x030810), hexRgb(0xffffff), hexRgb(0xa0d8ff), hexRgb(0xffffff), MoteKind::Fall,  20, .30f},
    {"toxic",    hexRgb(0x0a1f0d), hexRgb(0x020803), hexRgb(0xb8ffcc), hexRgb(0x7dffb0), hexRgb(0x7dffb0), MoteKind::Pulse, 14, .20f},
    {"void",     hexRgb(0x1a0a2a), hexRgb(0x05010a), hexRgb(0xd0b8ff), hexRgb(0x9b6cff), hexRgb(0x9b6cff), MoteKind::Orbit, 16, .50f}};

inline int biomeIndexForWave(int wave) {
    if (wave < 1) wave = 1;
    return ((wave - 1) / kWavesPerBiome) % kBiomeCount;
}

}  // namespace neon
