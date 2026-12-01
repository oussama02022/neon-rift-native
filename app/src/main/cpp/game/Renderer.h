// OpenGL ES 3 renderer. Reads Game state, never mutates it.
#pragma once

#include <GLES3/gl3.h>

#include "Game.h"

namespace neon {

class Renderer {
public:
    bool init();                    // call on the GL thread after context (re)creation
    void render(const Game& game);  // one frame

private:
    void circle(const Game& g, float x, float y, float radiusPx, float r, float gr, float b);
    void drawJoystick(const Game& g);
    void drawHud(const Game& g);

    GLuint program_ = 0, vbo_ = 0;
    GLint offset_ = -1, scale_ = -1, color_ = -1;
};

}  // namespace neon
