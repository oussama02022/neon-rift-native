// OpenGL ES 3 renderer. Reads Game + Fx state, never mutates it.
// Everything is drawn through one batched quad pipeline (alpha + additive passes).
#pragma once

#include <GLES3/gl3.h>

#include <unordered_map>
#include <vector>

#include "Fx.h"
#include "Game.h"
#include "render/Texture.h"

namespace neon {

struct Col { float r, g, b, a; };

class Renderer {
public:
    bool init();                                  // call on the GL thread after context (re)creation
    /// glClear of the frame. Kept OUT of render(): on Android the first GL call after eglSwapBuffers blocks until the compositor hands back a buffer
    /// (~11 ms measured on device = a vsync wait), and the caller must not be holding the game mutex while it waits.
    void clearFrame() { glClear(GL_COLOR_BUFFER_BIT); }
    void render(const Game& game, const Fx& fx);  // one frame (call clearFrame() first)
    /// Perf probe of the last frame (shown by the owner's on-screen overlay): ms inside flush() (buffer upload + draw submit), ms building vertices, vertices, draw calls.
    double perfFlushMs = 0, perfBuildMs = 0; int perfVerts = 0, perfDraws = 0; float perfOver = 0; double perfClearMs = 0, perfF[3] = {0, 0, 0};  // glClear time and the first three flush() times of the frame  // perfOver: summed triangle area / screen area (1.0 = every pixel shaded once)
    void setSkin(int idx) { skinIdx_ = idx; }
    void setAtlas(GLuint tex, int cellsPerRow) { atlas_ = tex; atlasN_ = cellsPerRow; }  // sprite atlas made by Kotlin
    // high-resolution boss atlas (cells 0..7 = boss_<id> bodies, 8..15 = bossorn_<id> layers, 512 px); mask bit i = cell i is filled
    // visual-25d: lit-sprite atlas (3 columns albedo|normal|emissive x rows assets) and quality 0 off / 1 medium / 2 high
    void setLitAtlas(GLuint tex, int rows) { litAtlas_ = tex; litRows_ = rows; }
    void setLitQuality(int q) { litQ_ = q < 0 ? 0 : (q > 2 ? 2 : q); }
    bool litOn() const { return litAtlas_ && litQ_ > 0; }
    enum LitAsset { LA_SHIP = 0, LA_TANK = 1, LA_FLOOR = 2, LA_FLOORLIT = 3, LA_COUNT = 4 };  // LA_FLOORLIT: the floor with its (fixed) lighting baked in
    void setBossAtlas(GLuint tex, int cellsPerRow, unsigned mask) { bossAtlas_ = tex; bossAtlasN_ = cellsPerRow; bossHiMask_ = tex ? mask : 0; }
    TextureManager& textures() { return textures_; }  // PNG/atlas textures (B1)

private:
    // --- batching (all coordinates in screen pixels, origin top-left) ---
    void setMode(bool additive);
    void flush();
    void push(float px, float py, float u, float v, float kind, Col c);
    void flapMesh(float cx, float cy, float hx, float hy, float ang, float kind, Col c, bool additive, float flap);  // companion wing flap: flap in -1..1
    void skinMesh(float cx, float cy, float hx, float hy, float ang, float kind, Col c, bool additive, float t, float amp);  // wavy-wing grid (spectral ship)
    void quad(float cx, float cy, float hx, float hy, float ang, float kind, Col c, bool additive);
    void disc(float cx, float cy, float radius, Col c, bool additive = false) { quad(cx, cy, radius, radius, 0, 0, c, additive); }
    void glow(float cx, float cy, float radius, Col c) { quad(cx, cy, radius, radius, 0, 1, c, true); }
    void ringShape(float cx, float cy, float radius, Col c, bool additive = true) { quad(cx, cy, radius, radius, 0, 2, c, additive); }
    void sprite(int cell, float cx, float cy, float half, Col c, float ang);
    void rect(float x0, float y0, float x1, float y1, Col c00, Col c10, Col c11, Col c01, bool additive);
    // thin strokes built from flat quads (the original draws Graphics lineStyle circles/arcs)
    void line(float x0, float y0, float x1, float y1, float w, Col c, bool additive = false);
    void arc(float cx, float cy, float r, float w, float a0, float sweep, Col c, bool additive = false);
    void strokeCircle(float cx, float cy, float r, float w, Col c, bool additive = false) { arc(cx, cy, r, w, 0, 6.2831853f, c, additive); }
    // Convex/star-shaped polygon fan around (cx,cy): pts are n (x,y) pairs scaled by s and rotated by ang (B2).
    void fillPoly(float cx, float cy, const float* pts, int n, float s, float ang, Col c, bool additive = false);
    // Procedural bodies for the four enemy types that have no sprite of their own (js/entities/enemyVisuals.js ED.*).
    void drawEnemyArt(const Game& g, const Fx& fx, const Enemy& e, float px, float py, float face, Rgb c, float alpha, float spawnK, float spawnA);
    void drawEnemyShape(const Game& g, const Fx& fx, const Enemy& e, float px, float py, float face, Rgb c, float alpha);

    // --- scene ---
    void toPx(const Game& g, float wx, float wy, float& px, float& py) const;
    void drawBackground(const Game& g, const Fx& fx);
    // biomebg.js port: the background actually shown by the original (gradient, band, ribbons, stars, landmarks, signature particles, meteor)
    struct BgStar { float x0, y0, s, sp, a, ph, w, dx, dy; int L; bool accent; };
    struct BgBand { float u, off, s, a; };
    struct BgPart { int k; float x, y, s, v, ph, a, rad, len; };
    struct BgNear { float x, y, r, v; };
    struct BgGal { float a, r, s, o; };
    struct BgMeteor { bool on; float x, y, a; };
    std::vector<BgStar> bgStars_; std::vector<BgBand> bgBand_; std::vector<BgPart> bgParts_; std::vector<BgNear> bgNear_; std::vector<BgGal> bgGal_;
    BgMeteor bgMeteor_{false, 0, 0, 0};
    float bgNextM_ = 5, bgPulseT_ = 0, bgT_ = 0, bgLast_ = -1, bgCx0_ = 0, bgCy0_ = 0;
    int bgBuilt_ = -1, bgW_ = 0, bgH_ = 0;
    unsigned bgSeed_ = 1;
    float bgR() { bgSeed_ = (unsigned)(((unsigned long long)bgSeed_ * 16807ull) % 2147483647ull); return bgSeed_ / 2147483647.0f; }
    void buildBg(int scene);
    void drawBgLandmark(int idx, float t, float px, float py);
    // realismFX.js: damage smoke + sparks under low HP (enemies, boss, player). Coordinates are JS-style px (y down), camera-independent.
    struct RxPuff { float x, y, vx, vy, s, life, max; bool spark; };
    struct RxTimer { float smoke = -1, spark = -1; };
    std::vector<RxPuff> rxPuffs_;
    std::unordered_map<int, RxTimer> rxTimers_;
    float rxLast_ = -1, rxDt_ = .016f;
    unsigned rxSeed_ = 88172645u;
    float rxR() { rxSeed_ ^= rxSeed_ << 13; rxSeed_ ^= rxSeed_ >> 17; rxSeed_ ^= rxSeed_ << 5; return (rxSeed_ & 0xffffff) / 16777216.0f; }
    // lifeFX.js (player): drop shadow, dash after-images, engine glow, muzzle flash, metallic glint, wing-tip streaks
    struct LxGhost { float x, y, rot, life; };
    struct LxStreak { float x, y, vx, vy, rot, len, a, life, max; };
    std::vector<LxGhost> lxGhosts_;
    std::unordered_map<int, float> frozenFace_;
    std::unordered_map<int, std::pair<float, float>> hpSeen_;  // owner 80: uid -> (last hp, hit-flash end time) for the enemy hit flash  // enemy uid -> facing locked while frozen
    std::unordered_map<int, float> spawnSeen_;  // enemy uid -> render time first seen (spawn-in animation)
    struct DashRing { float x, y, life; };
    std::vector<DashRing> dashRings_;
    std::vector<LxStreak> lxStreaks_;
    float lxPw_ = 0, lxKick_ = 0, lxFlash_ = 0, lxGhostT_ = 0, lxAcc_ = 0, lxLast_ = -1, lxDt_ = .016f, lxLastShot_ = -10, lxPX_ = 0, lxPY_ = 0, lxVx_ = 0, lxVy_ = 0, bankS_ = 0, fwdS_ = 0;
    float flowA_ = 0, flowU_[18] = {}, flowV_[18] = {};  bool flowInit_ = false;  // flow.js speed streaks
    bool lxHavePos_ = false;
    void lxBefore(const Game& g, const Fx& fx, float ppx, float ppy, float aim, int cell, Rgb pc);
    void lxAfter(const Game& g, const Fx& fx, float ppx, float ppy, float aim, Rgb pc);
    void rxBegin(const Game& g, const Fx& fx);
    void rxDamage(int key, float jx, float jy, float r, float pct);
    void rxDrawPuffs(const Game& g);
    void ellipseStroke(float cx, float cy, float rx, float ry, float rot, float w, Col c);
    void drawWorld(const Game& g, const Fx& fx);
    void drawGroundEffects(const Game& g, const Fx& fx);  // fire patches, black holes, meteor warning + crater (under everything)
    void drawMeteorsAir(const Game& g, const Fx& fx);      // falling rock, its tail and the impact ring (above enemies)
    void drawBoss(const Game& g, const Fx& fx);
    // designed boss art (game/render/BossArt.cpp, docs/BOSS_REDESIGN_PLAN.md): body + animated parts per boss and one bullet look per boss
    static bool bossArtHas(int id);
    void bossArtTick(const Game& g, const Fx& fx);
    void drawBossArt(const Game& g, const Fx& fx, float jx, float jy, float r, float entScale, int phase, Rgb accent, float flashA);
    bool drawBossBullet(const Game& g, const Fx& fx, const Bullet& b, float px, float py);
    float baT_ = -1, baFire_ = 0, baKick_[2] = {0, 0};
    float baHp_ = -1, baHit_ = 0, baPhaseT_ = 0, baBX_ = 0, baLean_ = 0, baSpinX_ = 0;  // hit flash, phase-change wave, lean into the strafe, wind-up spin
    int baSide_ = 0, baPhase_ = 0;
    // death of a designed boss: its detached parts fly off and the hull dissolves (visual only, fed from the last drawn frame)
    struct BossDebris { float x, y, vx, vy, ang, vang, sc, vsc, life, life0, H, mir; int cell; };
    std::vector<BossDebris> baDebris_;
    bool baWasActive_ = false;
    int baLastId_ = 0;
    float baBlink_ = 0, baGhostX_ = 0, baGhostY_ = 0;  // Shadow Monarch: teleport afterimage
    float baLastX_ = 0, baLastY_ = 0, baLastH_ = 0, baLastAng_ = 0, baLastRing_ = 0, baLastFrac_ = 1, baGhost_ = 0, baDeathT_ = -1;
    Rgb baLastCol_{1, .3f, .4f};
    void bossArtDeathStep(const Game& g, const Fx& fx);
    void drawFlames(const Game& g, const Fx& fx, float ppx, float ppy, float aim, float sxk = 1.0f, float syk = 1.0f);  // playerFX.js flames(): per-skin engine plumes
    void drawPlayerSignature(const Game& g, const Fx& fx, float px, float py);
    void drawOrbs(const Game& g, const Fx& fx);
    void drawBullets(const Game& g, const Fx& fx);
    void drawParticles(const Game& g, const Fx& fx);
    void drawOverlays(const Game& g, const Fx& fx);
    void drawJoystick(const Game& g, const Fx& fx);
    void drawHud(const Game& g, const Fx& fx);

    TextureManager textures_;
    GLuint program_ = 0, vbo_ = 0;
    GLuint vboRing_[4] = {0, 0, 0, 0};  // rotated per flush so an upload never touches a buffer the GPU may still be reading
    int vboNext_ = 0;
    GLint offsetU_ = -1, texU_ = -1, nU_ = -1, tex2U_ = -1, n2U_ = -1;
    GLuint litAtlas_ = 0; int litRows_ = LA_COUNT, litQ_ = 0; GLint litU_ = -1, litPU_ = -1; float curLx_ = 0, curLy_ = 0;
    static constexpr float kLightZ = 0.72f;
    void litQuad(float cx, float cy, float hx, float hy, float ang, int asset, Col c, bool additive);
    void litShadow(float cx, float cy, float rx, float ry, float ang, float depth, float alpha);
    void drawFloor(const Game& g, float W, float H);
    GLuint bossAtlas_ = 0; int bossAtlasN_ = 0; unsigned bossHiMask_ = 0;
    GLuint atlas_ = 0;
    int atlasN_ = 0;
    float shockT_[3] = {-9, -9, -9}, shockX_[3] = {0, 0, 0}, shockY_[3] = {0, 0, 0};  // playerSignature.js dash shock rings
    bool dashPrev_ = false, dashRingPrev_ = false;
    float bossSpin_ = 0, bossSpinT_ = 0;  // accumulated rotation of the boss ornament layer (e._nvSpin)
    int skinIdx_ = 0;  // equipped skin; player sprite = cell 47+idx in the 8x8 atlas (cell 14 when the atlas is older)
    std::vector<float> verts_;
    bool additive_ = false;
    int vw_ = 1, vh_ = 1;
};

}  // namespace neon
