#include "Renderer.h"

#include <android/log.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace neon {

namespace {
constexpr const char* TAG = "NeonRiftNative";

const char* kVertexSrc = R"(#version 300 es
layout(location=0) in vec2 p; uniform vec2 o; uniform vec2 s;
void main(){gl_Position=vec4(p*s+o,0.0,1.0);})";

const char* kFragmentSrc = R"(#version 300 es
precision mediump float; uniform vec4 c; out vec4 color;
void main(){color=c;})";

GLuint compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024] = {};
        glGetShaderInfoLog(s, 1023, nullptr, log);
        __android_log_print(ANDROID_LOG_ERROR, TAG, "shader %s", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}
}  // namespace

bool Renderer::init() {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glClearColor(.012f, .016f, .04f, 1);

    GLuint vs = compile(GL_VERTEX_SHADER, kVertexSrc), fs = compile(GL_FRAGMENT_SHADER, kFragmentSrc);
    if (!vs || !fs) return false;
    program_ = glCreateProgram();
    glAttachShader(program_, vs);
    glAttachShader(program_, fs);
    glLinkProgram(program_);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(program_, GL_LINK_STATUS, &ok);
    if (!ok) { program_ = 0; return false; }

    std::vector<float> v{0, 0};
    for (int i = 0; i <= 32; i++) {
        const float a = 2 * kPi * i / 32;
        v.push_back(std::cos(a));
        v.push_back(std::sin(a));
    }
    glGenBuffers(1, &vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    offset_ = glGetUniformLocation(program_, "o");
    scale_ = glGetUniformLocation(program_, "s");
    color_ = glGetUniformLocation(program_, "c");
    return true;
}

// Draws a filled disc. Position is in NDC-like world units; radius is in pixels.
void Renderer::circle(const Game& g, float x, float y, float radiusPx, float r, float gr, float b) {
    glUniform2f(offset_, x, y);
    glUniform2f(scale_, 2 * radiusPx / g.width, 2 * radiusPx / g.height);
    glUniform4f(color_, r, gr, b, 1);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 34);
    glDisableVertexAttribArray(0);
}

void Renderer::drawJoystick(const Game& g) {
    const JoystickGeometry joy = g.joystick();
    float ox = 0, oy = 0;
    if (g.touchActive) {
        ox = std::clamp(g.touchX - joy.cx, -joy.maxTravel, joy.maxTravel);
        oy = std::clamp(g.touchY - joy.cy, -joy.maxTravel, joy.maxTravel);
        const float m = std::hypot(ox, oy);
        if (m > joy.maxTravel) { ox *= joy.maxTravel / m; oy *= joy.maxTravel / m; }
    }
    const float jx = 2.0f * joy.cx / g.width - 1.0f, jy = 1.0f - 2.0f * joy.cy / g.height;
    circle(g, jx, jy, joy.size * .5f, .025f, .105f, .145f);
    circle(g, jx, jy, joy.size * .5f - 2.0f * g.density, .012f, .025f, .055f);
    circle(g, 2.0f * (joy.cx + ox) / g.width - 1.0f, 1.0f - 2.0f * (joy.cy + oy) / g.height, joy.nub * .5f, .10f, .48f, .58f);
}

void Renderer::drawHud(const Game& g) {
    const float hudY = .91f;
    const float hudStart = -((float)g.width / g.height) + 24.0f * 2.0f / g.height;
    for (int i = 0; i < 10; i++) {
        const bool filled = g.playerHp > (float)i * 10.0f;
        circle(g, hudStart + (float)i * 13.0f * 2.0f / g.height, hudY, 4.5f,
               filled ? .12f : .16f, filled ? .95f : .20f, filled ? .72f : .24f);
    }
    if (g.boss.active) {
        const float totalWidth = 220.0f * 2.0f / g.height, left = -totalWidth * .5f;
        for (int i = 0; i < 20; i++) {
            const bool filled = g.boss.hp > g.boss.maxHp * (float)i / 20.0f;
            circle(g, left + (float)i * (totalWidth / 20.0f) + totalWidth / 40.0f, .91f, 3.5f,
                   filled ? 1.0f : .18f, filled ? .10f : .12f, filled ? .32f : .18f);
        }
    }
}

void Renderer::render(const Game& g) {
    glClear(GL_COLOR_BUFFER_BIT);
    if (!program_ || !vbo_) return;
    glUseProgram(program_);

    for (auto& e : g.enemies) {
        const EnemyDef& d = kEnemyDefs[e.type];
        circle(g, e.x, e.y, e.r, d.cr, d.cg, d.cb);
    }
    for (auto& b : g.bullets)
        circle(g, b.x, b.y, b.r, b.enemy ? 1.0f : .25f, b.enemy ? .12f : .92f, b.enemy ? .16f : 1.0f);
    if (g.boss.active) {
        circle(g, g.boss.x, g.boss.y, g.boss.r, 1.0f, .12f, .42f);
        circle(g, g.boss.x, g.boss.y, g.boss.r * .72f, .22f, .04f, .24f);
        circle(g, g.boss.x, g.boss.y, g.boss.r * .22f, 1.0f, .55f, .18f);
    }
    const CompanionDef& comp = kCompanions[g.companionIndex];
    circle(g, g.playerX + std::cos(g.companionAngle) * comp.orbit * 2 / g.height,
           g.playerY + std::sin(g.companionAngle) * comp.orbit * 2 / g.height, 9, comp.cr, comp.cg, comp.cb);
    circle(g, g.playerX, g.playerY, 16, g.hitTimer > 0 ? 1.0f : .08f, g.hitTimer > 0 ? .22f : .88f, 1.0f);

    drawJoystick(g);
    drawHud(g);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glUseProgram(0);
}

}  // namespace neon
