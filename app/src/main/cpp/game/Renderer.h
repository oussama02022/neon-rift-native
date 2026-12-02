// OpenGL ES 3 renderer. Reads Game + Fx state, never mutates it.
// Everything is drawn through one batched quad pipeline (alpha + additive passes).
#pragma once

#include <GLES3/gl3.h>

#include <vector>

#include "Fx.h"
#include "Game.h"
#include "Settings.h"

namespace neon {

struct Col { float r, g, b, a; };

class Renderer {
public:
    void setAtlas(GLuint tex) { atlas_ = tex; }   // 7x7 sprite atlas built by Kotlin (cells: 0-17 enemies, 18 player, 19-38 bosses)
    bool init();                                  // call on the GL thread after context (re)creation
    void render(const Game& game, const Fx& fx, Settings& settings, bool settingsOpen);  // one frame

private:
    // --- batching (all coordinates in screen pixels, origin top-left) ---
    void setMode(bool additive);
    void flush();
    void push(float px, float py, float u, float v, float kind, Col c);
    void quad(float cx, float cy, float hx, float hy, float ang, float kind, Col c, bool additive);
    void disc(float cx, float cy, float radius, Col c, bool additive = false) { quad(cx, cy, radius, radius, 0, 0, c, additive); }
    void glow(float cx, float cy, float radius, Col c) { quad(cx, cy, radius, radius, 0, 1, c, true); }
    void ringShape(float cx, float cy, float radius, Col c, bool additive = true) { quad(cx, cy, radius, radius, 0, 2, c, additive); }
    void sprite(int cell, float cx, float cy, float half, float ang, Col c, bool additive = false) { quad(cx, cy, half, half, ang, 5.0f + (float)cell, c, additive); }
    void rect(float x0, float y0, float x1, float y1, Col c00, Col c10, Col c11, Col c01, bool additive);

    // --- scene ---
    void toPx(const Game& g, float wx, float wy, float& px, float& py) const;
    void drawBackground(const Game& g, const Fx& fx);
    void drawLandmark(const Game& g, const Fx& fx, int biome, float alpha);
    void drawWorld(const Game& g, const Fx& fx);
    void drawBoss(const Game& g, const Fx& fx);
    void drawOrbs(const Game& g, const Fx& fx);
    void drawBullets(const Game& g, const Fx& fx);
    void drawParticles(const Game& g, const Fx& fx);
    void drawOverlays(const Game& g, const Fx& fx);
    void drawJoystick(const Game& g, const Fx& fx);
    void drawHud(const Game& g, const Fx& fx);
    void drawSettings(Settings& settings);

    GLuint program_ = 0, vbo_ = 0;
    GLint offsetU_ = -1, texU_ = -1;
    GLuint atlas_ = 0;
    std::vector<float> verts_;
    bool additive_ = false;
    int vw_ = 1, vh_ = 1;
};

}  // namespace neon
