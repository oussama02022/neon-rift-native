#pragma once
// Biomes ported from BIOMES / BIOME_CONFIG in js/core/config.js: a new one every 10 waves.
namespace nr {
struct Rgb { float r,g,b; };
constexpr Rgb hexRgb(unsigned v){return {((v>>16)&255)/255.0f,((v>>8)&255)/255.0f,(v&255)/255.0f};}
inline Rgb mixRgb(Rgb a,Rgb b,float t){return {a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t};}
enum class Mote { Drift, Rise, Fall, Pulse, Orbit };
enum class Landmark { Planet, Sun, Moon, Hole };
struct BiomeDef { const char* id; Rgb inner,outer,star,accent; Mote mote; int moteCount; float moteSpeed;
                  Landmark lm; float lmX,lmY,lmR; Rgb lmCol; };
constexpr int BIOME_COUNT=5, WAVES_PER_BIOME=10;
constexpr float BIOME_TRANSITION=1.2f; // seconds
constexpr BiomeDef BIOMES[BIOME_COUNT]={
 {"rift",    hexRgb(0x101936),hexRgb(0x03040a),hexRgb(0x9eeaff),hexRgb(0x52f7ff),Mote::Drift,12,.15f,Landmark::Planet,.88f,.02f,.34f,hexRgb(0x8a7dff)},
 {"volcanic",hexRgb(0x2a0f08),hexRgb(0x0a0302),hexRgb(0xffb380),hexRgb(0xff5c33),Mote::Rise, 18,.40f,Landmark::Sun,   .12f,.10f,.24f,hexRgb(0xff5a2a)},
 {"frozen",  hexRgb(0x0d1f2a),hexRgb(0x030810),hexRgb(0xffffff),hexRgb(0xa0d8ff),Mote::Fall, 20,.30f,Landmark::Moon,  .10f,.08f,.30f,hexRgb(0xdff2ff)},
 {"toxic",   hexRgb(0x0a1f0d),hexRgb(0x020803),hexRgb(0xb8ffcc),hexRgb(0x7dffb0),Mote::Pulse,14,.20f,Landmark::Planet,.86f,.08f,.30f,hexRgb(0xd6ff7a)},
 {"void",    hexRgb(0x1a0a2a),hexRgb(0x05010a),hexRgb(0xd0b8ff),hexRgb(0x9b6cff),Mote::Orbit,16,.50f,Landmark::Hole,  .86f,.10f,.34f,hexRgb(0xff6ad8)}};
inline int biomeIndexForWave(int wave){if(wave<1)wave=1;return ((wave-1)/WAVES_PER_BIOME)%BIOME_COUNT;}
}
