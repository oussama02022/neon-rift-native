#include "Renderer.h"

#include <android/log.h>

#include <algorithm>
#include <cmath>

namespace neon {

namespace {
constexpr const char* TAG = "NeonRiftNative";
constexpr int kStride = 9;  // x y | u v kind | r g b a

const char* kVertexSrc = R"(#version 300 es
layout(location=0) in vec2 a_pos;
layout(location=1) in vec3 a_uvk;
layout(location=2) in vec4 a_col;
uniform vec2 u_off;
out vec3 v_uvk; out vec4 v_col;
void main(){ v_uvk=a_uvk; v_col=a_col; gl_Position=vec4(a_pos+u_off,0.0,1.0); })";

// kind: 0 disc, 1 soft glow, 2 ring, 3 streak (head at u=+1), 4 flat/vertex colour
const char* kFragmentSrc = R"(#version 300 es
precision mediump float;
in vec3 v_uvk; in vec4 v_col; out vec4 o;
uniform sampler2D u_tex; uniform float u_n;
void main(){
  float k=v_uvk.z;
  if(k>4.5){ float cell=floor(k-4.5); float cx=mod(cell,u_n); float cy=floor(cell/u_n);
    vec2 l=clamp(v_uvk.xy*0.5+0.5,0.004,0.996); vec4 t=texture(u_tex,(vec2(cx,cy)+l)/u_n);
    o=vec4(t.rgb/max(t.a,0.001)*v_col.rgb, t.a*v_col.a); return; } vec2 uv=v_uvk.xy; float d=length(uv); float a=1.0;
  if(k<0.5){ a=1.0-smoothstep(0.84,1.0,d); }
  else if(k<1.5){ float t=clamp(1.0-d,0.0,1.0); a=t*t*t*(t*(t*6.0-15.0)+10.0); a=pow(t,2.0)*0.9+a*0.1; }
  else if(k<2.5){ a=smoothstep(0.66,0.84,d)*(1.0-smoothstep(0.92,1.0,d)); }
  else if(k<3.5){ a=smoothstep(-1.0,0.55,uv.x)*(1.0-smoothstep(0.88,1.0,uv.x))*(1.0-smoothstep(0.15,1.0,abs(uv.y))); }
  o=vec4(v_col.rgb, v_col.a*a);
})";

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

inline float frac(float v) { return v - std::floor(v); }
inline Col C(Rgb c, float a) { return {c.r, c.g, c.b, a}; }
inline Rgb scale(Rgb c, float k) { return {c.r * k, c.g * k, c.b * k}; }
inline Rgb lighten(Rgb c, float k) { return mix(c, Rgb{1, 1, 1}, k); }

// Big faint background bodies per biome (CFG landmarks from js/systems/biomebg.js).
enum class Lm { Planet, Sun, Moon, Hole };
struct Landmark { Lm type; float x, y, r; Rgb col; };
const Landmark kLandmarks[kBiomeCount] = {
    {Lm::Planet, .88f, .02f, .34f, hexRgb(0x8a7dff)}, {Lm::Sun, .12f, .10f, .24f, hexRgb(0xff5a2a)},
    {Lm::Moon, .10f, .08f, .30f, hexRgb(0xdff2ff)},   {Lm::Planet, .86f, .08f, .30f, hexRgb(0xd6ff7a)},
    {Lm::Hole, .86f, .10f, .34f, hexRgb(0xff6ad8)}};
}  // namespace

bool Renderer::init() {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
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
    if (!ok) { program_ = 0; __android_log_print(ANDROID_LOG_ERROR, TAG, "program link failed"); return false; }
    offsetU_ = glGetUniformLocation(program_, "u_off");
    texU_ = glGetUniformLocation(program_, "u_tex");
    nU_ = glGetUniformLocation(program_, "u_n");
    glGenBuffers(1, &vbo_);
    verts_.reserve(kStride * 6 * 4096);
    textures_.init();  // rebuild atlas/PNG textures after a context (re)creation
    return true;
}

// ------------------------------------------------------------------ batching
void Renderer::flush() {
    if (verts_.empty() || !program_) { verts_.clear(); return; }
    if (atlas_) { glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, atlas_); }
    glUniform1i(texU_, 0);
    glUniform1f(nU_, (float)(atlasN_ > 0 ? atlasN_ : 1));
    if (additive_) glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    else glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts_.size() * sizeof(float)), verts_.data(), GL_DYNAMIC_DRAW);
    const GLsizei stride = kStride * sizeof(float);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, (const void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (const void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, (const void*)(5 * sizeof(float)));
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(verts_.size() / kStride));
    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    verts_.clear();
}

void Renderer::setMode(bool additive) {
    if (additive != additive_) { flush(); additive_ = additive; }
}

void Renderer::push(float px, float py, float u, float v, float kind, Col c) {
    const float data[kStride] = {px / vw_ * 2.0f - 1.0f, 1.0f - py / vh_ * 2.0f, u, v, kind, c.r, c.g, c.b, c.a};
    verts_.insert(verts_.end(), data, data + kStride);
}

void Renderer::quad(float cx, float cy, float hx, float hy, float ang, float kind, Col c, bool additive) {
    if (c.a <= 0.003f) return;
    setMode(additive);
    const float ca = std::cos(ang), sa = std::sin(ang);
    static const float lx[4] = {-1, 1, 1, -1}, ly[4] = {-1, -1, 1, 1};
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    for (int i : idx) {
        const float px = cx + lx[i] * hx * ca - ly[i] * hy * sa;
        const float py = cy + lx[i] * hx * sa + ly[i] * hy * ca;
        push(px, py, lx[i], ly[i], kind, c);
    }
}

void Renderer::sprite(int cell, float cx, float cy, float half, Col c, float ang) {
    quad(cx, cy, half, half, ang, 5.0f + (float)cell, c, false);
}

void Renderer::rect(float x0, float y0, float x1, float y1, Col c00, Col c10, Col c11, Col c01, bool additive) {
    setMode(additive);
    push(x0, y0, 0, 0, 4, c00); push(x1, y0, 0, 0, 4, c10); push(x1, y1, 0, 0, 4, c11);
    push(x0, y0, 0, 0, 4, c00); push(x1, y1, 0, 0, 4, c11); push(x0, y1, 0, 0, 4, c01);
}

void Renderer::fillPoly(float cx, float cy, const float* pts, int n, float s, float ang, Col c, bool additive) {
    if (c.a <= 0.003f || n < 3) return;
    setMode(additive);
    const float ca = std::cos(ang), sa = std::sin(ang);
    for (int i = 0; i < n; i++) {
        const int j = (i + 1) % n;
        const float ax = pts[i * 2] * s, ay = pts[i * 2 + 1] * s, bx = pts[j * 2] * s, by = pts[j * 2 + 1] * s;
        push(cx, cy, 0, 0, 4, c);
        push(cx + ax * ca - ay * sa, cy + ax * sa + ay * ca, 0, 0, 4, c);
        push(cx + bx * ca - by * sa, cy + bx * sa + by * ca, 0, 0, 4, c);
    }
}

// Shapes follow ED.minelayer / ED.vortex / ED.lancer / ED.hive (body geometry, glow spots and their timing);
// shading is simplified to dark rim + body colour + light core. +x points at the player.
void Renderer::drawEnemyShape(const Game& g, const Fx& fx, const Enemy& e, float px, float py, float face, Rgb c, float alpha) {
    (void)g;
    const float t = fx.time, R = e.r * 1.75f;
    const float ca = std::cos(face), sa = std::sin(face);
    auto at = [&](float lx, float ly, float& x, float& y) { x = px + (lx * ca - ly * sa) * R; y = py + (lx * sa + ly * ca) * R; };
    const Rgb acc = lighten(c, .55f);
    auto body = [&](const float* p, int n, float s) {
        fillPoly(px, py, p, n, R * s, face, C(scale(c, .42f), alpha));
        fillPoly(px, py, p, n, R * s * .88f, face, C(c, alpha));
        fillPoly(px, py, p, n, R * s * .5f, face, C(lighten(c, .4f), alpha * .45f));
    };
    auto socket = [&](float lx, float ly, float rr) {
        float x, y; at(lx, ly, x, y);
        disc(x, y, rr * R, C({.03f, .03f, .06f}, alpha * .9f));
        disc(x, y, rr * R * .5f, C(acc, alpha));
    };
    auto spot = [&](float lx, float ly, float rr, Rgb col, float a) {
        float x, y; at(lx, ly, x, y);
        glow(x, y, rr * R * 2.0f, C(col, a * alpha));
    };
    float hexp[12];
    for (int k = 0; k < 6; k++) { hexp[k * 2] = std::cos(k * 1.0472f); hexp[k * 2 + 1] = std::sin(k * 1.0472f); }
    const float ph = e.phase;

    switch (e.type) {
    case MINELAYER: {
        static const float P[14] = {.98f, 0, .4f, -.72f, -.6f, -.88f, -.98f, -.45f, -.98f, .45f, -.6f, .88f, .4f, .72f};
        body(P, 7, 1.0f);
        float x, y;
        at(-.55f, -.45f, x, y); disc(x, y, R * .26f, C(scale(c, .6f), alpha));
        at(-.55f, .45f, x, y); disc(x, y, R * .26f, C(scale(c, .6f), alpha));
        float x0, y0, x1, y1; at(.9f, 0, x0, y0); at(-.1f, 0, x1, y1);
        quad((x0 + x1) * .5f, (y0 + y1) * .5f, std::hypot(x0 - x1, y0 - y1) * .5f, R * .06f, face, 4, C(lighten(c, .6f), alpha * .6f), false);
        socket(.35f, 0, .2f);
        const float a = .5f + .5f * std::sin(t * 5), b = .5f + .5f * std::sin(t * 5 + 3.14159f);
        spot(-.55f, -.45f, .22f, {1, .23f, .12f}, .3f + .6f * a);
        spot(-.55f, .45f, .22f, {1, .23f, .12f}, .3f + .6f * b);
        spot(.35f, 0, .24f, acc, .6f);
        break;
    }
    case VORTEX: {
        disc(px, py, R * .62f, C(scale(c, .42f), alpha));
        disc(px, py, R * .55f, C(c, alpha));
        socket(0, 0, .3f);
        const float spin = t * 3.4f + ph;
        for (int k = 0; k < 3; k++) {  // spiral arms: a = base + u*1.9, radius r*(.55 + u*.8)
            const float base = spin + k * 2.0944f;
            for (int j = 0; j <= 12; j++) {
                const float u = j / 12.0f, a = base + u * 1.9f, rr = R * (.55f + u * .8f);
                { const float gr = R * .24f * (1.0f - u * .55f); quad(px + std::cos(a) * rr, py + std::sin(a) * rr, gr, gr, 0, 1, C(c, .95f * (1.0f - u) * alpha), true); }
            }
        }
        glow(px, py, R * .52f, C({1, 1, 1}, (.6f + .3f * std::sin(t * 6)) * alpha));
        break;
    }
    case LANCER: {
        float x, y;
        {  // glowing flame behind (c.flame(-0.9,0,0.9,0.35))
            at(-.9f, 0, x, y); glow(x, y, R * .9f, C({1, .55f, .2f}, .55f * alpha));
        }
        at(1.05f, 0, x, y);  // forward plate
        quad(x, y, R * 1.25f * .5f, R * .22f * .5f, face, 4, C(lighten(c, .25f), alpha), false);
        for (int s = -1; s <= 1; s += 2) {  // two back-swept blades
            const float ba = face + s * 3.14159f * .72f;
            quad(px + std::cos(ba) * R * .475f, py + std::sin(ba) * R * .475f, R * .475f, R * .07f, ba, 4, C(scale(c, .8f), alpha), false);
        }
        static const float P[12] = {.5f, 0, .15f, -.3f, -.6f, -.55f, -.95f, 0, -.6f, .55f, .15f, .3f};
        body(P, 6, 1.0f);
        socket(-.1f, 0, .2f);
        float k = .45f;
        if (e.state == 1) k = .5f + .5f * (1.0f - std::min(1.0f, std::max(0.0f, e.timer)));
        spot(1.72f, 0, .1f + .3f * k, {1, .27f, .4f}, k);
        spot(-.1f, 0, .26f, acc, .6f);
        break;
    }
    case REAPER: {  // expansion.js designs (ED)
        static const float P[8] = {1.0f, 0, -.3f, .9f, -.6f, 0, -.3f, -.9f};
        body(P, 4, .75f);
        float x, y; at(.5f, .12f, x, y); quad(x, y, R * .43f, R * .05f, face, 4, C(lighten(c, .6f), alpha), false);
        socket(.09f, 0, .12f);
        break;
    }
    case CARRIER: {
        body(hexp, 6, .66f);
        for (int k = 0; k < 3; k++) { const float a = k * 2.0944f + 1.5708f; float x, y; at(std::cos(a) * .3f, std::sin(a) * .3f, x, y); disc(x, y, R * .08f, C(acc, alpha)); }
        socket(0, 0, .13f);
        break;
    }
    case SHOCKER: {
        disc(px, py, R * .54f, C(scale(c, .42f), alpha));
        disc(px, py, R * .47f, C(c, alpha));
        static const float Z[8] = {.09f, -.34f, -.15f, 0, .12f, .03f, -.09f, .34f};
        for (int k = 0; k < 3; k++) {
            float x0, y0, x1, y1; at(Z[k * 2], Z[k * 2 + 1], x0, y0); at(Z[k * 2 + 2], Z[k * 2 + 3], x1, y1);
            quad((x0 + x1) * .5f, (y0 + y1) * .5f, std::hypot(x1 - x0, y1 - y0) * .5f, R * .04f, std::atan2(y1 - y0, x1 - x0), 4, C({1, 1, 1}, alpha), false);
        }
        break;
    }
    case JUGGERNAUT: {
        static const float Q[8] = {.707f, .707f, -.707f, .707f, -.707f, -.707f, .707f, -.707f};
        body(Q, 4, .64f);
        for (int k = 0; k < 4; k++) { float x, y; at(Q[k * 2] * .52f, Q[k * 2 + 1] * .52f, x, y); disc(x, y, R * .05f, C(acc, alpha)); }
        socket(0, 0, .1f);
        break;
    }
    case PHANTOM: {
        static const float T[6] = {1.0f, 0, -.5f, .866f, -.5f, -.866f};
        body(T, 3, .62f);
        socket(0, 0, .15f);
        break;
    }
    case NOVABOMBER: {
        float S[32];
        for (int i = 0; i < 16; i++) { const float a = i * 3.14159265f / 8, rr = i % 2 ? .65f : 1.0f; S[i * 2] = std::cos(a) * rr; S[i * 2 + 1] = std::sin(a) * rr; }
        body(S, 16, .62f);
        socket(0, 0, .18f);
        break;
    }
    case HIVE: {
        body(hexp, 6, 1.0f);
        for (int k = 0; k < 6; k++) {  // six honeycomb cells
            const float a = k * 1.0472f + .5236f;
            float x, y; at(std::cos(a) * .58f, std::sin(a) * .58f, x, y);
            fillPoly(x, y, hexp, 6, R * .22f, face, C({0, 0, 0}, .55f * alpha));
            const float pr = .5f + .5f * std::sin(t * 3 - k * 1.0f + ph);
            glow(x, y, R * .4f, C(acc, (.25f + .7f * pr) * alpha));
        }
        fillPoly(px, py, hexp, 6, R * .3f, face, C(lighten(c, .35f), alpha));
        glow(px, py, R * .56f, C({1, 1, 1}, .7f * alpha));
        break;
    }
    default: break;
    }
}

void Renderer::toPx(const Game& g, float wx, float wy, float& px, float& py) const {
    px = vw_ * .5f + (wx - g.playerX) * vh_ * .5f;  // camera = player
    py = vh_ * .5f - (wy - g.playerY) * vh_ * .5f;
}

// ------------------------------------------------------------------ background / biome
void Renderer::drawLandmark(const Game& g, const Fx& fx, int biome, float alpha) {
    if (alpha <= .01f) return;
    const Landmark& L = kLandmarks[biome];
    const float W = (float)vw_, H = (float)vh_;
    const float r = L.r * H * .5f;
    const float x = L.x * W - g.playerX * H * .5f * .01f, y = L.y * H + g.playerY * H * .5f * .01f + r * .35f;
    const Rgb body = mix(fx.inner, L.col, .35f);
    switch (L.type) {
        case Lm::Sun:
            glow(x, y, r * 2.6f, C(L.col, alpha * .22f));
            disc(x, y, r, C(lighten(L.col, .25f), alpha * .85f));
            glow(x, y, r * 1.3f, C(lighten(L.col, .5f), alpha * .35f));
            break;
        case Lm::Moon:
            glow(x, y, r * 2.0f, C(L.col, alpha * .12f));
            disc(x, y, r, C(scale(L.col, .8f), alpha * .75f));
            disc(x + r * .3f, y - r * .2f, r * .18f, C(scale(L.col, .5f), alpha * .5f));
            disc(x - r * .35f, y + r * .25f, r * .12f, C(scale(L.col, .5f), alpha * .5f));
            break;
        case Lm::Planet:
            glow(x, y, r * 1.9f, C(L.col, alpha * .12f));
            disc(x, y, r, C(body, alpha * .8f));
            disc(x + r * .25f, y + r * .2f, r * .75f, C(scale(body, .45f), alpha * .45f));  // night side
            quad(x, y, r * 1.75f, r * .5f, -.35f, 2, C(L.col, alpha * .45f), true);
            break;
        case Lm::Hole:
            glow(x, y, r * 2.7f, C(L.col, alpha * .18f));
            quad(x, y, r * 1.6f, r * .55f, -.25f, 2, C(L.col, alpha * .55f), true);
            disc(x, y, r * .62f, C({.01f, 0, .02f}, alpha * .96f));
            ringShape(x, y, r * .7f, C(lighten(L.col, .35f), alpha * .8f));
            break;
    }
}

// ------------------------------------------------------------------ scenery.js (endless scenes SC['e:*'], same order as kBiomes)
namespace {
enum LK { L_MIST, L_DRIFT, L_RISE, L_FALL, L_BUBBLE, L_FIREFLY, L_SPARKLE, L_WISP, L_AURORA, L_RING, L_METEOR, L_FLASH, L_ROCKS };
struct SceneLayer { LK k; int n; unsigned c, c2; float a, p0, p1; };  // p0/p1: mist size range, fall vy range, meteor/flash wait range, ring grow in p0
struct SceneDef { unsigned bgInner; int count; SceneLayer layers[6]; };
const SceneDef kScenes[kBiomeCount] = {
    {0x0f1a3a, 4, {{L_MIST, 3, 0x3a9cc8, 0, .10f, 300, 520}, {L_MIST, 2, 0x7a6cff, 0, .08f, 300, 520}, {L_AURORA, 2, 0x5af0d0, 0x9a8cff, .12f, .2f, 0}, {L_DRIFT, 14, 0xbfeeff, 0, .45f, 0, 0}}},
    {0x2a0f08, 5, {{L_MIST, 3, 0xff5c33, 0, .10f, 260, 440}, {L_RISE, 20, 0xff9f43, 0xffd166, .8f, 0, 0}, {L_ROCKS, 4, 0xff7a33, 0, .62f, 0, 0}, {L_FLASH, 1, 0xff5c33, 0, .10f, 7, 12}, {L_METEOR, 1, 0xffb070, 0, 0, 3, 5.5f}}},
    {0x0d1f2a, 4, {{L_AURORA, 2, 0x4dffb8, 0xa0d8ff, .13f, .14f, 0}, {L_FALL, 26, 0xffffff, 0, .75f, 24, 52}, {L_SPARKLE, 6, 0xffffff, 0, .8f, 0, 0}, {L_METEOR, 1, 0xe0f4ff, 0, 0, 5, 9}}},
    {0x0a1f0d, 4, {{L_MIST, 4, 0x3aff7a, 0, .09f, 260, 460}, {L_BUBBLE, 10, 0x7dffb0, 0, .4f, 0, 0}, {L_FIREFLY, 10, 0xd4ff6a, 0, .9f, 0, 0}, {L_METEOR, 1, 0x9dff7a, 0, 0, 6, 10}}},
    {0x1a0a2a, 5, {{L_RING, 2, 0x9b6cff, 0, .22f, 3.2f, 0}, {L_WISP, 3, 0x6a3cff, 0, .12f, 0, 0}, {L_DRIFT, 12, 0xd0b8ff, 0, .45f, 0, 0}, {L_ROCKS, 3, 0x9b6cff, 0, .62f, 0, 0}, {L_METEOR, 1, 0xd0b8ff, 0, 0, 5, 9}}}};
}  // namespace

void Renderer::buildScenery(int biome) {
    sceneItems_.clear(); sceneMeteors_.clear();
    sceneBuilt_ = biome; sceneW_ = vw_; sceneH_ = vh_;
    const float W = (float)vw_, H = (float)vh_;
    const SceneDef& sc = kScenes[biome];
    for (int li = 0; li < sc.count; li++) {
        const SceneLayer& L = sc.layers[li];
        if (L.k == L_METEOR) { sceneMeteorWait_[0] = sceneRnd(1, L.p1); continue; }
        if (L.k == L_FLASH) { sceneFlashWait_ = sceneRnd(L.p0, L.p1); continue; }
        for (int i = 0; i < L.n; i++) {
            SceneItem it{L.k, li, sceneRnd(0, 6.28f), sceneRnd(0, W + 280), sceneRnd(0, H + 280), 0, 0, .1f, 1, 0, 0, L.a, 0, 0, 0};
            const Rgb col = hexRgb(L.c);
            it.r = col.r; it.g = col.g; it.b = col.b;
            switch (L.k) {
                case L_MIST: it.sz = sceneRnd(L.p0, L.p1); it.vx = sceneRnd(4, 12) * (sceneRnd(0, 1) < .5f ? -1.0f : 1.0f); it.f = .03f; break;
                case L_DRIFT: it.sz = sceneRnd(.12f, .3f); it.vx = sceneRnd(-9, 9); it.vy = sceneRnd(-7, 7); it.f = sceneRnd(.05f, .25f); break;
                case L_RISE: { it.sz = sceneRnd(.1f, .26f); it.vy = -sceneRnd(22, 60); it.vx = sceneRnd(-6, 6); it.f = sceneRnd(.05f, .2f);
                    if (sceneRnd(0, 1) >= .5f) { const Rgb c2 = hexRgb(L.c2 ? L.c2 : L.c); it.r = c2.r; it.g = c2.g; it.b = c2.b; } break; }
                case L_FALL: it.sz = sceneRnd(.08f, .2f); it.vy = sceneRnd(L.p0, L.p1); it.vx = 14 + sceneRnd(-6, 6); it.f = sceneRnd(.05f, .2f); break;
                case L_BUBBLE: it.sz = sceneRnd(.12f, .38f); it.vy = -sceneRnd(14, 34); it.vx = sceneRnd(-4, 4); it.f = .12f; break;
                case L_AURORA: it.y = H * (L.p0 + i * .06f); it.max = (float)(i % 2); break;
                case L_FIREFLY: it.sz = sceneRnd(.14f, .26f); it.f = sceneRnd(.05f, .2f); break;
                case L_SPARKLE: it.sz = sceneRnd(.14f, .34f); it.max = sceneRnd(.6f, 1.4f); it.f = sceneRnd(.04f, .16f); break;
                case L_RING: it.age = -sceneRnd(0, L.n * 1.2f); it.max = sceneRnd(3.2f, 4.4f); break;
                case L_ROCKS: it.sz = sceneRnd(16, 46); it.vx = sceneRnd(-8, 8); it.vy = sceneRnd(-5, 5); it.age = sceneRnd(0, 6.28f); it.max = sceneRnd(-.25f, .25f);
                    it.f = .1f + it.sz / 46 * .3f; it.ph = (float)(i % 3); break;
                case L_WISP: it.sz = sceneRnd(60, 130); it.vy = -sceneRnd(8, 20); it.f = .08f; break;
                default: break;
            }
            sceneItems_.push_back(it);
        }
    }
}

void Renderer::drawScenery(const Game& g, const Fx& fx) {
    const int biome = std::clamp(fx.biomeIndex, 0, kBiomeCount - 1);
    if (biome != sceneBuilt_ || vw_ != sceneW_ || vh_ != sceneH_) buildScenery(biome);
    float dt = fx.time - sceneLast_;
    sceneLast_ = fx.time;
    if (!(dt > 0) || dt > .1f) dt = .016f;
    sceneT_ += dt;
    const float t = sceneT_, W = (float)vw_, H = (float)vh_, M = 140.0f, WW = W + 2 * M, HH = H + 2 * M;
    const float px = g.playerX * H * .5f, py = -g.playerY * H * .5f;  // JS player coordinates in px (y down)
    auto wrapP = [&](float v, float size) { return std::fmod(std::fmod(v, size) + size, size) - M; };
    const SceneDef& sc = kScenes[biome];
    auto Cc = [&](const SceneItem& it, float a) { return C(Rgb{it.r, it.g, it.b}, a); };
    for (SceneItem& it : sceneItems_) {
        const SceneLayer& L = sc.layers[it.layer];
        float sx = 0, sy = 0;
        if (it.kind != L_AURORA && it.kind != L_RING) {
            if (it.kind == L_MIST || it.kind == L_WISP) it.x += it.vx * dt;
            sx = wrapP(it.x - px * it.f, WW); sy = wrapP(it.y - py * it.f, HH);
        }
        switch (it.kind) {
            case L_MIST: glow(sx, sy, it.sz * .5f, Cc(it, L.a * (.75f + .25f * std::sin(t * .3f + it.ph)))); break;
            case L_DRIFT:
                it.x += it.vx * dt; it.y += it.vy * dt;
                sx = wrapP(it.x - px * it.f, WW); sy = wrapP(it.y - py * it.f, HH);
                glow(sx, sy, it.sz * 32, Cc(it, L.a * (.6f + .4f * std::sin(t * 1.2f + it.ph)))); break;
            case L_RISE:
                it.y += it.vy * dt; it.x += std::sin(t * 1.3f + it.ph) * 10 * dt + it.vx * dt;
                sx = wrapP(it.x - px * it.f, WW); sy = wrapP(it.y - py * it.f, HH);
                glow(sx, sy, it.sz * 32, Cc(it, L.a * (.55f + .45f * std::sin(t * 7 + it.ph * 3)))); break;
            case L_FALL:
                it.y += it.vy * dt; it.x += (it.vx + std::sin(t * .9f + it.ph) * 10) * dt;
                sx = wrapP(it.x - px * it.f, WW); sy = wrapP(it.y - py * it.f, HH);
                glow(sx, sy, it.sz * 32, Cc(it, L.a)); break;
            case L_BUBBLE:
                it.y += it.vy * dt; it.x += std::sin(t * .8f + it.ph) * 9 * dt;
                sx = wrapP(it.x - px * it.f, WW); sy = wrapP(it.y - py * it.f, HH);
                ringShape(sx, sy, it.sz * 28, Cc(it, L.a)); break;
            case L_FIREFLY: {
                it.x += std::cos(it.ph + t * .5f) * 12 * dt; it.y += std::sin(it.ph * 1.7f + t * .4f) * 10 * dt;
                sx = wrapP(it.x - px * it.f, WW); sy = wrapP(it.y - py * it.f, HH);
                const float pl = std::pow(.5f + .5f * std::sin(t * 1.6f + it.ph * 2), 2.0f);
                glow(sx, sy, it.sz * 32, Cc(it, L.a * (.15f + .85f * pl))); break;
            }
            case L_SPARKLE: {
                const float tw = std::pow(std::max(0.0f, std::sin(t * it.max + it.ph)), 3.0f);
                if (tw > .02f) {
                    const float k = it.sz * (.6f + tw * .5f) * 30, rot = t * .2f;
                    glow(sx, sy, k * .4f, Cc(it, L.a * tw));
                    quad(sx, sy, k, .9f, rot, 1, Cc(it, L.a * tw), true);
                    quad(sx, sy, k, .9f, rot + 1.5708f, 1, Cc(it, L.a * tw), true);
                }
                break;
            }
            case L_ROCKS: {  // rockTex(color, v): 9-point jagged polygon, dark radial fill, tinted rim, 3 craters (same LCG as the original)
                it.x += it.vx * dt; it.y += it.vy * dt; it.age += it.max * dt;
                sx = wrapP(it.x - px * it.f, WW); sy = wrapP(it.y - py * it.f, HH);
                unsigned seed = ((unsigned)it.ph + 1) * 9301u;
                auto rr = [&]() { seed = (seed * 9301u + 49297u) % 233280u; return seed / 233280.0f; };
                float pts[18];
                for (int k = 0; k < 9; k++) { const float a = k / 9.0f * 6.2831853f, r = 28 + rr() * 12; pts[k * 2] = std::cos(a) * r; pts[k * 2 + 1] = std::sin(a) * r; }
                const float k = it.sz / 72.0f, al = L.a;
                fillPoly(sx, sy, pts, 9, k, it.age, C({.03f, .04f, .07f}, al));
                const float ca = std::cos(it.age), sa = std::sin(it.age);  // lit side: lighter inner polygon pushed toward the upper-left
                fillPoly(sx + (-8 * ca + 8 * sa) * k, sy + (-8 * sa - 8 * ca) * k, pts, 9, k * .62f, it.age, C({.235f, .26f, .33f}, al * .85f));
                for (int e = 0; e < 9; e++) {
                    const int e2 = (e + 1) % 9;
                    auto Wp = [&](int q, float& ox, float& oy) { ox = sx + (pts[q * 2] * ca - pts[q * 2 + 1] * sa) * k; oy = sy + (pts[q * 2] * sa + pts[q * 2 + 1] * ca) * k; };
                    float x0, y0, x1, y1; Wp(e, x0, y0); Wp(e2, x1, y1);
                    line(x0, y0, x1, y1, 2 * k * 1.0f + .6f, Cc(it, al * .5f));
                }
                for (int c2 = 0; c2 < 3; c2++) {
                    const float cx = (rr() - .5f) * 28, cy = (rr() - .5f) * 28, cr = 3 + rr() * 5;
                    disc(sx + (cx * ca - cy * sa) * k, sy + (cx * sa + cy * ca) * k, cr * k, C({0, 0, 0}, .35f * al));
                }
                break;
            }
            case L_WISP:
                it.y += it.vy * dt; it.x += std::sin(t * .4f + it.ph) * 12 * dt;
                sx = wrapP(it.x - px * it.f, WW); sy = wrapP(it.y - py * it.f, HH);
                quad(sx, sy, it.sz * .5f * .7f, it.sz * .5f * 1.3f, std::sin(t * .3f + it.ph) * .3f, 1, Cc(it, L.a * (.6f + .4f * std::sin(t * .6f + it.ph))), true); break;
            case L_AURORA: {  // wide soft ribbon (flattened glow)
                const float ax = W * .5f + std::sin(t * .1f + it.ph) * W * .2f, ay = it.y + std::sin(t * .2f + it.ph) * 14;
                const Rgb col = hexRgb(it.max > .5f && L.c2 ? L.c2 : L.c);
                quad(ax, ay, W * .8f, (2.2f + std::sin(t * .25f + it.ph) * .7f) * 16, std::sin(t * .15f + it.ph) * .12f, 1,
                     C(col, L.a * (.7f + .3f * std::sin(t * .4f + it.ph))), true);
                break;
            }
            case L_RING: {  // expanding ring at the landmark (first feature), fades quadratically
                it.age += dt;
                if (it.age > it.max) it.age = -sceneRnd(.5f, 2);
                if (it.age < 0) break;
                const float p = it.age / it.max, rr = (.2f + p * L.p0) * (std::min(W, H) / 400.0f) * 28;
                const Landmark& lm = kLandmarks[biome];
                ringShape(lm.x * W - px * .02f, lm.y * H - py * .02f, rr, Cc(it, L.a * (1 - p) * (1 - p)));
                break;
            }
            default: break;
        }
    }
    for (int li = 0; li < sc.count; li++) {  // meteors and flashes
        const SceneLayer& L = sc.layers[li];
        if (L.k == L_METEOR) {
            sceneMeteorWait_[0] -= dt;
            if (sceneMeteorWait_[0] <= 0 && sceneMeteors_.size() < 2) {
                sceneMeteorWait_[0] = sceneRnd(L.p0, L.p1);
                const float dir = sceneRnd(0, 1) < .5f ? 1.0f : -1.0f, ang = sceneRnd(.4f, .75f), spd = sceneRnd(700, 1000);
                sceneMeteors_.push_back({dir > 0 ? sceneRnd(-40, W * .6f) : sceneRnd(W * .4f, W + 40), -20, std::cos(ang) * spd * dir, std::sin(ang) * spd, 0, sceneRnd(.9f, 1.5f), sceneRnd(120, 220)});
            }
            const Rgb col = hexRgb(L.c);
            for (size_t i = sceneMeteors_.size(); i-- > 0;) {
                SceneMeteor& q = sceneMeteors_[i];
                q.life += dt; q.x += q.vx * dt; q.y += q.vy * dt;
                if (q.life > q.max || q.y > H + 40) { sceneMeteors_.erase(sceneMeteors_.begin() + i); continue; }
                const float p = q.life / q.max, a = std::min(1.0f, p * 8) * (1 - p * p) * .8f, rot = std::atan2(q.vy, q.vx);
                quad(q.x - std::cos(rot) * q.len * .5f, q.y - std::sin(rot) * q.len * .5f, q.len * .5f, 3.0f, rot, 3, C(col, a), true);
                glow(q.x, q.y, 11, C(col, a * .7f));
            }
        } else if (L.k == L_FLASH) {
            sceneFlashWait_ -= dt;
            if (sceneFlashWait_ <= 0) { sceneFlashV_ = 1; sceneFlashWait_ = sceneRnd(L.p0, L.p1); }
            if (sceneFlashV_ > .01f) {
                glow(W * .5f, H * .5f, std::max(W, H) / 20 * 32, C(hexRgb(L.c), sceneFlashV_ * sceneFlashV_ * L.a));
                sceneFlashV_ -= dt * 2.4f;
            }
        }
    }
}

void Renderer::drawBackground(const Game& g, const Fx& fx) {
    const float W = (float)vw_, H = (float)vh_, dens = H / 720.0f;
    rect(0, 0, W, H, C(fx.inner, 1), C(fx.inner, 1), C(fx.outer, 1), C(fx.outer, 1), false);
    glow(W * .5f, H * .45f, std::max(W, H) * .75f, C(fx.accent, .06f));

    // no grid: the original disabled it in v3 (engineBuildGrid is a no-op; the moving scenery replaced it)

    // landmark of the previous biome fades out while the new one fades in
    if (fx.biomeBlend < 1) drawLandmark(g, fx, fx.prevBiomeIndex, 1 - fx.biomeBlend);
    drawLandmark(g, fx, fx.biomeIndex, fx.biomeBlend);

    // three parallax star layers
    static const float par[3] = {.04f, .12f, .3f}, drift[3] = {3, 7, 13}, base[3] = {.45f, .7f, 1.0f};
    const size_t nStars = (size_t)std::ceil(fx.stars.size() * std::min(1.0f, std::max(.2f, fx.starFraction)));
    for (size_t si = 0; si < nStars && si < fx.stars.size(); si++) {
        const BgStar& s = fx.stars[si];
        const float u = frac(s.u - g.playerX * H * .5f * par[s.layer] / W);
        const float v = frac(s.v + g.playerY * H * .5f * par[s.layer] / H + fx.time * drift[s.layer] * dens / H);
        const float tw = .55f + .45f * std::sin(fx.time * s.speed + s.phase);
        const float a = base[s.layer] * tw;
        const Rgb c = s.layer == 2 ? fx.accent : (s.layer == 1 ? mix(fx.star, Rgb{1, 1, 1}, .4f) : fx.star);
        const float px = u * W, py = v * H, r = s.size * dens;
        glow(px, py, r * 3.0f, C(c, a * .35f));
        disc(px, py, std::max(.8f, r), C(lighten(c, .4f), a), true);
        if (s.layer == 2) {  // cross flare
            const float len = (3 + r * 5 * tw) * dens;
            quad(px, py, len * 2, .8f, 0, 1, C(c, a * .6f), true);
            quad(px, py, .8f, len * 2, 0, 1, C(c, a * .6f), true);
        }
    }

    // biome motes (drift / rise / fall / pulse / orbit)
    for (const BgMote& m : fx.motes) {
        const float px = m.u * W, py = m.v * H;
        const float sz = m.size * dens * (fx.moteKind == MoteKind::Pulse ? 1.0f + .6f * std::sin(m.phase) : 1.0f);
        const float a = fx.moteKind == MoteKind::Pulse ? .12f + .22f * (.5f + .5f * std::sin(m.phase))
                                                      : .30f * (.65f + .35f * std::sin(m.phase));
        glow(px, py, sz * 4.0f, C(fx.moteColor, a));
        disc(px, py, sz * .7f, C(lighten(fx.moteColor, .5f), a * 1.5f), true);
    }
    drawScenery(g, fx);
    flush();
}

// ------------------------------------------------------------------ world
void Renderer::drawBoss(const Game& g, const Fx& fx) {
    // enemyVisuals.js postBoss(): aura + sway body + pulsing core + orbiting orbs + phase dots
    if (!g.boss.active) return;
    const float t = fx.time;
    float bx, by;
    toPx(g, g.boss.x, g.boss.y, bx, by);
    const float r = g.boss.r;
    const int phase = std::max(1, g.boss.phase);
    const float ph = (float)g.boss.id * 1.7f;                       // e._nvPh (random per boss in the original)
    // BOSSES[boss.id].color from config.js; frozen bosses turn #a0d8ff; very dark colours use the violet accent()
    static const unsigned kBossCol[20] = {0xff4d6d, 0xff2233, 0x9b6cff, 0xff9f43, 0xa86bff, 0x52f7ff, 0xff2200, 0xa0d8ff, 0xffe66d, 0x4dffb8,
                                          0xc77dff, 0xff5c33, 0xe0e0ff, 0x7a7a90, 0xff00ff, 0x00ffaa, 0x66ccff, 0xff3399, 0xff0066, 0xffffff};
    const Rgb col = g.boss.frozen > 0 ? hexRgb(0xa0d8ff) : hexRgb(kBossCol[((g.boss.id % 20) + 20) % 20]);
    const Rgb accent = (.3f * col.r + .59f * col.g + .11f * col.b) * 255.0f < 70.0f ? hexRgb(0x9d7bff) : col;
    const Rgb auraCol = phase >= 3 ? Rgb{1.0f, .125f, .25f} : accent;  // '#ff2040' from phase 3
    const float aAura = (.14f + .06f * std::sin(t * 2 + ph)) * (phase >= 2 ? 1.5f : 1.0f);
    glow(bx, by, r * 3.6f, C(auraCol, aAura * 2.2f));
    if (atlas_ && atlasN_ >= 9) {  // rotating ornament layer (bossRealistic.js `orn`, spin per design; speeds up 45% per phase)
        static const float kSpin[20] = {.4f, -.3f, .55f, -.35f, .3f, .5f, -.5f, .25f, -.3f, .35f, .4f, .3f, .6f, -.45f, .5f, -.4f, .5f, .35f, .6f, -.4f};
        float dtv = t - bossSpinT_; bossSpinT_ = t;
        if (!(dtv > 0) || dtv > .1f) dtv = .016f;
        bossSpin_ += dtv * kSpin[g.boss.id % 20] * (1 + .45f * (phase - 1));
        sprite(55 + g.boss.id % 20, bx, by, r * 1.55f, C({1, 1, 1}, 1), bossSpin_);
    }
    if (atlas_) {
        sprite(15 + g.boss.id % 20, bx, by, r * 1.55f, C({1, 1, 1}, 1), std::sin(t * .9f + ph) * .05f);  // body sways +-0.05 rad
    } else {
        disc(bx, by, r, C(col, 1));
        disc(bx, by, r * .72f, C({.22f, .04f, .24f}, 1));
        disc(bx, by, r * .22f * (1 + .15f * std::sin(t * 6)), C({1.0f, .55f, .18f}, 1));
    }
    const float pulse = .5f + .5f * std::sin(t * (2.2f + phase * 1.1f) + ph);  // pulsing core
    glow(bx, by, r * .7f * (1 + .2f * pulse) * 2.2f, C(auraCol, .18f + .22f * pulse));
    const int n = 2 + phase;  // orbs circle the boss, neighbours in opposite directions
    for (int i = 0; i < n; i++) {
        const float a = t * (.9f + .2f * phase) * (i % 2 ? -1.0f : 1.0f) + (float)i / n * 2 * kPi + ph;
        const float rr = r * (1.62f + .08f * std::sin(t * 2 + i));
        const float s2 = (.8f + .3f * std::sin(t * 3 + i * 1.7f));
        const float sx = bx + std::cos(a) * rr, sy = by + std::sin(a) * rr;
        glow(sx, sy, r * .30f * s2, C(auraCol, .55f));
        disc(sx, sy, r * .075f * s2, C({1, .85f, .92f}, .9f), true);
    }
    if (phase >= 2)  // phase dots, drawn over the body
        for (int k = 0; k < phase; k++) {
            const float aa = -kPi / 2 + k * (2 * kPi / 3) + t * .5f;
            disc(bx + std::cos(aa) * r * .45f, by + std::sin(aa) * r * .45f, r * .035f, C({1, 1, 1}, 1), true);
        }
}

void Renderer::drawWorld(const Game& g, const Fx& fx) {
    const float t = fx.time;
    drawBoss(g, fx);

    for (const Enemy& e : g.enemies) {
        const EnemyDef& d = kEnemyDefs[e.type];
        const int bt = behaviorOf(e.type);
        float px, py;
        toPx(g, e.x, e.y, px, py);
        Rgb c{d.cr, d.cg, d.cb};
        if (e.owner > 0) c = Rgb{.24f, 1.0f, .64f};  // hive drones
        float gl = 2.4f;
        if (bt == BERSERKER) gl *= 1.0f + .3f * std::sin(t * 8.0f + e.phase);
        const float alpha = bt == GHOST ? .7f : 1.0f;  // ghosts are translucent
        // enemyVisuals.accent(): very dark bodies (assassin #1a1a2e) get a violet rim so they stay visible
        const bool darkBody = (.3f * c.r + .59f * c.g + .11f * c.b) * 255.0f < 70.0f;
        const Rgb halo = darkBody ? Rgb{.616f, .482f, 1.0f} : c;
        glow(px, py, e.r * gl, C(halo, .28f * alpha));
        if (darkBody) ringShape(px, py, e.r * 1.05f, C(halo, .8f * alpha));
        if (e.burn > 0) glow(px, py, e.r * 2.2f, C({1, .45f, .1f}, .5f));
        if (e.slow > 0) glow(px, py, e.r * 2.2f, C({.5f, .85f, 1}, .45f));  // frost chill
        const float face = std::atan2(-(g.playerY - e.y), g.playerX - e.x);
        if (atlas_) {
            static const int kSp[kEnemyTypeCount] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 3, 9, 8, 4, 0, 3, 4, 11, 13, 9, 13, 1, 12, 10,  // STORY_EN_MAP
                                                      13, 4, 5, 4, 11, 5};  // expansion types draw their own shapes
            const Rgb tint = e.type >= MINELAYER ? c : Rgb{1, 1, 1};
            if (e.type == MINELAYER || e.type == VORTEX || e.type == LANCER || e.type == HIVE || e.type >= REAPER)
                drawEnemyShape(g, fx, e, px, py, face, c, alpha);  // own designs (no sprite cell for these)
            else
                sprite(kSp[e.type], px, py, e.r * 3.0f, C(e.owner > 0 ? c : tint, alpha), face);
        } else {
        disc(px, py, e.r, C(scale(c, .5f), alpha));
        disc(px, py, e.r * .74f, C(c, alpha));
        disc(px - e.r * .22f, py - e.r * .26f, e.r * .3f, C(lighten(c, .6f), .85f));
        }
        if (atlas_ && !(e.type == MINELAYER || e.type == VORTEX || e.type == LANCER || e.type == HIVE)) {
            // enemyVisuals.js ED[*].under/over: engine flames + pulsing glow spots in the enemy's local frame (units of r, +x = facing)
            const float cf = std::cos(face), sf = std::sin(face), r = e.r, ph = e.phase;
            auto W = [&](float lx, float ly, float& ox, float& oy) { ox = px + (lx * cf - ly * sf) * r; oy = py + (lx * sf + ly * cf) * r; };
            auto spot = [&](float lx, float ly, float rad, Rgb col, float al) { float ox, oy; W(lx, ly, ox, oy); glow(ox, oy, rad * r * 1.0f, C(col, std::min(1.0f, al) * alpha)); };
            auto flame = [&](float lx, float ly, float k, float w, Rgb col) {
                const float sp = .55f;
                const float len = r * (.6f + 1.6f * sp) * k * (.9f + .1f * std::sin(t * 38 + ph)), wid = r * w * (.9f + .12f * std::sin(t * 53 + ph));
                float bx2, by2; W(lx, ly, bx2, by2);
                quad(bx2 - cf * len * .5f, by2 - sf * len * .5f, len * .5f, wid, face, 1, C(col, (.35f + .55f * sp) * alpha), true);
            };
            switch (bt) {
                case CHASER: flame(-.7f, 0, 1, .5f, halo); spot(.22f, 0, .3f, halo, .6f + .35f * std::sin(t * 7 + ph)); break;
                case SPEEDER: flame(-.6f, 0, 1.3f, .42f, halo); spot(.3f, 0, .26f, halo, .7f + .3f * std::sin(t * 11 + ph)); break;
                case SWARM: {  // ED.swarm.under: translucent wings flapping at 26 rad/s (scaled on the local y axis)
                    const float flap = .55f + .45f * std::fabs(std::sin(t * 26 + ph));
                    for (int sd = -1; sd <= 1; sd += 2) {
                        float wx, wy; W(-.3f, sd * .75f * flap, wx, wy);
                        quad(wx, wy, r * .5f, r * .75f * flap, face + sd * .45f, 1, C(halo, .45f * alpha), true);
                    }
                    spot(.18f, 0, .35f, halo, .5f + .3f * std::sin(t * 9 + ph)); break;
                }
                case SHOOTER: {  // ED.shooter.over: muzzle glows up as the 0.9 s before the shot runs out
                    const float charge = std::clamp(1 - e.shot / .9f, 0.0f, 1.0f);
                    spot(.05f, 0, .32f, halo, .5f + .5f * charge);
                    if (charge > .05f) spot(1.38f, 0, .25f + .3f * charge, Rgb{1, .267f, .4f}, charge);
                    break;
                }
                case TANK: spot(0, 0, .3f, halo, .45f + .3f * std::sin(t * 3 + ph)); break;
                case BOMBER: {  // ED.bomber.over: fuse blinks faster the closer the player is (_nvDist in px)
                    const float d = std::hypot(g.playerX - e.x, g.playerY - e.y) * vh_ * .5f;
                    const float k = .5f + .5f * std::sin(t * (4 + 14 * (1 - std::clamp(d / 320.0f, 0.0f, 1.0f))));
                    spot(0, 0, .5f, Rgb{1, .2f, 0}, .35f + .65f * k); spot(0, 0, .18f, Rgb{1, .93f, .53f}, .5f + .5f * k); break;
                }
                case SPLITTER:
                    for (int k = 0; k < 3; k++) { const float a = k * 2.094f + t * .5f; spot(std::cos(a) * .62f, std::sin(a) * .62f, .22f, halo, .45f + .45f * std::sin(t * 4 + k * 2.1f + ph)); }
                    spot(0, 0, .2f, Rgb{1, 1, 1}, .7f); break;
                case SNIPER: {  // ED.sniper.over: charges over the last 0.8 s before the shot
                    const float charge = std::clamp(1 - e.shot / .8f, 0.0f, 1.0f);
                    spot(0, 0, .28f, Rgb{1, .2f, .333f}, .55f + .45f * charge);
                    if (charge > .05f) spot(1.72f, 0, .18f + .3f * charge, Rgb{1, .2f, .333f}, charge);
                    break;
                }
                case ORBITER:  // ED.orbiter.over: two counter-rotating partial rings
                    arc(px, py, r * 1.5f, 2.0f, t * 2.2f + ph, 4.2f, C(halo, .5f * alpha));
                    arc(px, py, r * 1.23f, 2.0f, -t * 1.6f + ph, 4.2f, C(halo, .25f * alpha));
                    spot(0, 0, .28f, halo, .6f + .3f * std::sin(t * 5 + ph)); break;
                case HEALER: spot(0, 0, .55f, halo, .22f + .12f * std::sin(t * 2.4f + ph)); break;
                case GHOST: spot(0, 0, .9f, Rgb{.667f, .69f, 1}, .2f + .1f * std::sin(t * 3 + ph)); break;
                case ELITE:  // ED.elite.over: 8 spinning blades (r..1.38r, tapering) counter-clockwise at 1.3 rad/s
                    for (int k = 0; k < 8; k++) {
                        const float a = k * .785398f - t * 1.3f + ph, ca = std::cos(a), sa = std::sin(a);
                        line(px + ca * r * 1.0f, py + sa * r * 1.0f, px + ca * r * 1.38f, py + sa * r * 1.38f, r * .14f, C(halo, .9f * alpha));
                        line(px + ca * r * 1.2f, py + sa * r * 1.2f, px + ca * r * 1.38f, py + sa * r * 1.38f, r * .06f, C({1, 1, 1}, .5f * alpha));
                    }
                    spot(0, 0, .3f, Rgb{1, .82f, .4f}, .55f + .4f * std::sin(t * 5 + ph)); break;
                case DASHER:
                    if (e.state == 2) flame(-.9f, 0, 2.2f, .7f, Rgb{1, .165f, .478f}); else flame(-.85f, 0, .7f, .35f, halo);
                    spot(.35f, 0, e.state == 1 ? .45f : .26f, halo, .6f); break;
                case BERSERKER: spot(.2f, 0, .3f, Rgb{1, .133f, 0}, e.hp < e.maxHp * .45f ? .7f : .35f); break;
                default: break;
            }
        }
        if (d.ranged) ringShape(px, py, e.r * 1.3f, C(c, .6f));
        if (bt == TANK) ringShape(px, py, e.r * .9f, C(scale(c, .35f), .9f), false);
        if (e.type == ELITE) { ringShape(px, py, e.r * 1.35f, C(c, .7f)); glow(px, py, e.r * 3.2f, C(c, .25f)); }
        if (bt == HEALER) {  // green cross
            rect(px - e.r * .15f, py - e.r * .55f, px + e.r * .15f, py + e.r * .55f, C({.5f, 1, .7f}, 1), C({.5f, 1, .7f}, 1), C({.5f, 1, .7f}, 1), C({.5f, 1, .7f}, 1), false);
            rect(px - e.r * .55f, py - e.r * .15f, px + e.r * .55f, py + e.r * .15f, C({.5f, 1, .7f}, 1), C({.5f, 1, .7f}, 1), C({.5f, 1, .7f}, 1), C({.5f, 1, .7f}, 1), false);
        }
        if (bt == DASHER && e.state == 1)  // wind-up warning
            ringShape(px, py, e.r * (1.5f + .5f * std::sin(t * 40)), C({1, .9f, .9f}, .9f));
        if ((e.type == REAPER || e.type == JUGGERNAUT) && e.state == 1) ringShape(px, py, e.r * (1.5f + .5f * std::sin(t * 40)), C({1, .9f, .9f}, .9f));  // wind-up
        if (bt == DASHER && e.state == 2) glow(px, py, e.r * 4.0f, C(c, .5f));
        if (e.type == VORTEX) {  // spinning arcs + faint field radius
            ringShape(px, py, 330.0f, C(c, .07f));
            for (int i = 0; i < 3; i++) {
                const float a = e.timer + i * 2.094f;
                glow(px + std::cos(a) * (e.r + 12), py + std::sin(a) * (e.r + 12), e.r * .55f, C({.6f, .5f, 1}, .8f));
            }
        }
        if (e.type == LANCER && e.state == 1) {  // red aiming line
            const float k = 1.0f - std::max(0.0f, e.timer);
            const float ang = std::atan2(-std::sin(e.phase), std::cos(e.phase));
            quad(px + std::cos(ang) * 550, py + std::sin(ang) * 550, 550, .75f + k * 1.25f, ang, 4, C({1, .18f, .39f}, .18f + k * .6f), true);
        }
        if (e.type == HIVE) glow(px, py, e.r * (3.0f + .4f * std::sin(t * 4 + e.uid)), C(c, .22f));
        if (e.type == TANK && e.tk == 1) {  // cannon warning (tankCannon.js wrapDraw): shrinking ring, aim line, muzzle flash
            const float u = e.tkAim, blink = .55f + .45f * std::sin(t * 1000.0f / (110.0f - 60.0f * u) );
            const float ang = std::atan2(-std::sin(e.tkAng), std::cos(e.tkAng));
            ringShape(px, py, (e.r + 10) + (1 - u) * 26, C({1, .23f, .12f}, .35f + .5f * u * blink));
            quad(px + std::cos(ang) * 282, py + std::sin(ang) * 282, 280, 1.0f + u, ang, 4, C({1, .23f, .12f}, .18f + .5f * u), true);
            glow(px + std::cos(ang) * (e.r + 4), py + std::sin(ang) * (e.r + 4), 4 + 7 * u, C({1, .82f, .4f}, .25f + .6f * u * blink));
        }
        if (bt == BERSERKER && e.hp < e.maxHp * .45f) glow(px, py, e.r * (3.0f + std::sin(t * 18)), C({1, .25f, .1f}, .35f));
        // "eye" looks at the player
        const float a = face;
        if (!atlas_) disc(px + std::cos(a) * e.r * .42f, py + std::sin(a) * e.r * .42f, e.r * .2f, C({1, 1, 1}, .92f));
    }

    // companion + orbit guide
    const CompanionDef& comp = kCompanions[g.companionIndex];
    const Rgb cc = kCompanionColors[g.companionIndex];
    float ppx, ppy;
    toPx(g, g.playerX, g.playerY, ppx, ppy);
    ringShape(ppx, ppy, comp.orbit, C(cc, .08f));
    const float cx = ppx + std::cos(g.companionAngle) * comp.orbit;
    const float cy = ppy - std::sin(g.companionAngle) * comp.orbit;
    if (atlas_) {  // companionArt.js sprite (100 px texture, art ~44 px across); drifts with a slow bob
        // companions.js _compAnim (idle part): per-companion rotation/scale. "face" = toward the nearest enemy, else the orbit tangent.
        float face = -g.companionAngle - kPi / 2, bestD = 1e9f;
        for (const Enemy& e : g.enemies) {
            const float dd = (e.x - g.playerX) * (e.x - g.playerX) + (e.y - g.playerY) * (e.y - g.playerY);
            if (dd < bestD) { bestD = dd; face = std::atan2(-(e.y - g.playerY), e.x - g.playerX); }
        }
        const float now = t * 1000.0f, ph = (float)g.companionIndex * 1.7f;
        float rot = 0, sx = 1, sy = 1;
        switch (g.companionIndex) {  // order of COMPANIONS in config.js: pixie drone firefly medic aegis bat wolf frost mortar owl tesla phoenix
            case 0: rot = face + std::sin(now / 260 + ph) * .25f; sx = sy = .95f + std::sin(now / 180 + ph) * .08f; break;
            case 1: rot = face; break;
            case 2: rot = face + std::sin(now / 300 + ph) * .15f; sx = sy = .95f + std::sin(now / 200 + ph) * .1f; break;
            case 3: rot = std::sin(now / 500 + ph) * .1f; sx = sy = 1 + std::sin(now / 350 + ph) * .04f; break;
            case 4: rot = now / 1200; break;
            case 5: rot = face + std::sin(now / 120 + ph) * .2f; sx = 1 + std::sin(now / 90 + ph) * .1f; break;
            case 6: rot = face; break;
            case 7: rot = now / 1500; break;
            case 8: rot = face; break;
            case 9: rot = face; sx = sy = 1 + std::sin(now / 400) * .03f; break;
            case 10: rot = now / 2600; sx = sy = 1 + std::sin(now / 120 + ph) * .03f; break;
            case 11: rot = face + std::sin(now / 350 + ph) * .12f; sx = sy = 1 + std::sin(now / 220 + ph) * .06f; break;
            default: break;
        }
        quad(cx, cy + 1.5f * std::sin(t * 3.0f), 46 * sx, 46 * sy, rot, 5.0f + (float)(35 + g.companionIndex), C({1, 1, 1}, 1), false);
    } else {
        glow(cx, cy, 24, C(cc, .5f));
        disc(cx, cy, 9, C(cc, 1));
        disc(cx, cy, 4, C({1, 1, 1}, .95f), true);
    }
    if (comp.behavior == 4)  // aegis shield bubble
        ringShape(ppx, ppy, 28 + 2 * std::sin(t * 5), C(cc, .45f));

    for (int i = 0; i < g.bladeCount(); i++) {  // orbiting saw blades
        float bx, by; g.bladePos(i, bx, by); toPx(g, bx, by, bx, by);
        glow(bx, by, 26, C({.49f, .98f, 1}, .35f));
        disc(bx, by, 11, C({.9f, 1, 1}, .9f));
        for (int k = 0; k < 6; k++) { const float a = t * 7 + k * kPi / 3; disc(bx + std::cos(a) * 12, by + std::sin(a) * 12, 2.6f, C({1, 1, 1}, .95f), true); }
        ringShape(bx, by, 13, C({.49f, .98f, 1}, .8f));
    }

    // player
    const bool hit = g.hitTimer > 0;
    const Rgb pc = hit ? Rgb{1.0f, .22f, 1.0f * .6f} : Rgb{.08f, .88f, 1.0f};
    glow(ppx, ppy, 46, C(pc, hit ? .55f : .35f));
    if (atlas_) {
        float best = 1e9f, aim = -kPi / 2;
        for (const Enemy& e : g.enemies) {
            const float dd = (e.x - g.playerX) * (e.x - g.playerX) + (e.y - g.playerY) * (e.y - g.playerY);
            if (dd < best) { best = dd; aim = std::atan2(-(e.y - g.playerY), e.x - g.playerX); }
        }
        sprite(atlasN_ >= 8 ? 47 + (skinIdx_ < 0 || skinIdx_ > 7 ? 0 : skinIdx_) : 14, ppx, ppy, 52, hit ? C({1, .35f, .6f}, 1) : C({1, 1, 1}, g.hitTimer > 0 ? .8f : 1), aim);
    } else {
    disc(ppx, ppy, 16, C(scale(pc, .6f), 1));
    disc(ppx, ppy, 12, C(pc, 1));
    disc(ppx - 3, ppy - 4, 5, C({1, 1, 1}, .85f));
    }
    ringShape(ppx, ppy, 22, C(pc, .35f + .15f * std::sin(t * 4)));
    drawPlayerSignature(g, fx, ppx, ppy);
}

// js/systems/playerSignature.js `common()` (the per-ship rotating signatures were removed from the original by the user's request).
// JS pixels -> sprite pixels: the skin sprite is 128 JS px drawn at half-size 52, so k = 52/64.
void Renderer::drawPlayerSignature(const Game& g, const Fx& fx, float px, float py) {
    static const float kSkin[8][6] = {{.322f, .969f, 1, 1, 1, 1}, {1, .302f, .427f, 1, .82f, .4f}, {.627f, .847f, 1, 1, 1, 1}, {.302f, 1, .722f, .878f, 1, .8f},
                                      {1, .82f, .4f, 1, .973f, .878f}, {.608f, .424f, 1, .878f, .784f, 1}, {1, .624f, .263f, 1, .878f, .4f}, {.878f, .878f, 1, 1, 1, 1}};
    const int si = (skinIdx_ < 0 || skinIdx_ > 7) ? 0 : skinIdx_;
    const Rgb col{kSkin[si][0], kSkin[si][1], kSkin[si][2]}, col2{kSkin[si][3], kSkin[si][4], kSkin[si][5]};
    const float k = 52.0f / 64.0f, t = fx.time;
    float aim = -kPi / 2, best = 1e9f;
    for (const Enemy& e : g.enemies) {
        const float dd = (e.x - g.playerX) * (e.x - g.playerX) + (e.y - g.playerY) * (e.y - g.playerY);
        if (dd < best) { best = dd; aim = std::atan2(-(e.y - g.playerY), e.x - g.playerX); }
    }
    const float cs = std::cos(aim), sn = std::sin(aim);
    if (g.playerHp <= 0) return;
    const bool dashing = g.dashT > 0;
    if (dashing && !dashPrev_) {
        for (int i = 0; i < 3; i++) if (t - shockT_[i] >= .45f) { shockT_[i] = t; shockX_[i] = px; shockY_[i] = py; break; }
    }
    dashPrev_ = dashing;
    // breathing halo
    ringShape(px, py, (33 + 3 * std::sin(t * 2.2f)) * k, C(col, .09f + .05f * std::sin(t * 2.2f)));
    // alternating navigation lights at the wing tips
    for (int side = -1; side <= 1; side += 2) {
        const bool on = std::fmod(t * 1.4f + (side > 0 ? .5f : 0.0f), 1.0f) < .2f;
        if (on) glow(px + cs * -11 * k - sn * side * 25 * k, py + sn * -11 * k + cs * side * 25 * k, 11 * k, C(col2, .9f));
    }
    // periodic nose glint
    const float u = std::fmod(t, 3.4f) / .38f;
    if (u < 1) {
        const float a = std::sin(kPi * u), sz = (.14f + .5f * a) * 28 * k, nx = px + cs * 28 * k, ny = py + sn * 28 * k, rot = t * 3;
        glow(nx, ny, sz * .6f, C({1, 1, 1}, .9f * a));
        line(nx - std::cos(rot) * sz, ny - std::sin(rot) * sz, nx + std::cos(rot) * sz, ny + std::sin(rot) * sz, 1.6f, C({1, 1, 1}, .9f * a), true);
        line(nx + std::sin(rot) * sz, ny - std::cos(rot) * sz, nx - std::sin(rot) * sz, ny + std::cos(rot) * sz, 1.6f, C({1, 1, 1}, .9f * a), true);
    }
    // dash shock rings
    for (int i = 0; i < 3; i++) {
        const float q = (t - shockT_[i]) / .45f;
        if (q < 0 || q >= 1) continue;
        ringShape(shockX_[i], shockY_[i], (.3f + 2.3f * (1 - (1 - q) * (1 - q))) * 56 * k, C(col, .6f * (1 - q) * (1 - q)));
    }
    // low-health alarm pulse (< 30%)
    const float hp = g.playerMaxHp > 0 ? g.playerHp / g.playerMaxHp : 1.0f;
    if (hp > 0 && hp < .3f) {
        const float s = std::max(0.0f, std::sin(t * 7)), pulse = std::pow(s, 6.0f);
        ringShape(px, py, (30 + 18 * pulse) * k, C({1, .2f, .333f}, .12f + .4f * pulse));
    }
}

void Renderer::drawBullets(const Game& g, const Fx& fx) {
    const float halfH = vh_ * .5f;
    for (const Bullet& b : g.bullets) {
        if (b.life <= 0) continue;
        float px, py;
        toPx(g, b.x, b.y, px, py);
        if (b.mine) {  // stationary mine: spiked, blinking faster once armed
            const float blink = .5f + .5f * std::sin(fx.time * (b.arm > 0 ? 14.0f : 6.0f));
            glow(px, py, b.r * 2.8f, C({1, .7f, 0}, .25f + .2f * blink));
            for (int i = 0; i < 8; i++) {
                const float a = i * kPi / 4 + fx.time * .4f;
                quad(px + std::cos(a) * b.r * .95f, py + std::sin(a) * b.r * .95f, b.r * .35f, b.r * .12f, a, 4, C({1, .7f, 0}, .9f), false);
            }
            disc(px, py, b.r * .75f, C({.16f, .09f, .0f}, 1));
            ringShape(px, py, b.r * .8f, C({1, .7f, 0}, .9f));
            disc(px, py, b.r * .3f, C({1, .23f, .12f}, .4f + .6f * blink), true);
            continue;
        }
        if (b.shell) {  // tank shell: heavy orange round
            glow(px, py, b.r * 3.0f, C({1, .62f, .26f}, .55f));
            disc(px, py, b.r * 1.0f, C({1, .5f, .15f}, 1));
            disc(px, py, b.r * .5f, C({1, .92f, .7f}, .95f), true);
            continue;
        }
        if (b.enemy) {  // hostile: hot red core with halo
            const bool lance = b.kind == KIND_LANCER;
            glow(px, py, b.r * (lance ? 4.2f : 3.4f), C(lance ? Rgb{1, .18f, .39f} : Rgb{1, .12f, .2f}, .5f));
            disc(px, py, b.r * 1.05f, C(lance ? Rgb{1, .3f, .5f} : Rgb{1, .15f, .22f}, 1));
            disc(px, py, b.r * .5f, C({1, .85f, .85f}, .95f), true);
            continue;
        }
        if (atlas_ && atlasN_ >= 10 && b.kind >= KIND_WEAPON && b.kind < KIND_WEAPON + kWeaponCount) {
            // bullet.js bulletsDraw: each weapon has its own baked bullet texture (cells 75..84); scale = b.r / reference radius
            struct BulSpr { int w, cell; float ref; };
            static const BulSpr kBul[10] = {{1, 75, 3}, {2, 76, 8}, {6, 77, 6}, {4, 78, 6}, {8, 79, 5}, {11, 80, 12}, {5, 81, 9}, {9, 82, 8}, {3, 83, 4}, {10, 84, 4}};
            const int wi = b.kind - KIND_WEAPON;
            const BulSpr* bs = nullptr;
            for (const BulSpr& k : kBul) if (k.w == wi) bs = &k;
            if (bs) {
                const float ang = std::atan2(-b.vy, b.vx), now = fx.time * 1000.0f;
                float rot = 0, sc = b.r / bs->ref;
                switch (wi) {
                    case 2: sc = (b.r / 8.0f) * (.85f + std::sin(now / 80 + px) * .15f); break;
                    case 6: rot = now / 100; break;
                    case 4: rot = std::fmod(now / 200, 2 * kPi); break;
                    case 11: rot = now / 150; sc = (b.r / 12.0f) * (1 + std::sin(now / 150) * .1f); break;
                    case 8: case 5: rot = ang; sc = 1; break;
                    case 3: case 10: rot = ang; break;
                    default: break;
                }
                sprite(bs->cell, px, py, 64 * sc, C({1, 1, 1}, 1), rot);
                continue;
            }
        }
        Rgb c{.32f, .95f, 1.0f};
        float streak = .02f, glowK = 2.6f, widthK = 1.0f;
        if (b.kind >= KIND_WEAPON && b.kind < KIND_WEAPON + kWeaponCount) {
            const WeaponFx& w = kWeaponFx[b.kind - KIND_WEAPON];
            c = w.color; streak = w.streak; glowK = w.glow; widthK = w.width;
        } else if (b.kind == KIND_COMPANION) {
            c = kCompanionColors[g.companionIndex]; widthK = .9f;
        }
        const float speed = std::hypot(b.vx, b.vy) * halfH;
        if (b.crit) { c = {1.0f, .82f, .3f}; glowK *= 1.4f; }
        const float len = std::max(b.r * 2.2f, speed * streak);
        const float ang = std::atan2(-b.vy, b.vx);
        quad(px - std::cos(ang) * len * .5f, py - std::sin(ang) * len * .5f, len * .5f, b.r * widthK * 1.15f, ang, 3, C(c, .95f), true);
        glow(px, py, b.r * glowK, C(c, .4f));
        disc(px, py, b.r * .55f, C(lighten(c, .8f), .95f), true);
    }
}

void Renderer::drawOrbs(const Game& g, const Fx& fx) {
    static const Rgb kPk[kPickupKinds] = {{1, .85f, .24f}, {.32f, .97f, 1}, {1, .36f, .84f}, {1, .54f, .24f}, {.3f, 1, .72f}, {.61f, .91f, 1}, {1, .95f, .42f},
                                          {1, .82f, .4f}, {.48f, .66f, 1}, {1, .35f, .43f}, {1, .48f, .24f}, {.78f, .49f, 1}, {.36f, 1, .6f}, {1, .88f, .4f}};
    for (const Pickup& c : g.pickups) {  // power-up drops: pulsing diamond with a halo, blinking when about to vanish
        float px, py;
        toPx(g, c.x, c.y, px, py);
        const float blink = c.life < 3.0f ? (.4f + .6f * std::fabs(std::sin(c.life * 9))) : 1.0f;
        const float pulse = 1.0f + .15f * std::sin(fx.time * 6 + c.t);
        const Rgb col = kPk[c.kind % kPickupKinds];
        glow(px, py, 26 * pulse, C(col, .5f * blink));
        quad(px, py, 10 * pulse, 10 * pulse, kPi / 4, 0, C(col, blink), true);
        disc(px, py, 3.5f, C({1, 1, 1}, blink), true);
        ringShape(px, py, 15 * pulse, C(col, .8f * blink));
    }
    if (g.tShield > 0) {  // shield bubble around the player
        float sx, sy; toPx(g, g.playerX, g.playerY, sx, sy);
        const float a = g.tShield < 1.5f ? (.3f + .5f * std::fabs(std::sin(g.tShield * 12))) : .75f;
        glow(sx, sy, 40, C({.32f, .97f, 1}, .25f * a));
        ringShape(sx, sy, 24, C({.32f, .97f, 1}, a));
    }
    for (const Orb& o : g.orbs) {
        float px, py;
        toPx(g, o.x, o.y, px, py);
        const float pulse = 1.0f + .18f * std::sin(fx.time * 5.0f + o.x * 9.0f);
        const float r = 4.5f + std::min(4.0f, o.v * .06f);  // bigger when merged
        glow(px, py, r * 3.2f * pulse, C({.32f, .95f, 1.0f}, .45f));
        disc(px, py, r, C({.55f, 1.0f, 1.0f}, 1), true);
        disc(px, py, r * .45f, C({1, 1, 1}, 1), true);
    }
}

void Renderer::drawParticles(const Game& g, const Fx& fx) {
    for (const Particle& p : fx.particles) {
        float px, py;
        toPx(g, p.x, p.y, px, py);
        const float a = std::clamp(p.life / p.maxLife, 0.0f, 1.0f);
        const Col c{p.r, p.g, p.b, 0};
        if (p.ring) {
            ringShape(px, py, std::max(1.0f, p.size), {c.r, c.g, c.b, a * .8f});
        } else {
            glow(px, py, p.size * 2.4f, {c.r, c.g, c.b, a * .6f});
            disc(px, py, p.size * .55f, {std::min(1.0f, c.r + .4f), std::min(1.0f, c.g + .4f), std::min(1.0f, c.b + .4f), a}, true);
        }
    }
}

// ------------------------------------------------------------------ screen overlays / HUD
void Renderer::drawOverlays(const Game& g, const Fx& fx) {
    (void)g;
    const float W = (float)vw_, H = (float)vh_;
    const float s = std::clamp(fx.damageFlash * .55f + fx.lowHp * .4f, 0.0f, .8f);
    if (s > .01f) {
        const Col e{1, .05f, .08f, s}, z{1, .05f, .08f, 0};
        const float w = std::min(W, H) * .28f;
        rect(0, 0, w, H, e, z, z, e, false);            // left
        rect(W - w, 0, W, H, z, e, e, z, false);        // right
        rect(0, 0, W, w, e, e, z, z, false);            // top
        rect(0, H - w, W, H, z, z, e, e, false);        // bottom
    }
    if (fx.biomeFlash > .01f) {
        const Col f = C(fx.accent, fx.biomeFlash * .4f);  // BIOME_CONFIG.flashAlpha
        rect(0, 0, W, H, f, f, f, f, true);
    }
    if (fx.waveBanner > 0) {  // expanding accent line announcing the new wave
        const float k = 1.0f - fx.waveBanner / 2.0f, a = std::min(1.0f, fx.waveBanner) * .7f;
        const float half = W * (.08f + .32f * k), y = H * .14f;
        rect(W * .5f - half, y - 1.5f, W * .5f + half, y + 1.5f, C(fx.accent, 0), C(fx.accent, a), C(fx.accent, a), C(fx.accent, 0), true);
        glow(W * .5f, y, half * .6f, C(fx.accent, a * .15f));
    }
}

void Renderer::drawJoystick(const Game& g, const Fx& fx) {
    const JoystickGeometry joy = g.joystick();
    float ox = 0, oy = 0;
    if (g.touchActive) {
        ox = std::clamp(g.touchX - joy.cx, -joy.maxTravel, joy.maxTravel);
        oy = std::clamp(g.touchY - joy.cy, -joy.maxTravel, joy.maxTravel);
        const float m = std::hypot(ox, oy);
        if (m > joy.maxTravel) { ox *= joy.maxTravel / m; oy *= joy.maxTravel / m; }
    }
    disc(joy.cx, joy.cy, joy.size * .5f, C({.025f, .105f, .145f}, .85f));
    disc(joy.cx, joy.cy, joy.size * .5f - 2.0f * g.density, C({.012f, .025f, .055f}, .9f));
    ringShape(joy.cx, joy.cy, joy.size * .5f, C(fx.accent, .35f));
    glow(joy.cx + ox, joy.cy + oy, joy.nub * .9f, C(fx.accent, g.touchActive ? .45f : .2f));
    disc(joy.cx + ox, joy.cy + oy, joy.nub * .5f, C({.10f, .48f, .58f}, 1));
}

void Renderer::drawHud(const Game& g, const Fx& fx) {
    const float W = (float)vw_, H = (float)vh_;
    const float s = std::max(1.0f, g.density * .75f);
    const float y = H * .5f * (1.0f - .91f) * 1.0f + 6 * s;
    for (int i = 0; i < 10; i++) {
        const bool filled = g.playerHp / g.playerMaxHp * 100.0f > (float)i * 10.0f;
        const float x = 24.0f * s + i * 13.0f * s;
        if (filled) glow(x, y, 9 * s, C({.12f, .95f, .72f}, .35f));
        disc(x, y, 4.5f * s, filled ? Col{.12f, .95f, .72f, 1} : Col{.16f, .20f, .24f, 1});
    }
    {  // XP bar along the top edge
        const float frac = std::clamp(g.xp / g.xpNext, 0.0f, 1.0f), h = 3.0f * s;
        rect(0, 0, W, h, C(fx.accent, .12f), C(fx.accent, .12f), C(fx.accent, .12f), C(fx.accent, .12f), false);
        rect(0, 0, W * frac, h, C(fx.accent, .95f), C(lighten(fx.accent, .5f), 1), C(lighten(fx.accent, .5f), 1), C(fx.accent, .95f), false);
        glow(W * frac, h * .5f, 10 * s, C(fx.accent, .5f));
    }
    if (g.boss.active) {
        const float total = 220.0f * s, left = W * .5f - total * .5f;
        for (int i = 0; i < 20; i++) {
            const bool filled = g.boss.hp > g.boss.maxHp * (float)i / 20.0f;
            const float x = left + i * (total / 20.0f) + total / 40.0f;
            if (filled) glow(x, y, 7 * s, C({1, .1f, .32f}, .3f));
            disc(x, y, 3.5f * s, filled ? Col{1, .10f, .32f, 1} : Col{.18f, .12f, .18f, 1});
        }
    }
    (void)fx;
}

// ------------------------------------------------------------------ frame
// ------------------------------------------------------------------ strokes
void Renderer::line(float x0, float y0, float x1, float y1, float w, Col c, bool additive) {
    const float dx = x1 - x0, dy = y1 - y0, len = std::hypot(dx, dy);
    if (len < .01f) return;
    quad((x0 + x1) * .5f, (y0 + y1) * .5f, len * .5f, w * .5f, std::atan2(dy, dx), 4, c, additive);
}

void Renderer::arc(float cx, float cy, float r, float w, float a0, float sweep, Col c, bool additive) {
    if (r < .6f || c.a <= .003f) return;
    const int n = std::clamp((int)(r * .6f), 16, 72);
    const float da = sweep / n;
    for (int i = 0; i < n; i++) {
        const float a = a0 + da * i, b = a + da;
        // tiny overlap so neighbouring segments leave no gaps; translucent joints stay invisible at this size
        const float mx = cx + std::cos((a + b) * .5f) * r, my = cy + std::sin((a + b) * .5f) * r;
        quad(mx, my, r * std::sin(da * .5f) + .35f, w * .5f, (a + b) * .5f + 1.5707963f, 4, c, additive);
    }
}

// ------------------------------------------------------------------ hazards + area effects (requests 22, 23)
// Numbers and colours follow hazards.js (hazardsDraw) and bullet.js (drawFirePatches / drawBlackHoles).
void Renderer::drawGroundEffects(const Game& g, const Fx& fx) {
    const float t = fx.time;
    auto onScreen = [&](float px, float py, float r) { return px > -r && px < vw_ + r && py > -r && py < vh_ + r; };

    for (const Game::FirePatch& f : g.firePatches) {  // fire_patch_v1 sprite: orange glow with a yellow core
        float px, py;
        toPx(g, f.x, f.y, px, py);
        const float pulse = .85f + std::sin(t * 10.0f + f.x) * .15f;
        const float R = f.r * pulse;
        if (!onScreen(px, py, R + 30)) continue;
        const float a = std::clamp(f.life / std::max(f.max, .001f), 0.0f, 1.0f) * .65f;
        quad(px, py, R, R, 0, 1, C(hexRgb(0xff5c33), a * .85f), false);
        quad(px, py, R * .62f, R * .62f, 0, 1, C(hexRgb(0xff9f43), a), false);
        quad(px, py, R * .31f, R * .31f, 0, 1, C(hexRgb(0xffd166), a * .93f), false);
    }

    for (const Game::BlackHole& bh : g.blackHoles) {  // bh_core_v1: black centre fading through deep violet
        float px, py;
        toPx(g, bh.x, bh.y, px, py);
        if (!onScreen(px, py, bh.r + 30)) continue;
        const float a = std::clamp(bh.life / std::max(bh.max, .001f), 0.0f, 1.0f);
        quad(px, py, bh.r, bh.r, 0, 1, C(hexRgb(0x1a0a3a), a * .9f), false);
        quad(px, py, bh.r * .5f, bh.r * .5f, 0, 1, C({0, 0, 0}, a * .9f), false);
        arc(px, py, bh.r * .5f, 3.0f, bh.rot, .75f * 6.2831853f, C(hexRgb(0x9b6cff), a * .8f), false);  // engineRing(..., frac .75), spinning
        disc(px, py, 12, C({0, 0, 0}, a));
    }

    constexpr float kWarn = 1.3f;
    for (const Game::Meteor& m : g.meteors) {  // warning circle / crater (ringG)
        float px, py;
        toPx(g, m.x, m.y, px, py);
        if (!onScreen(px, py, m.r + 20)) continue;
        if (!m.hit) {
            const float prog = std::min(1.0f, m.t / kWarn), pulse = .55f + .45f * std::sin(m.t * 16.0f);
            disc(px, py, m.r, C(hexRgb(0xff3b2e), .07f + prog * .13f));
            strokeCircle(px, py, m.r, 2.5f, C(hexRgb(0xff6a3d), .45f + .4f * pulse));
            strokeCircle(px, py, m.r * (1 - prog * .85f), 2.0f, C(hexRgb(0xffd166), .6f));
            const Col cross = C(hexRgb(0xff6a3d), .55f);  // aiming mark
            line(px - 10, py, px + 10, py, 2.0f, cross);
            line(px, py - 10, px, py + 10, 2.0f, cross);
        } else {
            const float k = std::min(1.0f, (m.t - kWarn) / .45f), a = 1 - k;
            disc(px, py, m.r * .6f, C(hexRgb(0x1a0d08), .35f * a));  // scorched pit fading out
        }
    }
}

void Renderer::drawMeteorsAir(const Game& g, const Fx&) {
    constexpr float kWarn = 1.3f, kFall = .5f, kImpact = .45f;
    for (const Game::Meteor& m : g.meteors) {
        float px, py;
        toPx(g, m.x, m.y, px, py);
        if (!m.hit) {
            const float fs = kWarn - kFall;
            if (m.t <= fs) continue;
            const float f = (m.t - fs) / kFall, dist = (1 - f) * 640.0f;
            const float hx = px + m.dirX * dist, hy = py + m.dirY * dist;
            const float len = std::max(.001f, std::hypot(m.dirX, m.dirY)), ux = m.dirX / len, uy = m.dirY / len;  // tail points back up the path
            if (hx < -200 || hx > vw_ + 200 || hy < -200 || hy > vh_ + 200) continue;
            line(hx, hy, hx + ux * 150, hy + uy * 150, 14, C(hexRgb(0xff5a1f), .28f));
            line(hx, hy, hx + ux * 105, hy + uy * 105, 8, C(hexRgb(0xff9f43), .45f));
            line(hx, hy, hx + ux * 60, hy + uy * 60, 3, C(hexRgb(0xffe9a8), .8f));
            disc(hx, hy, 15, C(hexRgb(0x3a2a22), 1));
            disc(hx - ux * 3, hy - uy * 3, 12, C(hexRgb(0xff7a2e), .95f));
            disc(hx, hy, 7, C(hexRgb(0xffe9a8), .95f));
            disc(hx, hy, 40, C(hexRgb(0xff7a2e), .28f), true);  // glow (additive)
            disc(hx, hy, 22, C(hexRgb(0xffd166), .22f), true);
        } else {
            const float k = std::min(1.0f, (m.t - kWarn) / kImpact), a = 1 - k, rr = m.r * (.35f + k * .95f);
            disc(px, py, m.r * (.55f + k * .4f), C(hexRgb(0xffb347), .5f * a * a), true);
            disc(px, py, m.r * .35f * (1 - k), C({1, 1, 1}, .45f * a * a * a), true);
            strokeCircle(px, py, rr, 5 * a + 1, C(hexRgb(0xff6a3d), .9f * a));
            strokeCircle(px, py, rr * .7f, 2.0f, C(hexRgb(0xffe9a8), .8f * a));
        }
    }
}

void Renderer::render(const Game& g, const Fx& fx) {
    vw_ = std::max(1, g.width);
    vh_ = std::max(1, g.height);
    glClear(GL_COLOR_BUFFER_BIT);
    if (!program_ || !vbo_) return;
    glEnable(GL_BLEND);
    glUseProgram(program_);
    verts_.clear();
    additive_ = false;

    glUniform2f(offsetU_, 0, 0);
    drawBackground(g, fx);
    flush();

    glUniform2f(offsetU_, fx.shakeX, fx.shakeY);  // screen shake affects the world layer only
    drawGroundEffects(g, fx);
    drawOrbs(g, fx);
    drawWorld(g, fx);
    drawBullets(g, fx);
    drawMeteorsAir(g, fx);
    drawParticles(g, fx);
    flush();

    glUniform2f(offsetU_, 0, 0);
    drawOverlays(g, fx);
    drawHud(g, fx);
    drawJoystick(g, fx);
    flush();

    glUseProgram(0);
}

}  // namespace neon
