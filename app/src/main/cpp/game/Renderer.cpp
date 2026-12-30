#include "Renderer.h"
#include "BiomeBgData.h"
#include "EnemyArtData.h"
#include "StoryBoss.h"

#include <android/log.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>

namespace neon {

namespace {
constexpr const char* TAG = "NeonRiftNative";
constexpr int kStride = 11;  // x y | u v kind | r g b a | lx ly (object-space light dir, lit sprites only)

const char* kVertexSrc = R"(#version 300 es
layout(location=0) in vec2 a_pos;
layout(location=1) in vec3 a_uvk;
layout(location=2) in vec4 a_col;
layout(location=3) in vec2 a_lt;
uniform vec2 u_off;
out vec3 v_uvk; out vec4 v_col; out vec2 v_lt;
void main(){ v_uvk=a_uvk; v_col=a_col; v_lt=a_lt; gl_Position=vec4(a_pos+u_off,0.0,1.0); })";

// kind: 0 disc, 1 soft glow, 2 ring, 3 streak (head at u=+1), 4 flat/vertex colour, 5+cell atlas sprite.
// kind + 200 marks an additive primitive. Normal and additive draws share ONE blend state (ONE, ONE_MINUS_SRC_ALPHA) with
// premultiplied output: normal = (rgb*a, a) -> rgb*a + dst*(1-a); additive = (rgb*a, 0) -> rgb*a + dst. Same pixels as the old
// per-mode blend functions, but a whole layer is now a single draw call instead of one per blend-mode switch.
const char* kFragmentSrc = R"(#version 300 es
precision mediump float;
in vec3 v_uvk; in vec4 v_col; in vec2 v_lt; out vec4 o;
uniform sampler2D u_tex; uniform sampler2D u_tex2; uniform float u_n; uniform float u_n2;
uniform sampler2D u_lit; uniform vec4 u_litp;  // 2.5D lit sprites: x=rows, y=quality (1 medium, 2 high), z=emissive gain, w=light height
void main(){
  float k=v_uvk.z;
  float lit=k>=1400.0?1.0:0.0;  // kind 1500 + asset: a 2.5D lit sprite (albedo | normal | emissive rows of u_lit)
  k-=lit*1500.0;
  float big=(lit<0.5&&k>=900.0)?1.0:0.0;  // kind + 1000: a cell of the high-resolution boss atlas (u_tex2)
  k-=big*1000.0;
  float add=k>=150.0?1.0:0.0;
  k-=add*200.0;
  vec4 c;
  if(lit>0.5){
    float row=floor(k+0.5); vec2 l=clamp(v_uvk.xy*0.5+0.5,0.003,0.997);
    float ry=(row+l.y)/u_litp.x;
    vec4 a=texture(u_lit,vec2(l.x/3.0,ry));
    if(row>2.5){ c=vec4(a.rgb*v_col.rgb,a.a*v_col.a); } else {  // row 3: pre-lit floor, a single fetch
    vec4 nm=texture(u_lit,vec2((1.0+l.x)/3.0,ry));
    vec3 N=normalize(nm.rgb*2.0-1.0);
    vec3 L=normalize(vec3(v_lt,u_litp.w));
    float diff=max(dot(N,L),0.0);
    vec3 col=a.rgb*(0.40+0.80*diff);
    if(u_litp.y>1.5){ vec3 Hh=normalize(L+vec3(0.0,0.0,1.0)); col+=vec3(0.85,0.92,1.0)*pow(max(dot(N,Hh),0.0),26.0)*nm.a*0.75; }
    vec3 em=texture(u_lit,vec2((2.0+l.x)/3.0,ry)).rgb*u_litp.z;
    c=vec4((col+em)*v_col.rgb, a.a*v_col.a); }
  } else if(k>4.5){ float cell=floor(k-4.5); float nn=big>0.5?u_n2:u_n; float cx=mod(cell,nn); float cy=floor(cell/nn);
    vec2 l=clamp(v_uvk.xy*0.5+0.5,0.004,0.996); vec4 t=big>0.5?texture(u_tex2,(vec2(cx,cy)+l)/nn):texture(u_tex,(vec2(cx,cy)+l)/nn);
    c=vec4(t.rgb/max(t.a,0.001)*v_col.rgb, t.a*v_col.a);
  } else {
    vec2 uv=v_uvk.xy; float d=length(uv); float a=1.0;
    if(k<0.5){ a=1.0-smoothstep(0.84,1.0,d); }
    else if(k<1.5){ float t=clamp(1.0-d,0.0,1.0); a=t*t*t*(t*(t*6.0-15.0)+10.0); a=pow(t,2.0)*0.9+a*0.1; }
    else if(k<2.5){ a=smoothstep(0.66,0.84,d)*(1.0-smoothstep(0.92,1.0,d)); }
    else if(k<3.5){ a=smoothstep(-1.0,0.55,uv.x)*(1.0-smoothstep(0.88,1.0,uv.x))*(1.0-smoothstep(0.15,1.0,abs(uv.y))); }
    c=vec4(v_col.rgb, v_col.a*a);
  }
  o=vec4(c.rgb*c.a, add>0.5?0.0:c.a);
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

}  // namespace

bool Renderer::init() {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glClearColor(0, 0, 0, 1);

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
    litU_ = glGetUniformLocation(program_, "u_lit"); litPU_ = glGetUniformLocation(program_, "u_litp");
    tex2U_ = glGetUniformLocation(program_, "u_tex2"); n2U_ = glGetUniformLocation(program_, "u_n2");
    glGenBuffers(1, &vbo_);
    glGenBuffers(4, vboRing_);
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
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, bossAtlas_ ? bossAtlas_ : atlas_); glActiveTexture(GL_TEXTURE0);  // boss atlas (or the main one when there is none)
    if (litAtlas_ && litQ_ > 0) {
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, litAtlas_); glActiveTexture(GL_TEXTURE0);
        glUniform1i(litU_, 2); glUniform4f(litPU_, (float)litRows_, (float)litQ_, litQ_ > 1 ? 1.0f : .8f, kLightZ);
    } else if (litU_ >= 0) { glUniform1i(litU_, 1); glUniform4f(litPU_, 1, 1, 1, kLightZ); }  // sampler must never point at a missing texture
    glUniform1i(tex2U_, 1); glUniform1f(n2U_, (float)(bossAtlasN_ > 0 ? bossAtlasN_ : 1));
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);  // premultiplied output for both normal and additive primitives (see the fragment shader)
    const auto tf0 = std::chrono::steady_clock::now();
    glBindBuffer(GL_ARRAY_BUFFER, vboRing_[vboNext_]);
    vboNext_ = (vboNext_ + 1) & 3;
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts_.size() * sizeof(float)), verts_.data(), GL_DYNAMIC_DRAW);
    const GLsizei stride = kStride * sizeof(float);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, (const void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (const void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, (const void*)(5 * sizeof(float)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, stride, (const void*)(9 * sizeof(float)));
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(verts_.size() / kStride));
    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glDisableVertexAttribArray(3);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    perfVerts += (int)(verts_.size() / kStride); perfDraws++;
    for (size_t i = 0; i + 3 * kStride <= verts_.size(); i += 3 * kStride) {  // NDC area (full screen = 4), clipped to the screen box per triangle bounds
        const float* a = &verts_[i]; const float* b = a + kStride; const float* c = b + kStride;
        float area = std::fabs((b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])) * .5f;
        const float minx = std::min({a[0], b[0], c[0]}), maxx = std::max({a[0], b[0], c[0]}), miny = std::min({a[1], b[1], c[1]}), maxy = std::max({a[1], b[1], c[1]});
        const float bw = maxx - minx, bh = maxy - miny;
        if (bw > 0 && bh > 0) area *= (std::max(0.0f, std::min(maxx, 1.0f) - std::max(minx, -1.0f)) * std::max(0.0f, std::min(maxy, 1.0f) - std::max(miny, -1.0f))) / (bw * bh);
        perfOver += area * .25f;
    }
    { const double fm = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tf0).count(); perfFlushMs += fm; if (perfDraws >= 1 && perfDraws <= 3) perfF[perfDraws - 1] = fm; }
    verts_.clear();
}

// Switching between normal and additive no longer flushes: the mode is stored per vertex (kind + 200), so submission order is
// kept and each layer goes out as one batch.
void Renderer::setMode(bool additive) { additive_ = additive; }

void Renderer::push(float px, float py, float u, float v, float kind, Col c) {
    const float data[kStride] = {px / vw_ * 2.0f - 1.0f, 1.0f - py / vh_ * 2.0f, u, v, kind + (additive_ ? 200.0f : 0.0f), c.r, c.g, c.b, c.a, curLx_, curLy_};
    verts_.insert(verts_.end(), data, data + kStride);
}

void Renderer::quad(float cx, float cy, float hx, float hy, float ang, float kind, Col c, bool additive) {
    if (c.a <= 0.003f) return;
    if (bossHiMask_) {  // designed bosses with a 512 px render: body (atlas cell 15+id) / detached layer (55+id) come from the boss atlas
        const int bc = (int)kind - 5;
        if (bc >= 15 && bc < 23 && (bossHiMask_ >> (bc - 15) & 1)) kind = 1005.0f + (float)(bc - 15);
        else if (bc >= 55 && bc < 63 && (bossHiMask_ >> (8 + bc - 55) & 1)) kind = 1005.0f + (float)(8 + bc - 55);
    }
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


// ---- 2.5D lit sprites (visual-25d): one fixed key light (from the upper left, high), maps baked by tools/asset25d.
// World light direction on screen (y down) and its height; objects rotate, so the light is rotated into each sprite's own frame per vertex.
static constexpr float kLightX = -0.50f, kLightY = -0.62f;

void Renderer::litQuad(float cx, float cy, float hx, float hy, float ang, int asset, Col c, bool additive) {
    const float ca = std::cos(ang), sa = std::sin(ang);  // world -> object: rotate by -ang
    curLx_ = kLightX * ca + kLightY * sa; curLy_ = -kLightX * sa + kLightY * ca;
    quad(cx, cy, hx, hy, ang, 1500.0f + (float)asset, c, additive);
    curLx_ = curLy_ = 0;
}

// Soft contact shadow under a lit object: a dark soft glow pushed away from the light (cheap: one batched quad).
void Renderer::litShadow(float cx, float cy, float rx, float ry, float ang, float depth, float alpha) {
    quad(cx - kLightX * depth, cy - kLightY * depth, rx, ry, ang, 1, C({0, 0, 0}, alpha), false);
}

// Arena floor: seamless deck-plate tile (512 px cell = 480 px period + 16 px wrapped gutter), scrolls 1:1 with the world.
void Renderer::drawFloor(const Game& g, float W, float H) {
    const float S = H * 0.46f, hs = S * .5f * (512.0f / 480.0f);
    auto wrap = [&](float v) { return std::fmod(std::fmod(v, S) + S, S) - S; };
    const float x0 = wrap(W * .5f - g.playerX * H * .5f), y0 = wrap(H * .5f + g.playerY * H * .5f);
    for (float y = y0; y < H + S; y += S)
        for (float x = x0; x < W + S; x += S) litQuad(x + S * .5f, y + S * .5f, hs, hs, 0, LA_FLOORLIT, C({.62f, .62f, .62f}, 1), false);  // dimmed: the floor must stay behind the gameplay (OLED look)
}

// Player ship look (owner 75/76): drawn half-size per skin (narrow hulls get a little more so they don't look thin next to enemies),
// and the bullet colour of each ship (crits stay one shared colour, see drawBullets).
static constexpr float kShipLen = 0.95f, kShipBeam = 1.22f;  // owner: broader ship: hull length x0.95, beam x1.22 (the sprites are long and thin)
static constexpr float kShipHalf = 31.0f;  // owner: back to the ORIGINAL on-screen length (about 58 px; the designed sprites fill their quad more than the old art, 40.625 * 0.906)
static const float kShipScale[8] = {1.0f, 1.04f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
static const float kSkinBullet[8][3] = {{.35f, .85f, 1}, {1, .35f, .3f}, {.6f, .88f, 1}, {.3f, 1, .5f}, {1, .84f, .3f}, {.75f, .45f, 1}, {1, .55f, .15f}, {.7f, .65f, 1}};

// Spectral ship: the atlas cell drawn as a 12x12 grid whose wing vertices sway like a spirit (centre line stays rigid).
void Renderer::skinMesh(float cx, float cy, float hx, float hy, float ang, float kind, Col c, bool additive, float t, float amp) {
    if (c.a <= 0.003f) return;
    setMode(additive);
    const int N = 12;
    const float ca = std::cos(ang), sa = std::sin(ang);
    float X[(N + 1) * (N + 1)], Y[(N + 1) * (N + 1)];
    for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) {
        const float lx = -1.0f + 2.0f * i / N, ly = -1.0f + 2.0f * j / N, al = std::fabs(ly);
        const float w = std::clamp((al - .2f) / .8f, 0.0f, 1.0f), w2 = w * w * (3 - 2 * w);
        float dx = amp * w2 * (.05f * std::sin(t * 3.1f + al * 4.0f + lx * 1.5f) + .035f * ly * std::sin(t * 1.7f)) * hx;
        float dy = amp * w2 * .075f * std::sin(t * 2.6f + lx * 2.2f - al * 2.2f) * hy * (ly < 0 ? -1.0f : 1.0f);
        const float lxp = lx * hx + dx, lyp = ly * hy + dy;
        X[j * (N + 1) + i] = cx + lxp * ca - lyp * sa;
        Y[j * (N + 1) + i] = cy + lxp * sa + lyp * ca;
    }
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
        const int a = j * (N + 1) + i, b = a + 1, d = a + N + 1, e = d + 1;
        const float u0 = -1.0f + 2.0f * i / N, u1 = -1.0f + 2.0f * (i + 1) / N, v0 = -1.0f + 2.0f * j / N, v1 = -1.0f + 2.0f * (j + 1) / N;
        push(X[a], Y[a], u0, v0, kind, c); push(X[b], Y[b], u1, v0, kind, c); push(X[e], Y[e], u1, v1, kind, c);
        push(X[a], Y[a], u0, v0, kind, c); push(X[e], Y[e], u1, v1, kind, c); push(X[d], Y[d], u0, v1, kind, c);
    }
}

// Companion wing flap: the atlas cell as a 10x10 grid; wing vertices (|lateral| beyond a rigid body strip) fold toward the body and sweep back
// as flap goes -1..1, so one still image beats its wings.
void Renderer::flapMesh(float cx, float cy, float hx, float hy, float ang, float kind, Col c, bool additive, float flap) {
    if (c.a <= 0.003f) return;
    setMode(additive);
    const int N = 10;
    const float ca = std::cos(ang), sa = std::sin(ang);
    float X[(N + 1) * (N + 1)], Y[(N + 1) * (N + 1)];
    for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) {
        const float lx = -1.0f + 2.0f * i / N, ly = -1.0f + 2.0f * j / N, al = std::fabs(ly);
        const float w = std::clamp((al - .18f) / .82f, 0.0f, 1.0f), w2 = w * w * (3 - 2 * w);
        const float lat = ly * (1 - .38f * flap * w2);
        const float back = -.16f * w2 * w2 * flap;
        const float lxp = (lx + back) * hx, lyp = lat * hy;
        X[j * (N + 1) + i] = cx + lxp * ca - lyp * sa;
        Y[j * (N + 1) + i] = cy + lxp * sa + lyp * ca;
    }
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
        const int a = j * (N + 1) + i, b = a + 1, d = a + N + 1, e = d + 1;
        const float u0 = -1.0f + 2.0f * i / N, u1 = -1.0f + 2.0f * (i + 1) / N, v0 = -1.0f + 2.0f * j / N, v1 = -1.0f + 2.0f * (j + 1) / N;
        push(X[a], Y[a], u0, v0, kind, c); push(X[b], Y[b], u1, v0, kind, c); push(X[e], Y[e], u1, v1, kind, c);
        push(X[a], Y[a], u0, v0, kind, c); push(X[e], Y[e], u1, v1, kind, c); push(X[d], Y[d], u0, v1, kind, c);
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
// Designed enemy sprites (owner 80): nose-right art in atlas cell 108+type drawn with idle hover/roll, per-type motion, engine
// plumes at the nozzles found on the sprite, an additive "lit" pass that makes the emissive parts breathe, and attack telegraphs.
void Renderer::drawEnemyArt(const Game& g, const Fx& fx, const Enemy& e, float px, float py, float face, Rgb c, float alpha, float spawnK, float spawnA) {
    const float t = fx.time, r = e.r, ph = e.phase;
    const int cell = 108 + e.type;
    float half = r * 2.0f * spawnK, rot = face, sy = 1, al = alpha * spawnA;
    const float sw = std::sin(t * 1.6f + ph);
    float ox = -std::sin(face) * sw * r * .06f, oy = std::cos(face) * sw * r * .06f;  // hover bob across the facing axis
    rot += std::sin(t * 1.1f + ph * 1.7f) * .045f;                                      // slight roll
    float lit = .08f + .07f * (.5f + .5f * std::sin(t * 3.1f + ph));
    switch (e.type) {
        case SWARM: sy = .72f + .28f * std::fabs(std::sin(t * 26 + ph)); break;        // wing flap
        case VORTEX: rot = t * 2.4f + ph; ox = oy = 0; lit *= 1.6f; break;
        case SHOCKER: rot = t * 1.0f + ph; ox = oy = 0; lit *= 1.0f + .8f * std::max(0.0f, std::sin(t * 9 + ph)); break;
        case ORBITER: rot = t * .9f + ph; ox = oy = 0; break;
        case HIVE: case TANK: case GUARDIAN: case JUGGERNAUT: case CARRIER: half *= 1 + .025f * std::sin(t * 2.0f + ph); rot = face + std::sin(t * .8f + ph) * .02f; break;
        case GHOST: case WRAITH: case PHANTOM: al *= .8f + .2f * std::sin(t * 3 + ph); break;
        case BERSERKER: lit *= e.hp < e.maxHp * .45f ? 2.5f : 1.0f; break;
        default: break;
    }
    Rgb tint = Rgb{1, 1, 1};
    if (e.owner > 0) tint = c;
    if (e.frozen > 0) tint = Rgb{.72f, .9f, 1};
    const float cx = px + ox, cy = py + oy;
    // engine plumes behind the hull
    static const bool kFlame[kEnemyTypeCount] = {0, 1, 0, 1, 0, 0, 0, 1, 1, 0, 0, 0, 1, 1, 0, 0, 1, 0, 1, 1, 1, 0, 0, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 1};
    if (kFlame[e.type] && e.frozen <= 0 && e.hp > 0) {
        const EnemyArtNoz& nz = kEnemyArt[e.type];
        const float cr = std::cos(rot), sr = std::sin(rot);
        const float power = e.type == DASHER ? (e.state == 2 ? 2.4f : (e.state == 1 ? .3f : .6f)) : (e.type == SPEEDER || e.type == ASSASSIN ? 1.1f : .75f);
        const Rgb hot = lighten(c, .55f);
        for (int i = 0; i < nz.n; i++) {
            const float lx = nz.p[i][0] * half, ly = nz.p[i][1] * half;
            const float bx = cx + lx * cr - ly * sr, by = cy + lx * sr + ly * cr;
            const float flick = .88f + .08f * std::sin(t * 41 + ph + i * 1.9f) + .04f * std::sin(t * 97 + i);
            const float len = half * (.28f + .30f * power) * flick, wid = half * std::min(.14f, std::max(.05f, nz.p[i][2] * .55f)) * (.92f + .08f * std::sin(t * 57 + i));
            quad(bx - cr * len * .5f, by - sr * len * .5f, len * .5f, wid, rot, 1, C(hot, .55f * al), true);
            quad(bx - cr * len * .3f, by - sr * len * .3f, len * .3f, wid * .45f, rot, 1, C({1, 1, 1}, .7f * al), true);
        }
    }
    const bool lit25 = litOn() && e.type == TANK;  // visual-25d prototype: the baked 3D tank
    if (lit25) {
        const float lh = half * .66f;  // the baked model fills its quad edge to edge (the legacy sprite does not): same on-screen footprint
        litShadow(cx, cy, lh * .95f, lh * .85f, rot, 6.0f, .50f * al);
        litQuad(cx, cy, lh, lh * sy, rot, LA_TANK, C(tint, al), false);
    } else {
        quad(cx, cy, half, half * sy, rot, 5.0f + (float)cell, C(tint, al), false);
        quad(cx, cy, half, half * sy, rot, 5.0f + (float)cell, C(lighten(c, .35f), lit * al), true);  // emissive parts breathe
    }
    {   // hit flash: a short white pass (and a tiny pop) whenever the enemy lost hp since the last frame
        if (hpSeen_.size() > 600) hpSeen_.clear();
        auto it = hpSeen_.find(e.uid);
        if (it == hpSeen_.end()) it = hpSeen_.emplace(e.uid, std::make_pair(e.hp, -1.0f)).first;
        if (e.hp < it->second.first - .01f) it->second.second = t + .10f;
        it->second.first = e.hp;
        const float k = std::clamp((it->second.second - t) / .10f, 0.0f, 1.0f);
        if (k > 0) { if (lit25) litQuad(cx, cy, half * .66f * (1 + .05f * k), half * .66f * sy * (1 + .05f * k), rot, LA_TANK, C({1, 1, 1}, .65f * k * al), true); else quad(cx, cy, half * (1 + .05f * k), half * sy * (1 + .05f * k), rot, 5.0f + (float)cell, C({1, 1, 1}, .65f * k * al), true); }
    }
    const float fx0 = std::cos(face), fy0 = std::sin(face);
    switch (e.type) {  // telegraphs
        case SHOOTER: { const float k = std::clamp(1 - e.shot / .9f, 0.0f, 1.0f); if (k > .05f) glow(cx + fx0 * half * .62f, cy + fy0 * half * .62f, r * (.5f + .7f * k), C({1, .27f, .4f}, k * al)); break; }
        case SNIPER: { const float k = std::clamp(1 - e.shot / .8f, 0.0f, 1.0f); if (k > .05f) glow(cx + fx0 * half * .85f, cy + fy0 * half * .85f, r * (.4f + .8f * k), C({1, .2f, .33f}, k * al)); break; }
        case BOMBER: {  // fuse blinks faster the closer the player is
            const float d = std::hypot(g.playerX - e.x, g.playerY - e.y) * vh_ * .5f;
            const float k = .5f + .5f * std::sin(t * (4 + 14 * (1 - std::clamp(d / 320.0f, 0.0f, 1.0f))));
            glow(cx, cy, r * 1.1f, C({1, .25f, .05f}, (.2f + .6f * k) * al)); break;
        }
        case HEALER: {
            glow(cx, cy, r * 1.6f, C({.5f, 1, .7f}, (.14f + .08f * std::sin(t * 2.4f + ph)) * al));
            const float hp2 = (3.0f - e.timer) / .7f;
            if (hp2 >= 0 && hp2 < 1) ringShape(cx, cy, (1 + hp2 * 2.2f) * r, C({.5f, 1, .7f}, (1 - hp2) * .9f * al));
            break;
        }
        default: break;
    }
}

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
// ------------------------------------------------------------------ biomebg.js
namespace {
int bgHash(const char* str) {
    int h = 7;
    for (const char* p = str; *p; p++) h = (int)((unsigned)h * 31u + (unsigned)(unsigned char)*p);
    return std::abs(h) + 11;
}
const char* const kSceneKeys[kBgSceneCount] = {"e:rift", "e:neoncity", "e:volcanic", "e:frozen", "e:toxic", "e:void", "s:green", "s:blue", "s:purple", "s:ice", "s:toxic",
    "s:crystal", "s:grey", "s:red", "s:gold", "s:brown", "s:shadow", "s:ocean", "s:space", "s:neon", "s:ghost", "s:dimension", "s:matrix", "s:hell", "s:void", "s:heart"};
}  // namespace

void Renderer::ellipseStroke(float cx, float cy, float rx, float ry, float rot, float w, Col c) {
    if (c.a <= .003f) return;
    const int n = std::clamp((int)(std::max(rx, ry) * .5f), 20, 80);
    const float cr = std::cos(rot), sr = std::sin(rot);
    float px0 = 0, py0 = 0;
    for (int i = 0; i <= n; i++) {
        const float a = i * 6.2831853f / n, ex = std::cos(a) * rx, ey = std::sin(a) * ry;
        const float x = cx + ex * cr - ey * sr, y = cy + ex * sr + ey * cr;
        if (i) line(px0, py0, x, y, w, c);
        px0 = x; py0 = y;
    }
}

void Renderer::buildBg(int scene) {
    bgBuilt_ = scene; bgW_ = vw_; bgH_ = vh_;
    const float W = (float)vw_, H = (float)vh_;
    const BgScene& sc = kBgScenes[scene];
    bgSeed_ = (unsigned)bgHash(kSceneKeys[scene]) % 2147483647u; if (!bgSeed_) bgSeed_ = 1;
    bgStars_.clear(); bgBand_.clear(); bgParts_.clear(); bgNear_.clear(); bgGal_.clear(); bgMeteor_ = {false, 0, 0, 0};
    static const float L[3][4] = {{34, .7f, 3, .32f}, {14, 1.0f, 7, .45f}, {4, 1.3f, 13, .6f}};  // owner 43: far fewer, dimmer stars
    for (int l = 0; l < 3; l++)
        for (int i = 0; i < (int)L[l][0]; i++) {
            BgStar st{};
            st.x0 = bgR() * W; st.y0 = bgR() * H; st.s = L[l][1] * (.8f + bgR() * .5f); st.sp = L[l][2]; st.a = L[l][3]; st.L = l;
            st.ph = bgR() * 6.28f; st.w = .5f + bgR() * 1.4f; st.accent = bgR() < .4f;
            bgStars_.push_back(st);
        }
    for (int i = 0; i < 36; i++) {
        BgBand b{}; b.u = bgR(); const float o1 = bgR(), o2 = bgR(), o3 = bgR(); b.off = (o1 + o2 + o3 - 1.5f) * 22; b.s = .5f + bgR() * .5f; b.a = .1f + bgR() * .18f;
        bgBand_.push_back(b);
    }
    const int dense = sc.dense ? 2 : 1;
    for (int si = 0; si < sc.nsig; si++) {
        int n = 0;
        switch (sc.sig[si]) { case SG_EMBER: n = 11; break; case SG_SNOW: n = 12; break; case SG_SPORE: n = 9; break; case SG_BUBBLE: n = 6; break; case SG_FIREFLY: n = 7; break;
            case SG_DUST: n = 9; break; case SG_SPARKLE: n = 6; break; case SG_CODE: n = 7 * dense; break; case SG_DATA: n = 22; break; case SG_ORBIT: n = 22; break; case SG_ASH: n = 11; break; default: break; }
        for (int j = 0; j < n; j++) {
            BgPart q{}; q.k = sc.sig[si]; q.x = bgR() * W; q.y = bgR() * H; q.s = .8f + bgR() * 1.4f; q.v = .5f + bgR(); q.ph = bgR() * 6.28f; q.a = bgR() * 6.28f; q.rad = 40 + bgR() * 180; q.len = 20 + bgR() * 40;
            bgParts_.push_back(q);
        }
    }
    for (int i = 0; i < 5; i++) { BgNear n{}; n.x = bgR() * W; n.y = bgR() * H; n.r = 5 + bgR() * 5; n.v = 2 + bgR() * 4; bgNear_.push_back(n); }
    bgNextM_ = 3 + bgR() * 6; bgPulseT_ = bgR() * 5;
    for (int m = 0; m < sc.nlm; m++)
        if (sc.lm[m].t == LM_GALAXY)
            for (int i = 0; i < 150; i++) { const float tt = std::pow(bgR(), .8f); BgGal d{}; d.a = (i % 2) * 3.14159265f + tt * 5.2f + (bgR() - .5f) * .5f; d.r = tt; d.s = .5f + bgR() * .8f; d.o = .08f + bgR() * .16f; bgGal_.push_back(d); }
    bgCx0_ = sc.nlm ? sc.lm[0].x * W : W * .5f; bgCy0_ = sc.nlm ? sc.lm[0].y * H : H * .3f;
}

void Renderer::drawBgLandmark(int idx, float t, float px, float py) {
    const BgScene& sc = kBgScenes[bgBuilt_];
    const BgLm& m = sc.lm[idx];
    const float W = (float)vw_, H = (float)vh_, LR = m.r * H, LX = m.x * W - px * .012f, LY = m.y * H - py * .012f;
    const Rgb c = hexRgb(sc.glow), c2 = hexRgb(sc.c2);
    auto body = [&](float cx, float cy, float r, float fa, float sa) {  // radial fill fa (lit upper-left) fading to fa/4, plus a 1px rim
        disc(cx, cy, r, C(c, fa * .45f)); disc(cx - r * .12f, cy - r * .12f, r * .78f, C(c, fa * .4f)); disc(cx - r * .25f, cy - r * .25f, r * .4f, C(c, fa * .3f));
        (void)sa;
    };
    switch (m.t) {
        case LM_PLANET: case LM_MOON:
            body(LX, LY, LR, m.t == LM_PLANET ? .13f : .11f, .16f);
            if (m.t == LM_MOON) { static const float cr[3][3] = {{-.3f, -.2f, .2f}, {.25f, .15f, .14f}, {-.1f, .4f, .1f}}; for (auto& q : cr) disc(LX + q[0] * LR, LY + q[1] * LR, q[2] * LR, C({0, 0, 0}, .08f)); }
            if (m.ring) glow(LX, LY, LR * 1.7f, C(c2, .07f));
            break;
        case LM_SUN: {
            const float r = LR * (1 + std::sin(t * .5f) * .01f);
            const Rgb col = m.col ? hexRgb(m.col) : c;
            glow(LX, LY, r * 2.0f, C(col, .16f * 2.2f));
            disc(LX, LY, r, C(col, .2f));
            break;
        }
        case LM_HOLE: {
            const float rr = LR * .42f;
            glow(LX, LY, rr * 3.2f, C(c2, .16f));
            disc(LX, LY, rr, C({0, 0, 0}, 1));
            break;
        }
        case LM_GALAXY: {
            const float rot = t * .012f, cr = std::cos(-.4f), sr = std::sin(-.4f);
            glow(LX, LY, LR * .35f, C(c2, .12f * 2.2f));
            for (size_t i = 0; i < bgGal_.size(); i++) {
                const BgGal& d = bgGal_[i];
                const float ex = std::cos(d.a + rot) * d.r * LR, ey = std::sin(d.a + rot) * d.r * LR * .45f;
                const float x = LX + ex * cr - ey * sr, y = LY + ex * sr + ey * cr;
                quad(x + d.s * .5f, y + d.s * .5f, d.s * .5f, d.s * .5f, 0, 4, C(i % 3 ? c : c2, d.o), false);
            }
            break;
        }
        case LM_ECLIPSE:
            disc(LX, LY, LR, C({0, 0, 0}, 1));
            glow(LX, LY, LR * 1.5f, C(c2, .14f));
            break;
        case LM_BIGSTAR: {
            const float beat = std::max(0.0f, std::sin(t * 1.6f)) * std::max(0.0f, std::sin(t * 3.2f + .6f)), rs = LR * (1 + beat * .5f);
            glow(LX, LY, rs * 2.2f, C(c2, .3f * 2.2f));
            disc(LX, LY, 2.2f, C({1, 1, 1}, .85f));
            break;
        }
    }
}

void Renderer::drawBackground(const Game& g, const Fx& fx) {
    static const int kEndlessScene[kBiomeCount] = {0, 2, 3, 4, 5};  // rift, volcanic, frozen, toxic, void
    const int scene = g.storyLevel > 0 ? 6 + std::clamp((g.storyLevel - 1) / 10, 0, 19) : kEndlessScene[std::clamp(fx.biomeIndex, 0, kBiomeCount - 1)];
    if (scene != bgBuilt_ || vw_ != bgW_ || vh_ != bgH_) buildBg(scene);
    float dt = fx.time - bgLast_;
    bgLast_ = fx.time;
    if (!(dt > 0) || dt > .05f) dt = .016f;
    bgT_ += dt;
    const float t = bgT_, W = (float)vw_, H = (float)vh_;
    const float px = g.playerX * H * .5f, py = -g.playerY * H * .5f;  // JS player position in px (y down)
    const BgScene& sc = kBgScenes[scene];
    const Rgb ci = scale(hexRgb(sc.inner), .22f), co = Rgb{0, 0, 0},  // OLED: deep black field, only a faint tint in the middle
                   c = hexRgb(sc.glow), c2 = hexRgb(sc.c2);
    auto wr = [](float v, float m) { return std::fmod(std::fmod(v, m) + m, m); };
    rect(0, 0, W, H, C(ci, 1), C(ci, 1), C(co, 1), C(co, 1), false);
    if (litOn()) drawFloor(g, W, H);  // visual-25d: lit deck plates over the field (the nebula banks still drift above them)
    const float wprog = std::clamp((float)((g.wave - 1) % kWavesPerBiome) / (float)(kWavesPerBiome - 1), 0.0f, 1.0f);  // progress through the biome
    const float atmo = .8f + .5f * wprog;  // the world slowly intensifies as the biome goes on
    {  // OLED depth: slow volumetric nebula banks (soft overlapping lobes) drifting at different parallax depths over the black field
        auto fr = [](float v) { return v - std::floor(v); };
        for (int i = 0; i < 7; i++) {
            const float sd = (float)i * 7.13f + 1.7f, f = .012f + .012f * (float)(i % 3), R = H * (.20f + .09f * (float)((i * 5) % 4));
            const float bx = fr(std::sin(sd) * 43758.5f) * (W + 600), by = fr(std::sin(sd * 1.7f) * 24634.6f) * (H + 600);
            const float cx = wr(bx - px * f + t * (1.5f + (float)(i % 3)), W + 600) - 300, cy = wr(by - py * f + std::sin(t * .07f + sd) * 24, H + 600) - 300;
            const Rgb nc = scale((i & 1) ? c2 : c, .85f);
            const float br = (.78f + .22f * std::sin(t * .18f + sd)) * atmo;
            for (int k = 0; k < 4; k++) {
                const float a = sd + (float)k * 1.7f, d = R * (.15f + .12f * (float)k);
                glow(cx + std::cos(a) * d, cy + std::sin(a) * d * .7f, R * (1.0f - .14f * (float)k), C(nc, .042f * br));
            }
            glow(cx, cy, R * .5f, C(scale(nc, 1.2f), .03f * br));
        }
    }

    {  // light drifting fog: wide soft bands that fade in and out now and then, always behind the action (very low alpha)
        for (int i = 0; i < 5; i++) {
            const float sd = (float)i * 3.31f + .5f, sp = 6.0f + (float)(i % 3) * 4.0f;
            const float life = std::max(0.0f, std::sin(t * (.045f + .01f * (float)(i % 2)) + sd));
            const float a = life * life * .055f * (.55f + .9f * wprog);
            if (a < .004f) continue;
            const float fx0 = wr((float)i * W * .37f - px * .02f + t * sp * (i & 1 ? -1.0f : 1.0f), W + 1200) - 600;
            const float fy0 = wr(H * (.12f + .19f * (float)i) - py * .02f + std::sin(t * .05f + sd) * 30, H + 200) - 100;
            const Rgb fc = scale(mix(c, Rgb{.8f, .85f, 1.0f}, .45f), .9f);
            quad(fx0, fy0, W * .75f, H * .075f, .08f * std::sin(sd), 1, C(fc, a), true);
            quad(fx0 + W * .25f, fy0 + H * .02f, W * .5f, H * .05f, -.06f, 1, C(fc, a * .7f), true);
        }
        for (int i = 0; i < 4; i++) {  // out-of-focus bokeh drifting past in the near field: extra depth
            const float sd = (float)i * 5.77f + 2.1f, f = .45f + .1f * (float)i;
            const float bx = wr(std::fmod(std::sin(sd) * 9301.7f, 1.0f) * (W + 400) - px * f + t * 3, W + 400) - 200;
            const float by = wr(std::fmod(std::sin(sd * 2.3f) * 4271.3f, 1.0f) * (H + 400) - py * f, H + 400) - 200;
            glow(bx, by, H * (.10f + .03f * (float)i), C((i & 1) ? c2 : c, .028f));
        }
    }
    {  // (1) explosions light the nebula for a moment, (2) the ship casts a soft tinted light, (3) faint distant light shafts
        for (const Fx::BgLight& L : fx.bgLights) {
            const float u = (fx.time - L.t0) / .9f; if (u < 0 || u > 1) continue;
            float sx, sy; toPx(g, L.x, L.y, sx, sy);
            glow(sx, sy, H * (.42f + .25f * u), C(Rgb{L.r, L.g, L.b}, .10f * L.k * (1 - u) * (1 - u)));
        }
        static const float kShip[8][3] = {{.08f, .78f, 1}, {1, .3f, .25f}, {.35f, .75f, 1}, {.2f, 1, .55f}, {1, .8f, .3f}, {.7f, .4f, 1}, {1, .5f, .15f}, {.55f, .5f, 1}};
        const int si = (skinIdx_ < 0 || skinIdx_ > 7) ? 0 : skinIdx_;
        float ppx2, ppy2; toPx(g, g.playerX, g.playerY, ppx2, ppy2);
        glow(ppx2, ppy2, H * .55f, C(Rgb{kShip[si][0], kShip[si][1], kShip[si][2]}, .045f));
        for (int i = 0; i < 3; i++) {
            const float sd = (float)i * 2.9f + .3f, a = (.5f + .5f * std::sin(t * .06f + sd)) * .022f * (.7f + .6f * wprog);
            const float sx = wr(W * (.2f + .3f * (float)i) + t * 3 * (i & 1 ? -1.0f : 1.0f) - px * .03f, W + 400) - 200;
            quad(sx, H * .5f, W * .05f, H * .85f, .35f + .12f * (float)i - .3f, 1, C(scale(c, .9f), a), true);
        }
    }
    {  // (5) distant comet and a small flyby swarm, rarely and very faint
        const float P = 17.0f, u = std::fmod(t, P) / P, n = std::floor(t / P);
        if (u < .1f) {
            const float v = u / .1f, hy0 = H * (.15f + .5f * (std::fmod(n * .37f, 1.0f)));
            const float hx = -W * .1f + v * W * 1.2f, hy = hy0 + v * H * .18f;
            glow(hx, hy, 9, C(Rgb{.85f, .95f, 1}, .55f));
            for (int k = 1; k <= 8; k++) glow(hx - (float)k * 16, hy - (float)k * 3.5f, 8.0f - (float)k * .7f, C(c, .28f * (1 - (float)k / 9)));
        }
        const float P2 = 29.0f, u2 = std::fmod(t + 11, P2) / P2;
        if (u2 < .14f) {
            const float v = u2 / .14f, yy = H * (.25f + .4f * std::fmod(std::floor((t + 11) / P2) * .53f, 1.0f));
            for (int k = 0; k < 14; k++) disc(W * (1.1f - v * 1.25f) + (float)(k % 5) * 14, yy + std::sin((float)k * 1.9f) * 26 + (float)(k / 5) * 9, 1.4f, C(c2, .32f));
        }
    }
    {  // (6) per-biome signature motion (scene 2 volcanic, 3 frozen, 4 toxic, 5 void)
        const int bi = scene;
        for (int i = 0; i < 6; i++) {
            const float sd = (float)i * 4.1f + 1.3f, bx = wr(std::fmod(std::sin(sd) * 7919.3f, 1.0f) * W - px * .05f, W);
            if (bi == 2) {  // heat shimmer: warm glow columns breathing up from the bottom
                const float a = (.5f + .5f * std::sin(t * .9f + sd)) * .05f;
                quad(bx, H * .95f, W * .06f, H * (.20f + .08f * std::sin(t * .5f + sd)), 0, 1, C(Rgb{1, .38f, .12f}, a), true);
            } else if (bi == 3) {  // crystal glints
                const float a = std::pow(std::max(0.0f, std::sin(t * .8f + sd * 3.0f)), 8.0f);
                const float by = wr(std::fmod(std::sin(sd * 1.9f) * 6113.7f, 1.0f) * H - py * .05f, H);
                if (a > .02f) { quad(bx, by, 22, 1.2f, 0, 1, C(Rgb{.8f, .93f, 1}, a * .5f), true); quad(bx, by, 1.2f, 22, 0, 1, C(Rgb{.8f, .93f, 1}, a * .5f), true); }
            } else if (bi == 4) {  // toxic: pulsing spore halos
                const float by = wr(std::fmod(std::sin(sd * 1.9f) * 6113.7f, 1.0f) * H - py * .05f, H);
                glow(bx, by, 60 + 26 * std::sin(t * .7f + sd), C(c, .03f * (.6f + .4f * std::sin(t * 1.1f + sd))));
            } else if (bi == 5) {  // void: slow, faint warping rings
                ellipseStroke(W * .5f - px * .04f, H * .5f - py * .04f, W * (.25f + .12f * (float)i + .02f * std::sin(t * .3f + sd)), H * (.18f + .09f * (float)i), t * .02f * (float)(i + 1), 1.2f, C(c, .022f));
            }
        }
    }
    {  // (7) very fine film grain (kept extremely faint so the OLED blacks stay clean)
        unsigned h = (unsigned)(t * 60.0f) * 2654435761u;
        for (int i = 0; i < 70; i++) {
            h = h * 1664525u + 1013904223u; const float gx = (float)(h >> 8 & 0xffff) / 65535.0f * W;
            h = h * 1664525u + 1013904223u; const float gy = (float)(h >> 8 & 0xffff) / 65535.0f * H;
            quad(gx, gy, .8f, .8f, 0, 4, C(Rgb{1, 1, 1}, .05f), false);
        }
    }
    for (const BgBand& b : bgBand_) {  // far star band
        const float bw = std::fmod(t * 2.5f, W);
        const float bx = wr(b.u * W * 1.3f - W * .15f + bw * .3f - px * .03f, W), by = wr(H * .82f - b.u * H * .62f + b.off - py * .03f, H);
        quad(bx + b.s * .5f, by + b.s * .5f, b.s * .5f, b.s * .5f, 0, 4, C(c, b.a), false);
    }
    for (BgStar& s : bgStars_) {  // three parallax star layers
        static const float f[3] = {.04f, .12f, .3f};
        s.dx -= s.sp * .3f * dt; s.dy += s.sp * dt;
        const float sx = wr(s.x0 - px * f[s.L] + s.dx, W), sy = wr(s.y0 - py * f[s.L] + s.dy, H);
        const float tw = .55f + .45f * std::sin(t * s.w + s.ph);
        const Rgb col = s.accent ? c : Rgb{1, 1, 1};
        disc(sx, sy, std::max(.6f, s.s), C(col, s.a * tw));
    }
    for (int i = 0; i < sc.nlm; i++) drawBgLandmark(i, t, px, py);

    for (BgPart& q : bgParts_) {  // signature particles
        const float f = .3f;
        auto X = [&]() { return wr(q.x - px * f, W); };
        auto Y = [&]() { return wr(q.y - py * f, H); };
        switch (q.k) {
            case SG_DATA: q.y -= q.v * 8 * dt; if (q.y < -4) q.y = H + 4; { const float a = .3f + .3f * std::sin(t * 2 + q.ph), x = X(), y = Y(); quad(x + q.s * .8f, y + q.s * .8f, q.s * .8f, q.s * .8f, 0, 4, C(c, a), false); } break;
            case SG_EMBER:
                q.y -= q.v * 16 * dt; q.x += std::sin(t * 1.3f + q.ph) * 8 * dt; if (q.y < -4) { q.y = H + 4; q.x = bgR() * W; }
                disc(X(), Y(), q.s, C(std::sin(q.ph) > 0 ? c : c2, .4f + .4f * std::pow(std::sin(t * 5 + q.ph), 2.0f))); break;
            case SG_SNOW: case SG_ASH:
                q.y += q.v * (q.k == SG_ASH ? 7.0f : 13.0f) * dt; q.x += std::sin(t * .8f + q.ph) * 6 * dt; if (q.y > H + 4) { q.y = -4; q.x = bgR() * W; }
                disc(X(), Y(), q.s * .9f, C(q.k == SG_ASH ? c2 : Rgb{1, 1, 1}, q.k == SG_ASH ? .4f : .55f)); break;
            case SG_SPORE:
                q.y -= q.v * 6 * dt; q.x += std::sin(t * .6f + q.ph) * 7 * dt; if (q.y < -4) { q.y = H + 4; q.x = bgR() * W; }
                disc(X(), Y(), q.s * 1.1f, C(c, .3f + .2f * std::sin(t * 2 + q.ph))); break;
            case SG_BUBBLE:
                q.y -= q.v * 10 * dt; q.x += std::sin(t * .9f + q.ph) * 5 * dt; if (q.y < -8) { q.y = H + 8; q.x = bgR() * W; }
                disc(X(), Y(), 1.5f + q.s * 1.4f, C(c, .2f)); break;
            case SG_FIREFLY:
                q.x += std::cos(q.ph + t * .4f) * 8 * dt; q.y += std::sin(q.ph * 1.7f + t * .35f) * 7 * dt;
                disc(X(), Y(), 1.4f, C(c, .6f * std::pow(.5f + .5f * std::sin(t * 1.3f + q.ph * 2), 2.0f))); break;
            case SG_DUST:
                q.x += q.v * (sc.wind ? 22.0f : 7.0f) * dt; q.y += std::sin(t * .5f + q.ph) * 2 * dt; if (q.x > W + 4) { q.x = -4; q.y = bgR() * H; }
                disc(X(), Y(), q.s * .6f, C(c, .24f)); break;
            case SG_SPARKLE: {
                const float a = std::pow(std::max(0.0f, std::sin(t * q.v * .9f + q.ph)), 3.0f);
                if (a > .03f) glow(X(), Y(), 3 + q.s * 2.2f, C(c, a * .5f));
                break;
            }
            case SG_CODE: {
                q.y += q.v * 70 * dt; if (q.y - q.len > H) { q.y = -10; q.x = bgR() * W; }
                const float cx = X(), cy = Y();
                for (int k = 0; k < 4; k++) line(cx, cy - q.len * (1 - k * .25f), cx, cy - q.len * (.75f - k * .25f), 1.0f, C(c, .4f * (k + .5f) / 4));  // gradient 0 -> .4 toward the head
                break;
            }
            case SG_ORBIT: {
                q.a += dt * .12f * q.v;
                const float rr = q.rad * (1 + std::sin(q.ph) * .1f);
                disc(bgCx0_ + std::cos(q.a) * rr * 1.6f, bgCy0_ + std::sin(q.a) * rr * .5f, q.s * .8f, C(q.ph > 3 ? c2 : c, .5f)); break;
            }
            default: break;
        }
    }
    for (const BgNear& n : bgNear_) {  // very faint motes close to the camera
        const float nx = wr(n.x - px * .9f + t * n.v, W + 40) - 20, ny = wr(n.y - py * .9f, H + 40) - 20;
        glow(nx, ny, n.r, C(c, .12f * 1.5f));
    }
    bool pulse = false;
    for (int i = 0; i < sc.nsig; i++) pulse |= sc.sig[i] == SG_PULSE;
    if (pulse) {
        bgPulseT_ += dt;
        const float T = 5.5f, u = std::fmod(bgPulseT_, T) / T;
        (void)u;  // owner 43: the expanding ring was a hard geometric line; scene identity comes from its colours and soft body
    }
    if (sc.meteor) {
        bgNextM_ -= dt;
        if (!bgMeteor_.on && bgNextM_ <= 0) { bgMeteor_ = {true, bgR() * W * 1.2f, -10, 0}; bgNextM_ = 7 + bgR() * 8; }
        if (bgMeteor_.on) {
            bgMeteor_.x -= 130 * dt; bgMeteor_.y += 170 * dt; bgMeteor_.a += dt;
            const float k = std::max(0.0f, 1 - bgMeteor_.a / 1.5f);
            for (int s2 = 0; s2 < 4; s2++) {  // white head fading into the scene colour
                const float u0 = s2 / 4.0f, u1 = (s2 + 1) / 4.0f, al = .8f * k * (1 - (u0 + u1) * .5f);
                line(bgMeteor_.x + 40 * u0, bgMeteor_.y - 52 * u0, bgMeteor_.x + 40 * u1, bgMeteor_.y - 52 * u1, 1.6f, C(mix(Rgb{1, 1, 1}, c, (u0 + u1) * .5f), al));
            }
            if (bgMeteor_.a > 1.5f) bgMeteor_.on = false;
        }
    }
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
    if (g.boss.story) {  // storyBoss.js storyBossDraw: one baked 20-shape texture (3r square), shape-specific spin, phase ring + dots
        const int si = ((g.boss.id % 20) + 20) % 20;
        const float flashA = g.boss.phaseFlash > 0 ? .5f + .5f * std::sin(t * 33.3f) : 1.0f;  // sin(now / 30)
        const StoryBossDef& sd = kStoryBosses[si];
        const Rgb col = g.boss.frozen > 0 ? hexRgb(0xa0d8ff) : hexRgb(sd.color);
        const float tj = t * 2.0f;  // JS: t = now / 500
        const std::string sh = sd.shape;
        float rot = 0;
        if (sh == "octagon" || sh == "circuit") rot = tj * .3f;
        else if (sh == "dragon" || sh == "demon") rot = std::sin(tj) * .1f;
        else if (sh == "crystal") rot = tj * .1f;
        else if (sh == "colossus") rot = tj * .15f;
        else if (sh == "star_big") rot = tj * .4f;
        else if (sh == "portal") rot = tj * .5f;
        else if (sh == "heart") rot = tj * .2f;
        if (atlas_ && atlasN_ >= 11) sprite(88 + si, bx, by, r * 1.5f, g.boss.frozen > 0 ? C(col, flashA) : C({1, 1, 1}, flashA), rot);
        else { disc(bx, by, r, C(col, .13f)); ringShape(bx, by, r, C(col, 1)); disc(bx, by, r * .3f, C(col, 1), true); }
        if (phase >= 2) {
            const float pulseR = r * (1.5f + .1f * std::sin(t * 5.0f));  // sin(now / 200)
            ringShape(bx, by, pulseR, C(col, .14f));
            for (int k = 0; k < phase; k++) {
                const float aa = -kPi / 2 + k * (2 * kPi / 3);
                disc(bx + std::cos(aa) * r * .45f, by + std::sin(aa) * r * .45f, 2.5f * r / 60.0f, C({1, 1, 1}, 1), true);
            }
        }
        return;
    }
    const float ph = (float)g.boss.id * 1.7f;                       // e._nvPh (random per boss in the original)
    // BOSSES[boss.id].color from config.js; frozen bosses turn #a0d8ff; very dark colours use the violet accent()
    static const unsigned kBossCol[20] = {0xff4d6d, 0xff2233, 0x9b6cff, 0xff9f43, 0xa86bff, 0x52f7ff, 0xff2200, 0xa0d8ff, 0xffe66d, 0x4dffb8,
                                          0xc77dff, 0xff5c33, 0xe0e0ff, 0x7a7a90, 0xff00ff, 0x00ffaa, 0x66ccff, 0xff3399, 0xff0066, 0xffffff};
    const Rgb col = g.boss.frozen > 0 ? hexRgb(0xa0d8ff) : hexRgb(kBossCol[((g.boss.id % 20) + 20) % 20]);
    const Rgb accent = (.3f * col.r + .59f * col.g + .11f * col.b) * 255.0f < 70.0f ? hexRgb(0x9d7bff) : col;
    const Rgb auraCol = phase >= 3 ? Rgb{1.0f, .125f, .25f} : accent;  // '#ff2040' from phase 3
    const bool art = atlas_ && atlasN_ >= 9 && bossArtHas(g.boss.id % 20);  // designed art (game/render/BossArt.cpp): its own glows, so the generic ones are softer
    const float aAura = (.14f + .06f * std::sin(t * 2 + ph)) * (phase >= 2 ? 1.5f : 1.0f) * (art ? .55f : 1.0f);
    glow(bx, by, r * 3.6f, C(auraCol, aAura * 2.2f));
    // boss.js bossDrawUnique: entrance grows 0.3 -> 1 over 2.5s with a +-3px tremble; the attack wind-up shakes the body +-4px
    const float entScale = g.boss.entrance > 0 ? .3f + (1.0f - g.boss.entrance / 2.5f) * .7f : 1.0f;
    float jx = bx, jy = by;
    if (g.boss.entrance > 0) { jx += std::sin(t * 131.0f) * 3.0f; jy += std::cos(t * 117.0f) * 3.0f; }
    if (g.boss.telegraph > 0) { const float sh = std::sin(t * 33.0f) * 4.0f; jx += std::sin(t * 151.0f) * sh; jy += std::cos(t * 139.0f) * sh; }
    if (g.boss.postTeleport > 0) {  // blink cooldown: translucent body + mint progress ring
        const float prog = 1.0f - g.boss.postTeleport / 2.0f;
        ringShape(bx, by, r * 1.5f, C(hexRgb(0x4dffb8), .5f));
        for (int i = 0, n = (int)(prog * 40); i < n; i++) {
            const float a = -kPi / 2 + (float)i / 40 * 2 * kPi;
            disc(bx + std::cos(a) * r * 1.5f, by + std::sin(a) * r * 1.5f, 2.5f, C(hexRgb(0x4dffb8), .95f), true);
        }
    }
    if (art) bossArtTick(g, fx);
    if (atlas_ && atlasN_ >= 9) {  // rotating ornament layer (bossRealistic.js `orn`, spin per design; speeds up 45% per phase)
        static const float kSpin[20] = {.4f, -.3f, .55f, -.35f, .3f, .5f, -.5f, .25f, -.3f, .35f, .4f, .3f, .6f, -.45f, .5f, -.4f, .5f, .35f, .6f, -.4f};
        float dtv = t - bossSpinT_; bossSpinT_ = t;
        if (!(dtv > 0) || dtv > .1f) dtv = .016f;
        bossSpin_ += dtv * kSpin[g.boss.id % 20] * (1 + .45f * (phase - 1));
        if (!art) sprite(55 + g.boss.id % 20, jx, jy, r * 1.55f * entScale, C({1, 1, 1}, 1), bossSpin_);
    }
    if (art) drawBossArt(g, fx, jx, jy, r, entScale, phase, accent, g.boss.phaseFlash > 0 ? .5f + .5f * std::sin(t * 33.3f) : 1.0f);
    else if (atlas_) {
        sprite(15 + g.boss.id % 20, jx, jy, r * 1.55f * entScale, C({1, 1, 1}, g.boss.phaseFlash > 0 ? .5f + .5f * std::sin(t * 33.3f) : 1.0f), std::sin(t * .9f + ph) * .05f);  // body sways +-0.05 rad
    } else {
        disc(bx, by, r, C(col, 1));
        disc(bx, by, r * .72f, C({.22f, .04f, .24f}, 1));
        disc(bx, by, r * .22f * (1 + .15f * std::sin(t * 6)), C({1.0f, .55f, .18f}, 1));
    }
    const float pulse = .5f + .5f * std::sin(t * (2.2f + phase * 1.1f) + ph);  // pulsing core
    if (!art) glow(bx, by, r * .7f * (1 + .2f * pulse) * 2.2f, C(auraCol, .18f + .22f * pulse));
    const int n = art ? 0 : 2 + phase;  // orbs circle the boss, neighbours in opposite directions (designed bosses carry their own parts)
    for (int i = 0; i < n; i++) {
        const float a = t * (.9f + .2f * phase) * (i % 2 ? -1.0f : 1.0f) + (float)i / n * 2 * kPi + ph;
        const float rr = r * (1.62f + .08f * std::sin(t * 2 + i));
        const float s2 = (.8f + .3f * std::sin(t * 3 + i * 1.7f));
        const float sx = bx + std::cos(a) * rr, sy = by + std::sin(a) * rr;
        glow(sx, sy, r * .30f * s2, C(auraCol, .55f));
        disc(sx, sy, r * .075f * s2, C({1, .85f, .92f}, .9f), true);
    }
    if (phase >= 2 && !art)  // phase dots, drawn over the body
        for (int k = 0; k < phase; k++) {
            const float aa = -kPi / 2 + k * (2 * kPi / 3) + t * .5f;
            disc(bx + std::cos(aa) * r * .45f, by + std::sin(aa) * r * .45f, r * .035f, C({1, 1, 1}, 1), true);
        }    // realismFX.bossExtras: two pulsing energy layers over the body and a heat ring (now = ms)
    glow(bx, by, r * 2.1f * (1 + std::sin(t * 1000 / 700) * .04f), C(auraCol, (.2f + std::sin(t * 1000 / 420) * .08f) * 2.2f * (art ? .4f : 1.0f)));
    if (!art) glow(bx, by, r * .85f, C({1, 1, 1}, (.1f + std::sin(t * 1000 / 190 + 1) * .05f) * 2.2f));
    strokeCircle(bx, by, r * (1.32f + std::sin(t * 1000 / 520) * .04f), 1.6f, C(auraCol, .22f + std::sin(t * 1000 / 520) * .08f));
}

// ------------------------------------------------------------------ realismFX.js
void Renderer::rxBegin(const Game& g, const Fx& fx) {
    float dt = fx.time - rxLast_;
    rxLast_ = fx.time;
    if (!(dt > 0) || dt > .05f) dt = .016f;
    rxDt_ = dt;
    for (size_t i = rxPuffs_.size(); i-- > 0;) {
        RxPuff& q = rxPuffs_[i];
        q.life += dt;
        if (q.life >= q.max) { rxPuffs_.erase(rxPuffs_.begin() + i); continue; }
        q.x += q.vx * dt; q.y += q.vy * dt;
        const float d = q.spark ? .92f : .97f; q.vx *= d; q.vy *= d;
    }
    if (rxTimers_.size() > 400) rxTimers_.clear();  // uids of dead enemies
    (void)g;
}

void Renderer::rxDamage(int key, float jx, float jy, float r, float pct) {
    if (pct >= .55f || rxDt_ <= 0) return;
    const float sev = 1 - pct / .55f, dt = rxDt_, TAU = 6.2831853f;
    RxTimer& tm = rxTimers_[key];
    if (tm.smoke < 0 && tm.spark < 0) { tm.smoke = rxR() * .2f; tm.spark = rxR() * .4f; }
    tm.smoke -= dt;
    if (tm.smoke <= 0) {
        tm.smoke = .25f - sev * .19f;
        const float a = rxR() * TAU, d = rxR() * r * .5f, vx = (rxR() - .5f) * 18, vy = -14 - rxR() * 16, mx = 1.1f + rxR() * .8f;
        if (rxPuffs_.size() < 160) rxPuffs_.push_back({jx + std::cos(a) * d, jy + std::sin(a) * d, vx, vy, std::max(.5f, r / 20), 0, mx, false});
    }
    if (pct < .28f) {
        tm.spark -= dt;
        if (tm.spark <= 0) {
            tm.spark = .18f + rxR() * .4f;
            const float b = rxR() * TAU, sp = 60 + rxR() * 90, mx = .3f + rxR() * .3f;
            if (rxPuffs_.size() < 160) rxPuffs_.push_back({jx, jy, std::cos(b) * sp, std::sin(b) * sp, .32f + rxR() * .2f, 0, mx, true});
        }
    }
}

void Renderer::rxDrawPuffs(const Game& g) {
    const float H = (float)vh_, pjx = g.playerX * H * .5f, pjy = -g.playerY * H * .5f;
    for (const RxPuff& q : rxPuffs_) {
        const float t = q.life / q.max, sx = vw_ * .5f + (q.x - pjx), sy = vh_ * .5f + (q.y - pjy);
        if (sx < -60 || sx > vw_ + 60 || sy < -60 || sy > vh_ + 60) continue;
        if (q.spark) {
            glow(sx, sy, 32 * q.s * (1 - t * .6f), C(t < .4f ? hexRgb(0xffe9a0) : hexRgb(0xff8a3a), (1 - t) * 2.2f * .9f));
        } else {
            const Rgb col = t < .15f ? hexRgb(0xffb070) : (t < .5f ? hexRgb(0x8a93a8) : hexRgb(0x5c6578));
            { const float rr = 32 * q.s * (.7f + t * 1.5f); quad(sx, sy, rr, rr, 0, 1, C(col, .8f * (1 - t) * std::min(1.0f, t * 8) * 1.1f), false); }
        }
    }
}

// ------------------------------------------------------------------ lifeFX.js (player part)
// JS px <-> screen: the camera follows the player, so the player is always at (ppx, ppy). Positions kept in JS world px (y down).
void Renderer::lxBefore(const Game& g, const Fx& fx, float ppx, float ppy, float aim, int cell, Rgb pc) {
    const float H = vh_ * .5f, jx = g.playerX * H, jy = -g.playerY * H, t = fx.time;
    float dt = t - lxLast_;
    lxLast_ = t;
    if (!(dt > 0) || dt > .1f) dt = .016f;
    lxDt_ = dt;
    // velocity from the camera movement (the original reads p._lastVx/_lastVy)
    if (lxHavePos_) { lxVx_ = (jx - lxPX_) / dt; lxVy_ = (jy - lxPY_) / dt; } else { lxVx_ = lxVy_ = 0; }
    lxPX_ = jx; lxPY_ = jy; lxHavePos_ = true;
    const float cs = std::cos(aim), sn = std::sin(aim), sp = std::hypot(lxVx_, lxVy_), vmax = base::SPEED;
    float tgt = 0;
    if (sp > 5) { const float n = std::clamp(sp / vmax - .05f, 0.0f, 1.0f), c = (lxVx_ * cs + lxVy_ * sn) / sp; tgt = n * (c >= 0 ? .3f + .7f * c : .3f * (1 + c)); }
    lxPw_ += (tgt - lxPw_) * std::min(1.0f, dt * (tgt > lxPw_ ? 10.0f : 5.0f));
    if (fx.lastShot > lxLastShot_) { lxLastShot_ = fx.lastShot; lxKick_ = 1; lxFlash_ = 1; }
    lxKick_ *= std::exp(-dt * 16); lxFlash_ = std::max(0.0f, lxFlash_ - dt * 14);
    const float alt = .5f + .5f * std::sin(t * 2.3f);
    const bool dashing = g.dashT > 0;
    const float vis = dashing ? .65f : 1.0f, off = 6 + alt * 3.5f, half = kShipHalf * kShipScale[(skinIdx_ < 0 || skinIdx_ > 7) ? 0 : skinIdx_];
    quad(ppx + off * .62f, ppy + off, half * 1.1f, half * 1.1f, aim, 5.0f + (float)cell, C({0, 0, 0}, .3f * vis * (1 - alt * .2f)), false);
    quad(ppx + off * .5f, ppy + off * .82f, half * 1.02f, half * 1.02f, aim, 5.0f + (float)cell, C({0, 0, 0}, .2f * vis), false);
    if (dashing) {
        lxGhostT_ -= dt;
        if (lxGhostT_ <= 0) { lxGhostT_ = .018f; lxGhosts_.push_back({jx, jy, aim, 0}); if (lxGhosts_.size() > 18) lxGhosts_.erase(lxGhosts_.begin()); }
    }
    // dash burst rings: already drawn by playerSignature (shockT_); no extra ring here
    dashRingPrev_ = dashing;
    for (size_t i = dashRings_.size(); i-- > 0;) {
        dashRings_[i].life += dt;
        if (dashRings_[i].life >= .38f) { dashRings_.erase(dashRings_.begin() + i); continue; }
        const float u = dashRings_[i].life / .38f, e1 = 1 - (1 - u) * (1 - u);
        const float rx = vw_ * .5f + (dashRings_[i].x - jx), ry = vh_ * .5f + (dashRings_[i].y - jy);
        ringShape(rx, ry, 14 + e1 * 58, C(pc, .75f * (1 - u)));
        glow(rx, ry, 30 + e1 * 40, C(pc, .22f * (1 - u)));
    }
    for (size_t i = lxGhosts_.size(); i-- > 0;) {
        lxGhosts_[i].life += dt;
        if (lxGhosts_[i].life >= .4f) lxGhosts_.erase(lxGhosts_.begin() + i);
    }
    for (const LxGhost& gh : lxGhosts_) {  // additive tinted copies fading out
        const float u = gh.life / .4f;
        quad(vw_ * .5f + (gh.x - jx), vh_ * .5f + (gh.y - jy), half * (1 + u * .12f), half * (1 + u * .12f), gh.rot, 5.0f + (float)cell, C(pc, .38f * (1 - u) * (1 - u)), true);
    }
    for (size_t i = lxStreaks_.size(); i-- > 0;) {  // wing-tip streaks (stepParts)
        LxStreak& q = lxStreaks_[i];
        q.life += dt;
        if (q.life >= q.max) { lxStreaks_.erase(lxStreaks_.begin() + i); continue; }
        q.x += q.vx * dt; q.y += q.vy * dt;
        const float d = std::max(0.0f, 1 - 1.5f * dt); q.vx *= d; q.vy *= d;
    }
    for (const LxStreak& q : lxStreaks_) {
        const float u = q.life / q.max;
        quad(vw_ * .5f + (q.x - jx), vh_ * .5f + (q.y - jy), 64 * q.len * (1 - u * .3f), 1.0f * (1 - u * .5f) + .4f, q.rot, 3, C({.875f, .965f, 1}, q.a * (1 - u) * (1 - u * .4f)), true);
    }
}

void Renderer::lxAfter(const Game& g, const Fx& fx, float ppx, float ppy, float aim, Rgb pc) {
    const float t = fx.time, cs = std::cos(aim), sn = std::sin(aim), pw = lxPw_, kx = -cs * lxKick_ * 2.4f, ky = -sn * lxKick_ * 2.4f;
    const float H = vh_ * .5f, jx = g.playerX * H, jy = -g.playerY * H;
    auto ov = [&](float x, float y, float rad, float a) { glow(x, y, rad, C(pc, a * 2.2f)); };
    if (pw > .04f) {  // engine glow on the hull
        const float fl = .85f + .15f * std::sin(t * 64) * std::sin(t * 23);
        ov(ppx - cs * 15 + kx, ppy - sn * 15 + ky, 32 * (.42f + pw * .38f), (.16f + .34f * pw) * fl);
    }
    if (lxFlash_ > .02f) {  // muzzle flash: glow + crossed sparks
        ov(ppx + cs * 33 + kx, ppy + sn * 33 + ky, 32 * (.3f + .35f * lxFlash_), .85f * lxFlash_);
        const float mx = ppx + cs * 32 + kx, my = ppy + sn * 32 + ky, l = 22 * (.55f * lxFlash_ + .15f), l2 = 22 * (.4f * lxFlash_ + .1f);
        quad(mx, my, l, 1.4f, aim, 4, C({1, 1, 1}, lxFlash_), true);
        quad(mx, my, l2, 1.4f, aim + 1.5707963f, 4, C({1, 1, 1}, lxFlash_), true);
    }
    {  // metallic glint lit from the upper left
        const float LA = -2.35f, k = std::pow(std::max(0.0f, std::cos(aim - LA)), 7.0f), k2 = std::pow(std::max(0.0f, std::cos(aim - LA - 1.5707963f)), 7.0f), kk = std::max(k, k2 * .7f);
        if (kk > .03f) {
            const float PVS = .8f, lx1 = 9 * PVS, ly1 = (k >= k2 ? -1.0f : 1.0f) * 8 * PVS, gx = ppx + cs * lx1 - sn * ly1 + kx, gy = ppy + sn * lx1 + cs * ly1 + ky;
            const float l = 22 * (.34f * kk + .08f);
            quad(gx, gy, l, 1.2f, aim + .6f, 4, C({1, 1, 1}, .55f * kk), true);
            quad(gx, gy, l, 1.2f, aim + .6f + 1.5707963f, 4, C({1, 1, 1}, .55f * kk), true);
        }
    }
    if (pw > .3f) {  // owner: faint wind streaks off both wing tips while the ship moves (the old full-screen parallax lines stay removed)
        lxAcc_ += lxDt_ * (24 + pw * 26);
        while (lxAcc_ >= 1) {
            lxAcc_ -= 1;
            for (int sd = -1; sd <= 1; sd += 2) {
                const float PVS = .8f, lx = -14 * PVS, ly = sd * 30 * PVS * kShipBeam, mx = (rxR() * .5f) + .34f;
                lxStreaks_.push_back({jx + cs * lx - sn * ly, jy + sn * lx + cs * ly, -cs * 10, -sn * 10, aim, .26f + pw * .3f, .2f + pw * .14f, 0, mx});
            }
        }
    }
}

void Renderer::drawWorld(const Game& g, const Fx& fx) {
    const float t = fx.time;
    rxBegin(g, fx);
    // flow.js parallax speed streaks removed (owner: lines moving with the player's motion are unwanted)
    for (const Game::WpArc& a : g.wpArcs) {  // weaponProcs.js: 3 jagged segments (+-9 px jitter on the inner points), alpha min(1, t/0.1)
        float x1, y1, x2, y2; toPx(g, a.x1, a.y1, x1, y1); toPx(g, a.x2, a.y2, x2, y2);
        float px = x1, py = y1;
        for (int j = 1; j <= 3; j++) {
            const float f = j / 3.0f, sd = a.x1 * 9173.0f + a.y2 * 5471.0f + j * 3.7f;
            const float nx = x1 + (x2 - x1) * f + (j < 3 ? std::sin(sd) * 9 : 0), ny = y1 + (y2 - y1) * f + (j < 3 ? std::cos(sd * 1.7f) * 9 : 0);
            line(px, py, nx, ny, 3.6f, C({a.r, a.g, a.b}, std::min(1.0f, a.t / .1f)), true);
            px = nx; py = ny;
        }
    }
    {  // weaponProcs.js weaponProcsDraw: additive halo on afflicted enemies / boss (colour of the proc)
        static const Rgb pc[8] = {{1, 1, 1}, {1, .30f, .43f}, {.63f, .85f, 1}, {.30f, 1, .72f}, {1, .82f, .40f}, {.61f, .42f, 1}, {1, .62f, .26f}, {.88f, .88f, 1}};
        const float now = fx.time * 1000.0f;
        auto halo = [&](const WpStatus& w, float wx, float wy, float r) {
            if (!w.active() || w.color <= 0 || w.color > 7) return;
            float hx, hy; toPx(g, wx, wy, hx, hy);
            glow(hx, hy, (r + 10) * 1.41f * (1 + std::sin(now / 120 + wx * 1000) * .08f), C(pc[w.color], (.55f + std::sin(now / 90 + wy * 1000) * .2f) * .6f));
        };
        for (const Enemy& e : g.enemies) if (e.hp > 0) halo(e.wp, e.x, e.y, e.r);
        if (g.boss.active && g.boss.hp > 0) halo(g.boss.wp, g.boss.x, g.boss.y, 40);
    }
    rxDrawPuffs(g);
    {  // realismFX: damage smoke/sparks for the player and boss (JS px coordinates)
        const float H = (float)vh_ * .5f;
        if (g.playerMaxHp > 0 && g.playerHp > 0) rxDamage(-1, g.playerX * H, -g.playerY * H, 16, g.playerHp / g.playerMaxHp);
        if (g.boss.active && g.boss.maxHp > 0) rxDamage(-2, g.boss.x * H, -g.boss.y * H, g.boss.r, g.boss.hp / g.boss.maxHp);
    }
    bossArtDeathStep(g, fx);
    drawBoss(g, fx);

    std::vector<Enemy> drawList;  // owner 78: charmed allies are drawn with the enemies (green)
    if (!g.allies.empty()) { drawList = g.enemies; drawList.insert(drawList.end(), g.allies.begin(), g.allies.end()); }
    for (const Enemy& e : (g.allies.empty() ? g.enemies : drawList)) {
        const EnemyDef& d = kEnemyDefs[e.type];
        const int bt = behaviorOf(e.type);
        float px, py;
        toPx(g, e.x, e.y, px, py);
        if (e.maxHp > 0) rxDamage(e.uid, e.x * vh_ * .5f, -e.y * vh_ * .5f, e.r, e.hp / e.maxHp);
        const bool art = atlas_ && atlasN_ >= 12 && kEnemyArt[e.type].art;  // designed sprite (tools/make_enemy_sprites.py), atlas cells 108+type
        if (e.r >= 14 && bt != GHOST && !art) {  // realismFX reactor glow: pulsing, scale r/14 of the 64px glow texture
            const Rgb rc = e.frozen > 0 ? hexRgb(0xa0d8ff) : Rgb{d.cr, d.cg, d.cb};
            glow(px, py, 32 * e.r / 14, C(rc, (.16f + std::sin(t * 1000 / 340 + e.phase) * .07f) * 2.2f));
        }
        Rgb c{d.cr, d.cg, d.cb};
        if (e.owner > 0) c = Rgb{.24f, 1.0f, .64f};  // hive drones
        if (e.ally) {  // spectral ally: green aura, ring and a fading trail
            c = Rgb{.30f, 1.0f, .55f};
            glow(px, py, (e.r + 14) * 1.7f, C(c, .40f));
            ringShape(px, py, e.r + 7, C(c, .8f));
            const float vm = std::max(.001f, std::hypot(e.goldVx, e.goldVy));
            for (int tI = 1; tI <= 4; tI++) glow(px - e.goldVx / vm * tI * 9, py + e.goldVy / vm * tI * 9, (e.r + 8) * (1.2f - tI * .18f), C(c, .30f - tI * .05f));
        }
        float gl = 2.4f;
        if (bt == BERSERKER) gl *= 1.0f + .3f * std::sin(t * 8.0f + e.phase);
        const float alpha = bt == GHOST ? .7f : 1.0f;  // ghosts are translucent
        // enemyVisuals.accent(): very dark bodies (assassin #1a1a2e) get a violet rim so they stay visible
        const bool darkBody = (.3f * c.r + .59f * c.g + .11f * c.b) * 255.0f < 70.0f;
        const Rgb halo = darkBody ? Rgb{.616f, .482f, 1.0f} : c;
        (void)gl;  // owner 45: the original has no halo disc or rim ring behind enemies (glow lives inside their textures)
        if (e.goldConv) {  // owner 78: enemy turned gold by the golden ship
            c = mix(c, Rgb{1.0f, .82f, .40f}, .6f);
            glow(px, py, (e.r + 12) * 1.6f, C({1, .82f, .40f}, .42f));
            ringShape(px, py, e.r + 6, C({1, .89f, .48f}, .85f));
        }
        if (e.golden) {  // extras.js golden halo (blinks in its last 4 s)
            const float a = e.goldLife < 4 ? .35f + .65f * std::fabs(std::sin(t * 12)) : 1.0f;
            glow(px, py, (e.r + 14) * 1.8f, C({1, .82f, .40f}, .5f * a));
            ringShape(px, py, e.r + 7, C({1, .89f, .48f}, .9f * a));
            ringShape(px, py, (e.r + 15) * std::max(0.0f, e.goldLife / 20), C({1, 1, 1}, .5f * a));
        }
        if (e.burn > 0) glow(px, py, e.r * 2.2f, C({1, .45f, .1f}, .5f));
        if (e.slow > 0) glow(px, py, e.r * 2.2f, C({.5f, .85f, 1}, .45f));  // frost chill
        float face = std::atan2(-(g.playerY - e.y), g.playerX - e.x);
        if (e.frozen > 0) {  // owner: a frozen enemy cannot turn
            auto fit = frozenFace_.find(e.uid);
            if (fit == frozenFace_.end()) { if (frozenFace_.size() > 300) frozenFace_.clear(); fit = frozenFace_.emplace(e.uid, face).first; }
            face = fit->second;
        } else if (!frozenFace_.empty()) frozenFace_.erase(e.uid);
        // spawn-in: pop with a small overshoot + fade over 0.4 s, and a ring flash; idle breathing afterwards
        float spawnK = 1.0f, spawnA = 1.0f;
        {
            auto it = spawnSeen_.find(e.uid);
            if (it == spawnSeen_.end()) { if (spawnSeen_.size() > 600) spawnSeen_.clear(); it = spawnSeen_.emplace(e.uid, fx.time).first; }
            const float age = fx.time - it->second;
            if (age >= 0 && age < .4f) {
                const float u = age / .4f, bk = 1 + 2.70158f * std::pow(u - 1, 3.0f) + 1.70158f * std::pow(u - 1, 2.0f);  // easeOutBack
                spawnK = .25f + .75f * bk; spawnA = std::min(1.0f, u * 2.2f);
                ringShape(px, py, e.r * (1.0f + (1 - u) * 1.8f), C(c, .55f * (1 - u)));
            } else spawnK = 1 + .025f * std::sin(fx.time * 3.1f + e.phase);
        }
        if (e.golden) {  // owner 55: gold chaser dart (enemy.js 'chaser' texture in #ffd166) that points along its flight path
            const float gf = (e.goldVx != 0 || e.goldVy != 0) ? std::atan2(-e.goldVy, e.goldVx) : face;
            static const float P[8] = {.9f, 0, -.7f, -.7f, -.3f, 0, -.7f, .7f};
            const Rgb gold{1.0f, .82f, .40f};
            if (atlas_ && atlasN_ >= 12) {  // owner 80: designed golden runner (atlas cell 108+34) with twin plumes and a shimmer pass
                const float half = e.r * 2.0f * spawnK, cr = std::cos(gf), sr = std::sin(gf);
                const EnemyArtNoz& nz = kEnemyArt[34];
                for (int i = 0; i < nz.n; i++) {
                    const float lx = nz.p[i][0] * half, ly = nz.p[i][1] * half, bx = px + lx * cr - ly * sr, by = py + lx * sr + ly * cr;
                    const float fl = .9f + .1f * std::sin(fx.time * 47 + i * 2.1f), len = half * .62f * fl, wid = half * std::min(.14f, std::max(.05f, nz.p[i][2] * .55f));
                    quad(bx - cr * len * .5f, by - sr * len * .5f, len * .5f, wid, gf, 1, C({1, .85f, .4f}, .6f * alpha), true);
                    quad(bx - cr * len * .3f, by - sr * len * .3f, len * .3f, wid * .45f, gf, 1, C({1, 1, 1}, .7f * alpha), true);
                }
                quad(px, py, half, half, gf, 5.0f + 108 + 34, C({1, 1, 1}, alpha), false);
                quad(px, py, half, half, gf, 5.0f + 108 + 34, C({1, .95f, .7f}, (.10f + .12f * (.5f + .5f * std::sin(fx.time * 5 + e.phase))) * alpha), true);
            } else {
            fillPoly(px, py, P, 4, e.r * 1.2f, gf, C(scale(gold, .42f), alpha));
            fillPoly(px, py, P, 4, e.r * 1.0f, gf, C(gold, alpha));
            disc(px + std::cos(gf) * e.r * .2f, py + std::sin(gf) * e.r * .2f, e.r * .22f, C(lighten(gold, .5f), alpha));
            disc(px + std::cos(gf) * e.r * .22f, py + std::sin(gf) * e.r * .22f, e.r * .1f, C({1, 1, 1}, alpha));
            }
        } else if (art) {
            drawEnemyArt(g, fx, e, px, py, face, c, alpha, spawnK, spawnA);
        } else
        if (atlas_) {
            static const int kSp[kEnemyTypeCount] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 3, 9, 8, 4, 0, 3, 4, 11, 13, 9, 13, 1, 12, 10,  // STORY_EN_MAP
                                                      13, 4, 5, 4, 11, 5};  // expansion types draw their own shapes
            const Rgb tint = (e.type >= MINELAYER || e.golden || e.goldConv || e.ally) ? c : Rgb{1, 1, 1};
            if (atlasN_ >= 10 && bt == SWARM && e.type < MINELAYER)  // ED.swarm.under: flapping wings (y-scale 0.55..1)
                quad(px, py, 64 * (e.r / 20.0f), 64 * (e.r / 20.0f) * (.55f + .45f * std::fabs(std::sin(fx.time * 26 + e.phase))), face, 5.0f + 85, C({1, 1, 1}, .9f * alpha), false);
            if (e.type == MINELAYER || e.type == VORTEX || e.type == LANCER || e.type == HIVE || e.type >= REAPER)
                drawEnemyShape(g, fx, e, px, py, face, c, alpha);  // own designs (no sprite cell for these)
            else
                sprite(kSp[e.type], px, py, e.r * 2.0f * spawnK, C(e.owner > 0 ? c : tint, alpha * spawnA), face);
        } else {
        disc(px, py, e.r, C(scale(c, .5f), alpha));
        disc(px, py, e.r * .74f, C(c, alpha));
        disc(px - e.r * .22f, py - e.r * .26f, e.r * .3f, C(lighten(c, .6f), .85f));
        }
        if (atlas_ && !art && !(e.type == MINELAYER || e.type == VORTEX || e.type == LANCER || e.type == HIVE || e.type >= REAPER)) {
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
            if (atlasN_ >= 10 && bt == ORBITER) {  // ED.orbiter.over: two counter-rotating rings
                quad(px, py, 64 * (r / 20.0f), 32 * (r / 20.0f), t * 2.2f + ph, 5.0f + 86, C({1, 1, 1}, 1), false);
                quad(px, py, 64 * (r / 20.0f) * .82f, 64 * (r / 20.0f) * .82f, -t * 1.6f + ph, 5.0f + 86, C({1, 1, 1}, .5f), false);
            }
            if (atlasN_ >= 10 && bt == ELITE) sprite(87, px, py, 64 * (r / 20.0f), C({1, 1, 1}, .9f), -t * 1.3f + ph);  // ED.elite.over: spinning blades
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
                case HEALER: {
                    spot(0, 0, .55f, halo, .22f + .12f * std::sin(t * 2.4f + ph));
                    const float hp2 = (3.0f - e.timer) / .7f;  // pulse ring right after a heal (healTimer just reset to 3)
                    if (hp2 >= 0 && hp2 < 1) ringShape(px, py, (1 + hp2 * 2.2f) * r, C(halo, (1 - hp2) * .9f * alpha));
                    break;
                }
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
        // owner 71: no ring around ranged enemies
        //        if (d.ranged) ringShape(px, py, e.r * 1.3f, C(c, .6f));
        if (bt == TANK && !art) ringShape(px, py, e.r * .9f, C(scale(c, .35f), .9f), false);
        if (e.type == ELITE) { if (!art) ringShape(px, py, e.r * 1.35f, C(c, .7f)); glow(px, py, e.r * 3.2f, C(c, .25f)); }
        if (e.maxHp > 0 && e.hp < e.maxHp) {  // enemy.js draw: HP bar (engineDrawBar, layer hpbars): 70% black back + enemy-colour fill, 3 px, r+11 above; guards gold
            const float pct = std::clamp(e.hp / e.maxHp, 0.0f, 1.0f), bw = e.r * 2, by = py - e.r - 11 + 1.5f;
            line(px - e.r, by, px + e.r, by, 3, C({0, 0, 0}, .7f));
            if (pct > 0) line(px - e.r, by, px - e.r + bw * pct, by, 3, C(e.guard ? hexRgb(0xffd166) : c, 1.0f));
        }
        if (e.frozen > 0) {  // owner: ice instead of a plain ring: a frosted shell with jagged crystal shards and glints
            glow(px, py, e.r * 2.6f, C({.55f, .85f, 1}, .35f));
            disc(px, py, e.r * 1.12f, C({.7f, .92f, 1}, .22f));
            for (int k = 0; k < 8; k++) {
                const float a = k * .7854f + e.phase, rr = e.r * (1.05f + .22f * ((k * 5) % 3) / 2.0f);
                const float ca = std::cos(a), sa = std::sin(a), cb = std::cos(a + .22f), sb = std::sin(a + .22f);
                const float P[6] = {ca * rr * .85f, sa * rr * .85f, std::cos(a + .11f) * (rr + 7), std::sin(a + .11f) * (rr + 7), cb * rr * .85f, sb * rr * .85f};
                fillPoly(px, py, P, 3, 1.0f, 0, C({.78f, .93f, 1}, .6f));
                line(px + ca * rr * .85f, py + sa * rr * .85f, px + std::cos(a + .11f) * (rr + 7), py + std::sin(a + .11f) * (rr + 7), 1.2f, C({1, 1, 1}, .7f));
            }
            const float gl = std::pow(std::max(0.0f, std::sin(t * 6 + e.phase)), 6.0f);
            if (gl > .05f) { line(px - 9, py - e.r * .5f, px + 9, py - e.r * .5f, 1.4f, C({1, 1, 1}, gl), true); line(px, py - e.r * .5f - 9, px, py - e.r * .5f + 9, 1.4f, C({1, 1, 1}, gl), true); }
        }
        if (e.wp.dotT > 0 && e.wp.color > 0) {  // owner: status effect visuals on the enemy (burn = flames, poison/bleed = drips, others = sparks)
            const int wc = e.wp.color;
            if (wc == 1 || wc == 6 || e.burn > 0) {  // flames licking up from the body
                for (int k = 0; k < 4; k++) {
                    const float ph = t * 5 + k * 1.9f + e.phase, u = std::fmod(ph, 1.0f), xo = (k - 1.5f) * e.r * .45f + std::sin(ph * 3) * 2;
                    const float fy = py + e.r * .25f - u * e.r * 1.5f, fr = e.r * (.32f - .2f * u);
                    glow(px + xo, fy, fr * 2.2f, C({1, .35f, .05f}, .5f * (1 - u)));
                    disc(px + xo, fy, fr, C({1, .62f, .12f}, .85f * (1 - u)), true);
                    disc(px + xo, fy + 1, fr * .5f, C({1, .95f, .6f}, .9f * (1 - u)), true);
                }
            } else if (wc == 3) {  // poison: green bubbles rising and a sickly glow
                glow(px, py, e.r * 2.0f, C({.3f, 1, .45f}, .28f));
                for (int k = 0; k < 4; k++) { const float u = std::fmod(t * .9f + k * .27f + e.phase, 1.0f); ringShape(px + std::sin(u * 6 + k * 2) * e.r * .6f, py - u * e.r * 1.4f, 2.5f + 2 * u, C({.45f, 1, .55f}, .8f * (1 - u))); }
            } else {
                for (int k = 0; k < 3; k++) { const float u = std::fmod(t * 1.3f + k * .33f + e.phase, 1.0f); disc(px + std::sin(u * 7 + k) * e.r * .6f, py - u * e.r * 1.2f, 2.2f, C(hexRgb(0xff4d6d), .8f * (1 - u)), true); }
            }
        }
        if (bt == HEALER && !art) {  // green cross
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
    if (g.companionOn) {  // no companion equipped: nothing is drawn
    ringShape(ppx, ppy, comp.orbit, C(cc, .08f));
    {   // companionSkills.js drawFX: skill rings / flashes / lightning / pieces
        auto jit = [&](float seed) { const float v = std::sin(seed * 12.9898f + t * 71.0f) * 43758.5453f; return (v - std::floor(v) - .5f) * 18.0f; };
        for (const Game::SkFx& f : g.skFx) {
            const float a = std::max(0.0f, f.t / f.max);
            float fx, fy; toPx(g, f.x, f.y, fx, fy);
            const Rgb col{f.cr, f.cg, f.cb};
            if (f.k == 'r') strokeCircle(fx, fy, f.r0 + (f.r1 - f.r0) * (1 - a * a), f.w * (.4f + .6f * a), C(col, a * .85f), true);
            else if (f.k == 'f') glow(fx, fy, f.s * (1.1f - a * .3f), C(col, a * .5f));
            else if (f.k == 'b') {
                for (int pass = 0; pass < 2; pass++)
                    for (size_t j = 0; j + 1 < f.pts.size(); j++) {
                        float x0, y0, x1, y1; toPx(g, f.pts[j].first, f.pts[j].second, x0, y0); toPx(g, f.pts[j + 1].first, f.pts[j + 1].second, x1, y1);
                        const float mx = (x0 + x1) / 2 + jit((float)j), my = (y0 + y1) / 2 + jit((float)j + 50);
                        const float w = pass == 0 ? 5.0f : 2.0f; const Col cc2 = pass == 0 ? C(col, a * .35f) : C({1, 1, 1}, a * .95f);
                        line(x0, y0, mx, my, w, cc2, true); line(mx, my, x1, y1, w, cc2, true);
                    }
            } else {
                const float s = f.s, cs = std::cos(f.rot), sn = std::sin(f.rot);
                switch (f.kind) {
                    case 0: line(fx, fy, fx + cs * s, fy + sn * s, 2, C(col, a), true); break;
                    case 1: disc(fx, fy, s * (.4f + .6f * a), C(col, a), true); break;
                    case 2: disc(fx, fy, s * .7f, C(col, a * (.5f + .5f * std::sin(f.t * 30))), true); break;
                    case 3: line(fx - s * .5f, fy, fx + s * .5f, fy, 2, C(col, a), true); line(fx, fy - s * .5f, fx, fy + s * .5f, 2, C(col, a), true); break;
                    case 4: line(fx, fy, fx + cs * s, fy + sn * s, 1.6f, C(col, a), true); break;
                    case 5: line(fx + std::cos(f.rot - .9f) * s, fy + std::sin(f.rot - .9f) * s, fx, fy, 2, C(col, a), true); line(fx, fy, fx + std::cos(f.rot + .9f) * s, fy + std::sin(f.rot + .9f) * s, 2, C(col, a), true); break;
                    case 6: for (int i = 0; i < 6; i++) { const float a0 = f.rot + i * kPi / 3, a1 = a0 + kPi / 3; line(fx + std::cos(a0) * s, fy + std::sin(a0) * s, fx + std::cos(a1) * s, fy + std::sin(a1) * s, 1.6f, C(col, a), true); } break;
                    default: strokeCircle(fx, fy, s, 1.6f, C(col, a), true); break;
                }
            }
        }
    }
    const bool compAlive = g.compDeadT <= 0;
    float cx = ppx + std::cos(g.companionAngle) * comp.orbit, cy = ppy - std::sin(g.companionAngle) * comp.orbit;
    if (g.compPlaced) toPx(g, g.compX, g.compY, cx, cy);  // _compMove: free-roaming position
    if (!g.compTrail.empty()) {  // companionSkills.js TRAIL
        struct Tr { int n; float w, a; Rgb c1, c2; };
        static const Tr kTr[12] = {{}, {10, 2.4f, .45f, {}, {}}, {}, {8, 2.6f, .35f, {.231f, 1, .604f}, {.231f, 1, .604f}}, {}, {10, 3.2f, .42f, {.541f, .294f, .816f}, {.541f, .294f, .816f}},
            {8, 3.6f, .22f, {.812f, .902f, 1}, {.812f, .902f, 1}}, {9, 3.2f, .4f, {.749f, .949f, 1}, {.749f, .949f, 1}}, {8, 5.5f, .2f, {.604f, .604f, .533f}, {.604f, .604f, .533f}},
            {9, 3.2f, .28f, {.937f, .89f, .769f}, {.937f, .89f, .769f}}, {}, {14, 5.5f, .55f, {1, .541f, .165f}, {1, .824f, .353f}}};
        Tr tr = kTr[g.companionIndex];
        if (g.companionIndex == 1) tr.c1 = tr.c2 = cc;  // drone: the companion's own colour
        if (tr.n > 0) {
            const size_t len = g.compTrail.size();
            float lx = 0, ly = 0;
            for (size_t j = 0; j < len; j++) {
                float x, y; toPx(g, g.compTrail[j].first, g.compTrail[j].second, x, y);
                if (j > 0) { const float k = (float)j / (float)len; line(lx, ly, x, y, tr.w * k, C(k > .6f ? tr.c2 : tr.c1, tr.a * k)); }
                lx = x; ly = y;
            }
            line(lx, ly, cx, cy, tr.w, C(tr.c2, tr.a));
        }
    }

    if (g.compDomeNow() > 0) {  // aegis dome around the player (radius 200 px)
        const float pul = .5f + .5f * std::sin(t * 9), fade = std::min(1.0f, g.compDomeNow());
        const Rgb dc = kCompanionColors[g.companionIndex];
        disc(ppx, ppy, 200, C(dc, .07f * fade));
        strokeCircle(ppx, ppy, 200, 2.6f, C(dc, (.45f + .25f * pul) * fade));
        for (int hh = 0; hh < 6; hh++) {
            const float a0 = t * .6f + hh * 2 * kPi / 6, a1 = t * .6f + (hh + 1) * 2 * kPi / 6;
            line(ppx + std::cos(a0) * 190, ppy + std::sin(a0) * 190, ppx + std::cos(a1) * 190, ppy + std::sin(a1) * 190, 1.2f, C({1, 1, 1}, .3f * fade));
        }
    }
    if (!compAlive) {}
    else     if (atlas_) {  // companionArt.js sprite (100 px texture, art ~44 px across); drifts with a slow bob
        // companions.js _compAnim (idle part): per-companion rotation/scale. "face" = toward the nearest enemy, else the orbit tangent.
        float face = -g.companionAngle - kPi / 2, bestD = 1e9f;
        if (g.compPlaced && std::hypot(g.compVx, g.compVy) * g.height * .5f > 60) face = std::atan2(-g.compVy, g.compVx);  // _compFace: heading of the flight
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
        const bool firing = g.compFireAnim > 0;  // _compAnim firing scale: drone 1.15, wolf 1.1, medic 1.2
        if (firing) { if (g.companionIndex == 1) sx = sy = 1.15f; else if (g.companionIndex == 6) sx = sy = 1.1f; else if (g.companionIndex == 3) sx = sy = 1.2f; }
        float spA = 1;
        if (g.compSpawnT > 0) {  // spawn: grows with a back-ease bounce, spins, fades in
            const float sk = std::clamp(1 - g.compSpawnT / .8f, 0.0f, 1.0f), e1 = sk - 1;
            const float ease = std::max(.05f, 1 + 2.70158f * e1 * e1 * e1 + 1.70158f * e1 * e1);
            sx *= ease; sy *= ease; rot += (1 - sk) * 6;
            spA = std::min(1.0f, sk * 1.8f);
        }
        {   // new full-fill art: drawn at half 32 * per-companion scale; winged ones beat their wings via flapMesh
            static const float kCompHalf[kCompanionCount] = {11, 11, 11, 10.5f, 9.5f, 14, 11, 10.5f, 10.5f, 13, 10.5f, 12};  // owner: companions smaller still (x0.6 of the first version)
            static const float kFlapHz[kCompanionCount] = {22, 0, 18, 0, 0, 12, 9, 0, 0, 7, 0, 6};  // rad/s; 0 = rigid body
            const int ci = g.companionIndex;
            const float hh = kCompHalf[ci] * (1.0f + .035f * std::sin(t * 2.6f + ph));  // idle breathing
            const float bob = 1.5f * std::sin(t * 3.0f) + (ci == 1 || ci == 3 || ci == 10 ? 2.2f * std::sin(t * 2.2f + ph) : 0.0f);
            const float spd = std::hypot(g.compVx, g.compVy) * g.height * .5f;
            // banking: lean into sideways drift (owner: smoother, livelier movement)
            { const float lat = (-std::sin(rot) * g.compVx + std::cos(rot) * g.compVy) * g.height * .5f; rot += std::max(-1.0f, std::min(1.0f, lat / 300.0f)) * .22f; }
            const float ex = std::cos(rot), ey = std::sin(rot);
            // aura: soft pulse in the companion colour behind the body
            glow(cx, cy + bob, hh * 1.5f, C(cc, spA * (.20f + .08f * std::sin(t * 4 + ph) + (g.compFireAnim > 0 ? .2f : 0.0f))));
            // thruster / wake behind the heading (mechanical ones always, others when moving)
            if (ci == 1 || ci == 8 || ci == 10 || ci == 4 || spd > 40) {
                const float k = (ci == 1 || ci == 8 ? 1.0f : .6f) * (.7f + .3f * std::sin(t * 30 + ph));
                const float fx = cx - ex * hh * .85f, fy = cy + bob - ey * hh * .85f;
                glow(fx, fy, hh * .55f * k, C(cc, spA * .55f));
                for (int q = 1; q <= 3; q++) disc(fx - ex * q * 7, fy - ey * q * 7, 3.2f - q * .6f, C(cc, spA * (.5f - q * .12f)), true);
            }
            const Col tint = C({1, 1, 1}, spA * ((g.compHitFlash > 0 && (int)(g.compHitFlash * 20) % 2) ? .4f : 1.0f));
            const float kind = 5.0f + (float)(35 + ci);
            if (kFlapHz[ci] > 0) flapMesh(cx, cy + bob, hh * sx, hh * sy, rot, kind, tint, false, std::sin(t * kFlapHz[ci] + ph));
            else quad(cx, cy + bob, hh * sx, hh * sy, rot, kind, tint, false);
            if (g.compFireAnim > 0) {  // firing flash: additive overdraw of the art
                const float fa = std::min(1.0f, g.compFireAnim / .2f) * .55f * spA;
                quad(cx, cy + bob, hh * sx * 1.06f, hh * sy * 1.06f, rot, kind, C(cc, fa), true);
                glow(cx + ex * hh * .8f, cy + bob + ey * hh * .8f, hh * .5f, C({1, 1, 1}, fa * .8f));
            }
            {   // per-companion ambient life (time-only, no RNG)
                const float by = cy + bob;
                switch (ci) {
                    case 3:  // medic: slow healing-cross pulse
                        { const float k = .5f + .5f * std::sin(t * 3 + ph); line(cx - 9 * k - 3, by - hh * 1.05f, cx + 9 * k + 3, by - hh * 1.05f, 2, C(cc, .5f * k * spA)); line(cx, by - hh * 1.05f - 9 * k - 3, cx, by - hh * 1.05f + 9 * k + 3, 2, C(cc, .5f * k * spA)); } break;
                    case 4:  // aegis: two light motes orbiting the hull
                        for (int q = 0; q < 2; q++) { const float a = t * 2.4f + q * kPi; glow(cx + std::cos(a) * hh * 1.05f, by + std::sin(a) * hh * 1.05f, 9, C(cc, .8f * spA)); } break;
                    case 7:  // frost: snow motes drifting around
                        for (int q = 0; q < 4; q++) { const float a = t * .9f + q * 1.57f, r = hh * (1.0f + .15f * std::sin(t * 2 + q)); disc(cx + std::cos(a) * r, by + std::sin(a) * r, 2.2f, C({.85f, .95f, 1}, .7f * spA), true); } break;
                    case 8:  // mortar: slow tick ring
                        arc(cx, by, hh * 1.1f, 1.4f, t * 1.2f, kPi * .8f, C(cc, .45f * spA)); break;
                    case 10: { // tesla: flickering arcs
                        const int on = (int)(t * 14) % 3;
                        for (int q = 0; q < 2; q++) { const float a = t * 3 + q * 3.1f + on * 1.3f, r0 = hh * .8f, r1 = hh * 1.25f;
                            line(cx + std::cos(a) * r0, by + std::sin(a) * r0, cx + std::cos(a + .25f) * (r0 + r1) * .5f, by + std::sin(a + .25f) * (r0 + r1) * .5f, 1.6f, C({1, 1, .8f}, .75f * spA));
                            line(cx + std::cos(a + .25f) * (r0 + r1) * .5f, by + std::sin(a + .25f) * (r0 + r1) * .5f, cx + std::cos(a - .05f) * r1, by + std::sin(a - .05f) * r1, 1.6f, C(cc, .6f * spA)); } } break;
                    case 11: { // phoenix: rising embers
                        for (int q = 0; q < 5; q++) { const float u = std::fmod(t * .9f + q * .2f, 1.0f); disc(cx + std::sin(q * 2.3f + t) * hh * .5f, by + hh * .4f + u * hh * .9f, 3.2f * (1 - u), C({1, .55f + .3f * u, .2f}, .8f * (1 - u) * spA), true); } } break;
                    case 9:  // owl: eyes shimmer
                        glow(cx + ex * hh * .55f, by + ey * hh * .55f, hh * .35f, C(cc, (.25f + .15f * std::sin(t * 2.5f)) * spA)); break;
                    default: break;
                }
            }
        }
        if (g.compHp < g.compMaxHp) {  // companions.js hp bar
            const float pct = std::max(0.0f, g.compHp / g.compMaxHp);
            line(cx - 12, cy + 17, cx + 12, cy + 17, 3, C({0, 0, 0}, .6f));
            line(cx - 12, cy + 17, cx - 12 + 24 * pct, cy + 17, 3, C(pct > .5f ? Rgb{.3f, 1, .72f} : Rgb{1, .3f, .43f}, .95f));
        }
        if (g.compChargeNow() > 1) {  // skill charge ring (companionSkills.js): arc while charging, pulsing gold ring when ready
            if (g.compChargeNow() >= 100) strokeCircle(cx, cy, 21, 2, C({1.0f, .902f, .427f}, .55f + .4f * std::sin(t * 8)));
            else arc(cx, cy, 21, 1.8f, -kPi / 2, 2 * kPi * g.compChargeNow() / 100, C(cc, .5f));
        }
        if (g.compEmpowered()) strokeCircle(cx, cy, 17, 1.6f, C(g.compFrenzy() ? Rgb{1.0f, .2f, .267f} : cc, .5f + .3f * std::sin(t * 14)));  // overclock / frenzy / rage halo
        if (g.compSpawnT > 0) {  // companionSkills.js spawn ring: shrinking circle + inner ring + 8 spokes + final flash
            const float kk = 1 - g.compSpawnT / .8f, rr = 6 + 44 * (1 - kk) * (1 - kk);
            strokeCircle(cx, cy, rr, 2.4f, C(cc, .75f * kk));
            strokeCircle(cx, cy, rr * .62f, 1.4f, C({1, 1, 1}, .5f * kk));
            for (int q = 0; q < 8; q++) {
                const float an = q * 2 * kPi / 8 + kk * 3;
                line(cx + std::cos(an) * rr * 1.35f, cy + std::sin(an) * rr * 1.35f, cx + std::cos(an) * rr * .7f, cy + std::sin(an) * rr * .7f, 1.6f, C(cc, .6f * kk));
            }
            if (kk > .8f) disc(cx, cy, 18, C({1, 1, 1}, (kk - .8f) * 2.2f * (1 - (kk - .8f))), true);
        }
        if (firing && g.companionIndex != 4) {  // launch halo: lineStyle(2, colour, min(1,a)*0.7) circle 22 -> 32 px
            const float al = std::min(1.0f, g.compFireAnim / .3f);
            strokeCircle(cx, cy, 22 + (1 - al) * 10, 2, C(cc, al * .7f));
        }
    } else {
        glow(cx, cy, 24, C(cc, .5f));
        disc(cx, cy, 9, C(cc, 1));
        disc(cx, cy, 4, C({1, 1, 1}, .95f), true);
    }
    if (comp.behavior == 4 && compAlive)  // aegis shield bubble
        ringShape(ppx, ppy, 28 + 2 * std::sin(t * 5), C(cc, .45f));
    }  // g.companionOn

    for (int i = 0; i < g.bladeCount(); i++) {  // orbiting saw blades
        float bx, by; g.bladePos(i, bx, by); toPx(g, bx, by, bx, by);
        // perks.js _draw: faint disc, 6 saw teeth orbiting the rim (alternating spin per blade), cyan ring, white hub
        const float pul = .5f + .5f * std::sin(t * 8 + i);
        disc(bx, by, 18, C({.49f, .976f, 1}, .14f + .08f * pul), false);
        for (int k = 0; k < 6; k++) { const float a = t * 7 * (i % 2 ? -1.0f : 1.0f) + k * kPi / 3; disc(bx + std::cos(a) * 11, by + std::sin(a) * 11, 2.6f, C({.9f, 1, 1}, .9f), false); }
        ringShape(bx, by, 9, C({.49f, .976f, 1}, .85f));
        disc(bx, by, 3.5f, C({1, 1, 1}, .95f), false);
    }

    // player
    const bool hit = g.hitTimer > 0;
    static const float kGlow[8][3] = {{.08f, .78f, 1}, {1, .3f, .25f}, {.35f, .75f, 1}, {.2f, 1, .55f}, {1, .8f, .3f}, {.7f, .4f, 1}, {1, .5f, .15f}, {.55f, .5f, 1}};
    const int gsi = (skinIdx_ < 0 || skinIdx_ > 7) ? 0 : skinIdx_;
    const Rgb pc = hit ? Rgb{1.0f, .22f, 1.0f * .6f} : Rgb{kGlow[gsi][0], kGlow[gsi][1], kGlow[gsi][2]};
    glow(ppx, ppy, 46, C(pc, hit ? .55f : .35f));
    if (atlas_) {
        const float aim = -g.shipAngle();  // main.js p._visAngle (world y is up, the screen y down)
        const int cell = atlasN_ >= 8 ? 47 + (skinIdx_ < 0 || skinIdx_ > 7 ? 0 : skinIdx_) : 14;
        lxBefore(g, fx, ppx, ppy, aim, cell, pc);
        // dash.js roll (one eased turn) + main.js stretch; translucent while dashing / in the grace time
        float spin = 0, st = 0;
        if (g.dashT > 0) {
            const float pr = std::clamp(1 - g.dashT / .36f, 0.0f, 1.0f);
            const float io = pr < .5f ? 4 * pr * pr * pr : 1 - std::pow(-2 * pr + 2, 3.0f) / 2;
            spin = io * 2 * kPi * (g.dashDx >= 0 ? 1.0f : -1.0f);
            st = std::sin(pr * kPi) * .26f;
        }
        const float vis = (g.dashT > 0 || g.dashGrace > 0) ? .65f : 1.0f;
        {   // designed ship sprites: idle hover + banking squash, and an additive "lit" pass so the emissive parts breathe
            const int si = (skinIdx_ < 0 || skinIdx_ > 7) ? 0 : skinIdx_;
            const float tt = fx.time, cs0 = std::cos(aim), sn0 = std::sin(aim);
            const float lat0 = std::clamp((-sn0 * lxVx_ + cs0 * lxVy_) / base::SPEED, -1.0f, 1.0f);  // sideways speed in the ship frame
            const float fwd0 = std::clamp((cs0 * lxVx_ + sn0 * lxVy_) / base::SPEED, -1.0f, 1.0f);
            // fluid motion: the visual lags behind the physics with critically-damped-like smoothing (no board-like snapping)
            const float k = 1 - std::exp(-std::min(lxDt_, .05f) * 9.0f);
            bankS_ += (lat0 - bankS_) * k; fwdS_ += (fwd0 - fwdS_) * k;
            const float spd = std::min(1.0f, std::hypot(lxVx_, lxVy_) / base::SPEED);
            const float lat = bankS_;
            const float yaw = bankS_ * .16f + std::sin(tt * 1.7f) * .018f * (1 - spd);   // nose leans into a strafe, gentle idle sway
            const float drift = 1 - spd * .5f;
            const float ox = -std::clamp(lxVx_ * .010f, -5.0f, 5.0f) + (-sn0) * std::sin(tt * 1.3f) * 1.2f * drift;  // inertia trail + hover bob
            const float oy = -std::clamp(lxVy_ * .010f, -5.0f, 5.0f) + cs0 * std::sin(tt * 1.3f) * 1.2f * drift;
            const float thrust = 1 + .05f * std::max(0.0f, fwdS_) - .03f * std::max(0.0f, -fwdS_);  // stretch under acceleration
            const float hov = (1 + .014f * std::sin(tt * 2.3f) + .006f * std::sin(tt * 5.1f)) * (1 + .02f * lxKick_);
            // owner: the ship is a little broader than its sprite (the art is long and thin): lateral x kShipBeam, length x kShipLen
            const float hs = kShipHalf * kShipScale[si], hxs = hs * kShipLen * hov * (1 + st) * thrust, hys = hs * kShipBeam * hov * (1 - st * .6f) * (1 - .07f * std::fabs(lat)) / std::sqrt(thrust);
            const float sx0 = ppx + ox, sy0 = ppy + oy, sa = aim + yaw;
            const float pul = .5f + .5f * std::sin(tt * 3.2f + si);
            // owner: the engine flames follow the HULL exactly (same centre, same rotation incl. bank/dash roll, same scale), so they never lag behind it
            if (g.playerHp > 0) drawFlames(g, fx, sx0, sy0, sa + spin, hxs / (hs * kShipLen), hys / (hs * kShipLen));
            const Col hull = hit ? C({1, .35f, .6f}, vis) : C({1, 1, 1}, vis);
            const bool lit25 = litOn() && si == 0;  // visual-25d: the default hull is the baked 3D model
            if (lit25) {
                litShadow(sx0, sy0, hxs * .95f, hys * .9f, sa + spin, 9.0f, .50f * vis);
                litQuad(sx0, sy0, hxs, hys, sa + spin, LA_SHIP, hull, false);
            }
            else if (si == 7) skinMesh(sx0, sy0, hxs, hys, sa + spin, 5.0f + (float)cell, hull, false, tt, 1.0f);
            else quad(sx0, sy0, hxs, hys, sa + spin, 5.0f + (float)cell, hull, false);
            if (!hit && !lit25) {
                static const float kLit[8][3] = {{.4f, .85f, 1}, {1, .45f, .35f}, {.55f, .85f, 1}, {.4f, 1, .7f}, {1, .85f, .45f}, {.75f, .5f, 1}, {1, .6f, .25f}, {.7f, .65f, 1}};
                const Col lit = C({kLit[si][0], kLit[si][1], kLit[si][2]}, (.10f + .10f * pul) * vis);
                if (si == 7) { skinMesh(sx0, sy0, hxs * 1.04f, hys * 1.04f, sa + spin, 5.0f + (float)cell, lit, true, tt + 1.3f, 1.35f); }
                else quad(sx0, sy0, hxs, hys, sa + spin, 5.0f + (float)cell, lit, true);
            }
        }
        lxAfter(g, fx, ppx, ppy, aim, pc);
    } else {
    disc(ppx, ppy, 16, C(scale(pc, .6f), 1));
    disc(ppx, ppy, 12, C(pc, 1));
    disc(ppx - 3, ppy - 4, 5, C({1, 1, 1}, .85f));
    }
    drawPlayerSignature(g, fx, ppx, ppy);
}

// js/systems/playerFX.js flames(): per-skin nozzles, 4 layered plumes whose length follows the speed (idle ~9 px .. full ~36 px).
// Drawn before the hull so it shows behind it. JS px -> ours: x0.78125 (40.625 / 52).
void Renderer::drawFlames(const Game& g, const Fx& fx, float ppx, float ppy, float aim, float sxk, float syk) {
    (void)g;
    struct Cfg { unsigned hot, mid, out; int n; float nz[3][3]; float len; };
    static const Cfg kCfg[8] = {  // owner: nozzle positions measured on the new ship sprites (tools/make_ship_sprites.py): 128-unit cell x 2.032
        {0xffffff, 0x7ff3ff, 0x1fa8ff, 2, {{-99.6f, -20.9f, 1.1f}, {-99.6f, 20.9f, 1.1f}, {0, 0, 0}}, 1.15f},
        {0xfff0c0, 0xff7a3d, 0xc0143c, 2, {{-99.6f, -20.3f, 1.0f}, {-99.6f, 19.3f, 1.0f}, {0, 0, 0}}, 1.15f},
        {0xffffff, 0xbfe6ff, 0x4b92e0, 2, {{-89.4f, -18.3f, 1.1f}, {-89.4f, 17.7f, 1.1f}, {0, 0, 0}}, 1.00f},
        {0xf0ffe0, 0x5dffb8, 0x12a070, 3, {{-103.6f, 0.0f, 1.4f}, {-93.5f, -36.6f, 1.0f}, {-93.5f, 36.6f, 1.0f}}, 1.10f},
        {0xfffbe0, 0xffd166, 0xff9a1f, 2, {{-89.4f, -26.4f, 1.1f}, {-89.4f, 25.8f, 1.1f}, {0, 0, 0}}, 1.10f},
        {0xf0e0ff, 0xb070ff, 0x4a1fc0, 2, {{-91.4f, -25.4f, 1.1f}, {-91.4f, 25.4f, 1.1f}, {0, 0, 0}}, 1.10f},
        {0xfff6b0, 0xffa030, 0xe02800, 2, {{-99.6f, -27.0f, 1.1f}, {-99.6f, 27.0f, 1.1f}, {0, 0, 0}}, 1.25f},
        {0xf4f0ff, 0x9ab8ff, 0x6a3fe0, 2, {{-91.4f, -21.7f, 1.0f}, {-91.4f, 21.7f, 1.0f}, {0, 0, 0}}, 1.00f}};
    const int si = (skinIdx_ < 0 || skinIdx_ > 7) ? 0 : skinIdx_;
    const Cfg& cf = kCfg[si];
    const float t = fx.time, ks = 40.625f / 52.0f, VIS = .4f;
    const float cs = std::cos(aim), sn = std::sin(aim);
    const float power = std::max(.18f, lxPw_);
    const float ph = 2 * kPi * (t * (14 + power * 10)) / 6.0f;
    const Rgb hot = hexRgb(cf.hot), mid = hexRgb(cf.mid), out = hexRgb(cf.out), white{1, 1, 1};
    struct Layer { float lenK, widK; Rgb c0, c1, c2; float a, turb; };
    for (int ni = 0; ni < cf.n; ni++) {
        const float* nz = cf.nz[ni];
        const float flick = .9f + .07f * std::sin(t * 38 + ni * 1.7f) + .04f * std::sin(t * 91 + ni);
        const float lenPx = (9 + power * 27) * cf.len * nz[2] * flick * ks;
        const float sy = (.34f + power * .18f) * nz[2] * (.94f + .06f * std::sin(t * 57 + ni * 2.3f)) * ks;
        const float ox = nz[0] * VIS * ks * (kShipHalf * kShipScale[si] / 40.625f) * kShipLen * sxk, oy = nz[1] * VIS * ks * (kShipHalf * kShipScale[si] / 40.625f) * kShipLen * syk;  // the nozzles ride the hull's own length / beam scale
        const float x = ppx + cs * ox - sn * oy, y = ppy + sn * ox + cs * oy;
        const Layer layers[4] = {{1.0f, 1.0f, mid, out, out, .55f, 1.0f}, {.78f, .7f, mid, mid, out, .8f, .8f},
                                 {.52f, .42f, hot, mid, mid, .95f, .5f}, {.26f, .22f, white, hot, hot, 1.0f, .3f}};
        for (const Layer& ly : layers) {
            const float L = lenPx * ly.lenK;
            const int N = 12;
            float tx[N + 1], ty[N + 1], bx[N + 1], by[N + 1];
            Col col[N + 1];
            for (int i = 0; i <= N; i++) {
                const float s = (float)i / N;
                float w = 9 * ly.widK * std::pow(1 - s, .85f) * (.55f + .45f * std::sin(std::min(1.0f, s * 3) * kPi / 2));
                w *= 1 + ly.turb * (.13f * std::sin(s * 14 - ph) + .08f * std::sin(s * 27 + ph * 2));
                w *= sy;
                const float yc = ly.turb * 2.4f * s * std::sin(s * 9 - ph) * sy;
                const float lx = -s * L;
                tx[i] = x + cs * lx - sn * (yc - w); ty[i] = y + sn * lx + cs * (yc - w);
                bx[i] = x + cs * lx - sn * (yc + w); by[i] = y + sn * lx + cs * (yc + w);
                Rgb cc; float aa;
                if (s < .3f) { cc = mix(ly.c0, ly.c1, s / .3f); aa = ly.a * (1 - .3f * (s / .3f)); }
                else { cc = mix(ly.c1, ly.c2, (s - .3f) / .7f); aa = ly.a * .7f * (1 - (s - .3f) / .7f); }
                col[i] = C(cc, aa);
            }
            setMode(true);
            for (int i = 0; i < N; i++) {
                push(tx[i], ty[i], 0, 0, 4, col[i]); push(bx[i], by[i], 0, 0, 4, col[i]); push(tx[i + 1], ty[i + 1], 0, 0, 4, col[i + 1]);
                push(bx[i], by[i], 0, 0, 4, col[i]); push(bx[i + 1], by[i + 1], 0, 0, 4, col[i + 1]); push(tx[i + 1], ty[i + 1], 0, 0, 4, col[i + 1]);
            }
        }
        glow(x, y, 12 * ks * std::max(.6f, nz[2]) * 1.6f, C(mid, .55f));  // base glow
    }
}

// js/systems/playerSignature.js `common()` (the per-ship rotating signatures were removed from the original by the user's request).
// JS pixels -> sprite pixels: the skin sprite is 128 JS px drawn at half-size 52, so k = 52/64.
void Renderer::drawPlayerSignature(const Game& g, const Fx& fx, float px, float py) {
    static const float kSkin[8][6] = {{.322f, .969f, 1, 1, 1, 1}, {1, .302f, .427f, 1, .82f, .4f}, {.627f, .847f, 1, 1, 1, 1}, {.302f, 1, .722f, .878f, 1, .8f},
                                      {1, .82f, .4f, 1, .973f, .878f}, {.608f, .424f, 1, .878f, .784f, 1}, {1, .624f, .263f, 1, .878f, .4f}, {.878f, .878f, 1, 1, 1, 1}};
    const int si = (skinIdx_ < 0 || skinIdx_ > 7) ? 0 : skinIdx_;
    const Rgb col{kSkin[si][0], kSkin[si][1], kSkin[si][2]}, col2{kSkin[si][3], kSkin[si][4], kSkin[si][5]};
    const float k = 52.0f / 64.0f, t = fx.time;
    const float aim = -g.shipAngle();
    const float cs = std::cos(aim), sn = std::sin(aim);
    if (g.playerHp <= 0) return;
    const bool dashing = g.dashT > 0;
    if (dashing && !dashPrev_) {
        for (int i = 0; i < 3; i++) if (t - shockT_[i] >= .45f) { shockT_[i] = t; shockX_[i] = px; shockY_[i] = py; break; }
    }
    dashPrev_ = dashing;
    // (engine flame: lifeFX lxBefore() already draws the speed-driven flame; the extra glow dots added earlier were removed — owner review #5)
    // breathing halo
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
    if (fx.time - fx.lastShot < .14f && fx.lastShotKind >= KIND_WEAPON && fx.lastShotKind < KIND_WEAPON + kWeaponCount && g.playerHp > 0) {  // per-weapon muzzle effects
        const int wi = fx.lastShotKind - KIND_WEAPON;
        const float u = (fx.time - fx.lastShot) / .14f, fa = 1 - u;
        float mx, my; toPx(g, g.playerX, g.playerY, mx, my);
        const float an = -fx.lastShotAim, ca = std::cos(an), sa = std::sin(an);  // screen angle (y down)
        mx += ca * 20; my += sa * 20;
        const Rgb wc = kWeaponFx[wi].color;
        auto ray = [&](float ang, float l0, float l1, float w, Col c) { line(mx + std::cos(ang) * l0, my + std::sin(ang) * l0, mx + std::cos(ang) * l1, my + std::sin(ang) * l1, w, c, true); };
        glow(mx, my, 26 * fa + 8, C(wc, .6f * fa));
        switch (wi) {
            case 0: for (int k = -3; k <= 3; k++) ray(an + k * .13f, 4, 30 + 26 * u, 2.4f, C(wc, .9f * fa)); break;                              // shotgun: wide blast cone
            case 1: for (int k = 0; k < 4; k++) ray(an + k * 1.5708f + .4f, 2, 9 * fa + 3, 1.6f, C({1, 1, 1}, .9f * fa)); break;               // smg: tiny star flash
            case 2: for (int k = 0; k < 4; k++) glow(mx + ca * (8 + k * 12 * u) + (k - 1.5f) * sa * -3, my + sa * (8 + k * 12 * u) + (k - 1.5f) * ca * 3, 11 - k * 1.5f, C(k < 2 ? Rgb{1, .8f, .3f} : Rgb{1, .3f, .05f}, .6f * fa)); break;  // flame jet
            case 3: ray(an, 0, 150 * (.3f + u), 3.0f, C({.8f, 1, 1}, .9f * fa)); ray(an, 0, 150 * (.3f + u), 9.0f, C(wc, .3f * fa)); ringShape(mx, my, 10 + 22 * u, C(wc, .8f * fa)); break;  // railgun beam flash
            case 4: for (int k = 0; k < 6; k++) { const float a2 = an + (k - 2.5f) * .22f; disc(mx + std::cos(a2) * (8 + 26 * u), my + std::sin(a2) * (8 + 26 * u), 2.4f, C({.85f, .95f, 1}, .9f * fa), true); } break;  // frost puff
            case 5: ringShape(mx - ca * 34, my - sa * 34, 8 + 24 * u, C({.7f, .7f, .75f}, .5f * fa), false); glow(mx - ca * 30, my - sa * 30, 24 * fa + 6, C({1, .6f, .25f}, .5f * fa)); break;  // backblast
            case 6: ringShape(mx, my, 6 + 26 * u, C(wc, .9f * fa)); ringShape(mx, my, 3 + 14 * u, C({1, 1, 1}, .7f * fa)); break;           // disc: spinning ring
            case 7: { float px2 = mx, py2 = my; for (int k = 1; k <= 5; k++) { const float nx = mx + ca * k * 9 + sa * ((k * 37) % 7 - 3) * 2.2f * fa, ny = my + sa * k * 9 - ca * ((k * 37) % 7 - 3) * 2.2f * fa; line(px2, py2, nx, ny, 1.8f, C({1, 1, .85f}, .9f * fa), true); px2 = nx; py2 = ny; } break; }  // chain: zigzag arc
            case 8: for (int k = 0; k < 5; k++) { const float a2 = an + (k - 2) * .45f; glow(mx + std::cos(a2) * (6 + 16 * u), my + std::sin(a2) * (6 + 16 * u), 6, C(wc, .8f * fa)); } break;  // swarm: spawning pods
            case 9: ringShape(mx, my, 8 + 28 * u, C(wc, .8f * fa)); disc(mx, my, 7 * fa, C({1, 1, 1}, .8f * fa), true); break;            // grenade thump
            case 10: ray(an, 0, 190 * (.3f + u), 1.8f, C({1, .95f, 1}, .95f * fa)); ray(an, 0, 190 * (.3f + u), 6.0f, C(wc, .3f * fa)); line(mx - 7 * fa, my, mx + 7 * fa, my, 1.4f, C({1, 1, 1}, fa), true); break;  // sniper: thin tracer
            default: ringShape(mx, my, 12 + 30 * u, C(wc, .9f * fa)); ringShape(mx, my, 5 + 18 * u, C({1, .7f, 1}, .6f * fa)); break;         // rift: portal pulse
        }
    }
    if (g.rocketLockT() > 0) {  // rocket lock-on: a shrinking reticle with a rotating bracket ring and cross-hair on the target, plus a charging glow at the ship
        float lx, ly, sx, sy; g.rocketLockPos(lx, ly); toPx(g, lx, ly, sx, sy);
        const float u = 1 - g.rocketLockT() / .45f, R = 46 - 22 * u, a = .5f + .5f * u, rot = fx.time * 5;
        const Rgb rc{1, .3f, .3f};
        ringShape(sx, sy, R, C(rc, .8f * a)); ringShape(sx, sy, R * .45f, C(rc, .5f * a));
        for (int k = 0; k < 4; k++) {
            const float an = rot + k * 1.5708f;
            line(sx + std::cos(an) * (R + 3), sy + std::sin(an) * (R + 3), sx + std::cos(an) * (R + 15), sy + std::sin(an) * (R + 15), 2.2f, C(rc, a), true);
        }
        line(sx - 10, sy, sx + 10, sy, 1.4f, C({1, .8f, .8f}, a), true); line(sx, sy - 10, sx, sy + 10, 1.4f, C({1, .8f, .8f}, a), true);
        glow(sx, sy, R * 1.6f, C(rc, .18f * a));
        float px0, py0; toPx(g, g.playerX, g.playerY, px0, py0);
        glow(px0, py0, 20 + 26 * u, C({1, .55f, .2f}, .5f * u));  // charging
    }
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
            disc(px, py, b.r * 1.5f, C({.04f, .02f, 0}, .5f));
            glow(px, py, b.r * 3.0f, C({1, .62f, .26f}, .55f));
            disc(px, py, b.r * 1.0f, C({1, .5f, .15f}, 1));
            disc(px, py, b.r * .5f, C({1, .92f, .7f}, .95f), true);
            continue;
        }
        if (b.enemy) {  // hostile: hot red core with halo
            if (b.bStyle > 0 && drawBossBullet(g, fx, b, px, py)) continue;  // designed boss bullet look
            const bool lance = b.kind == KIND_LANCER;
            disc(px, py, b.r * 1.5f, C({.02f, .0f, .04f}, .5f));  // dark rim: hostile rounds stay readable against dense waves and bright effects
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
            c = kCompanionColors[g.companionIndex]; widthK = .9f; glowK = 3.4f; streak = std::max(streak, .05f);
        } else {  // main gun: the colour of the equipped ship (owner 76)
            const int bsi = (skinIdx_ < 0 || skinIdx_ > 7) ? 0 : skinIdx_;
            c = Rgb{kSkinBullet[bsi][0], kSkinBullet[bsi][1], kSkinBullet[bsi][2]};
        }
        const float speed = std::hypot(b.vx, b.vy) * halfH;
        if (b.crit) { c = {1.0f, .82f, .3f}; glowK *= 1.4f; }
        const float len = std::max(b.r * 2.2f, speed * streak);
        const float ang = std::atan2(-b.vy, b.vx);
        quad(px - std::cos(ang) * len * .5f, py - std::sin(ang) * len * .5f, len * .5f, b.r * widthK * 1.15f, ang, 3, C(c, .95f), true);
        glow(px, py, b.r * glowK, C(c, .4f));
        disc(px, py, b.r * .55f, C(lighten(c, .8f), .95f), true);
        if (b.kind == KIND_COMPANION) {  // companion bolt: bright white core, twinkling halo and a faint spark tail
            const float tw = .75f + .25f * std::sin(fx.time * 40 + b.x * 23);
            disc(px, py, b.r * .3f, C({1, 1, 1}, tw), true);
            strokeCircle(px, py, b.r * 1.5f * tw, 1.2f, C(c, .45f));
            disc(px - std::cos(ang) * b.r * 3.2f, py - std::sin(ang) * b.r * 3.2f, b.r * .45f, C(c, .4f), true);
        }
        if (b.kind >= KIND_WEAPON && b.kind < KIND_WEAPON + kWeaponCount && b.kind != KIND_WEAPON + 5) {  // per-weapon bullet bodies (the rocket has its own below)
            const int wi = b.kind - KIND_WEAPON; const float tt = fx.time, ph = b.x * 31 + b.y * 17;
            const float ca = std::cos(ang), sa = std::sin(ang);
            switch (wi) {
                case 2: for (int k = 0; k < 4; k++) { const float fl = 1 + .35f * std::sin(tt * 40 + ph + k); glow(px - ca * k * 5, py - sa * k * 5 - k * 1.5f, b.r * (2.2f - k * .35f) * fl, C(k < 2 ? Rgb{1, .8f, .3f} : Rgb{1, .3f, .05f}, .45f - k * .08f)); } break;  // flame: fireball
                case 3: line(px - ca * 70, py - sa * 70, px, py, 2.0f, C({1, 1, 1}, .9f), true); ringShape(px + ca * 4, py + sa * 4, 7, C(c, .6f)); break;  // railgun: long beam + head ring
                case 4: { const float R = b.r * 1.6f + 2, rt = tt * 6; const float P[8] = {std::cos(rt) * R, std::sin(rt) * R, std::cos(rt + 1.5708f) * R * .55f, std::sin(rt + 1.5708f) * R * .55f, std::cos(rt + 3.1416f) * R, std::sin(rt + 3.1416f) * R, std::cos(rt + 4.7124f) * R * .55f, std::sin(rt + 4.7124f) * R * .55f}; fillPoly(px, py, P, 4, 1.0f, 0, C({.85f, .95f, 1}, .85f)); disc(px - ca * 12, py - sa * 12, 1.8f, C({.85f, .95f, 1}, .7f), true); break; }  // cryo: spinning crystal + frost trail
                case 6: { const float rt = tt * 18 + ph; ringShape(px, py, b.r * 1.5f, C(c, .8f)); for (int k = 0; k < 4; k++) { const float a2 = rt + k * 1.5708f; line(px + std::cos(a2) * b.r * .9f, py + std::sin(a2) * b.r * .9f, px + std::cos(a2) * b.r * 1.9f, py + std::sin(a2) * b.r * 1.9f, 2.4f, C({1, 1, 1}, .9f), true); } break; }  // disc: spinning saw
                case 7: { float qx = px, qy = py; for (int k = 1; k <= 5; k++) { const float nx = px - ca * k * 7 + sa * std::sin(tt * 50 + k * 2.3f + ph) * 5, ny = py - sa * k * 7 - ca * std::sin(tt * 50 + k * 2.3f + ph) * 5; line(qx, qy, nx, ny, 1.8f, C({1, 1, .8f}, .8f - k * .12f), true); qx = nx; qy = ny; } break; }  // chain: crackling arc
                case 8: for (int k = 1; k <= 4; k++) glow(px - ca * k * 6 + sa * std::sin(tt * 18 + k + ph) * 3, py - sa * k * 6 - ca * std::sin(tt * 18 + k + ph) * 3, b.r * (1.4f - k * .2f), C(c, .4f - k * .07f)); break;  // swarm: wiggling pod trail
                case 9: { const float pl = .5f + .5f * std::sin(tt * 14 + ph); disc(px, py, b.r * 1.1f, C({.1f, .25f, .2f}, .95f)); ringShape(px, py, b.r * 1.35f, C(c, .4f + .5f * pl)); disc(px, py, b.r * .35f, C({1, 1, 1}, pl), true); break; }  // grenade: pulsing bomb
                case 10: line(px - ca * 110, py - sa * 110, px, py, 1.4f, C({1, .9f, 1}, .8f), true); glow(px, py, b.r * 3.0f, C({1, 1, 1}, .5f)); break;  // sniper: hairline tracer + bright tip
                case 11: for (int k = 0; k < 3; k++) { const float a2 = tt * 9 + k * 2.0944f; glow(px + std::cos(a2) * b.r * 1.3f, py + std::sin(a2) * b.r * 1.3f, b.r * .6f, C({1, .5f, 1}, .6f)); } ringShape(px, py, b.r * 1.8f + 2 * std::sin(tt * 8), C(c, .5f)); break;  // rift: swirling singularity
                default: break;
            }
        }
        if (b.kind == KIND_WEAPON + 5) {  // rocket: roaring exhaust flame + smoke puffs behind the warhead
            const float fl = 1 + .3f * std::sin(fx.time * 60 + b.x * 40);
            for (int k = 1; k <= 5; k++) glow(px - std::cos(ang) * k * b.r * 1.3f, py - std::sin(ang) * k * b.r * 1.3f, b.r * (1.7f - k * .2f) * fl, C(k < 3 ? Rgb{1, .75f, .3f} : Rgb{1, .35f, .1f}, .5f - k * .07f));
            for (int k = 0; k < 3; k++) { const float d = (k + 1) * b.r * 2.6f + std::fmod(fx.time * 40 + k * 7.0f, 6.0f); disc(px - std::cos(ang) * d, py - std::sin(ang) * d, b.r * (.5f + k * .25f), C({.6f, .6f, .65f}, .16f)); }
        }
    }
}

void Renderer::drawOrbs(const Game& g, const Fx& fx) {
    static const Rgb kPk[kPickupKinds] = {{1, .85f, .24f}, {.32f, .97f, 1}, {1, .36f, .84f}, {1, .54f, .24f}, {.3f, 1, .72f}, {.61f, .91f, 1}, {1, .95f, .42f},
                                          {1, .82f, .4f}, {.48f, .66f, 1}, {1, .35f, .43f}, {1, .48f, .24f}, {.78f, .49f, 1}, {.36f, 1, .6f}, {1, .88f, .4f}};
    // extras.js _pkTexture/_draw: every power-up is a dark disc with a coloured ring and its OWN vector icon (JS px units), bobbing and pulsing
    for (const Pickup& c : g.pickups) {
        float px, py;
        toPx(g, c.x, c.y, px, py);
        const float tt = fx.time + c.t;
        py += std::sin(tt * 4) * 3;
        const float sc = 1.0f + std::sin(tt * 6) * .07f;
        const float blink = c.life < 3.0f ? (.4f + .6f * std::fabs(std::sin(tt * 10))) : 1.0f;
        const Rgb col = kPk[c.kind % kPickupKinds];
        const Col cc = C(col, blink), white = C({1, 1, 1}, blink), dark = C({.027f, .063f, .11f}, blink);
        auto poly = [&](const float* pts, int n, Col k) { fillPoly(px, py, pts, n, sc, 0, k); };
        auto line = [&](float x0, float y0, float x1, float y1, float w, Col k) {
            const float mx = (x0 + x1) * .5f, my = (y0 + y1) * .5f, len = std::hypot(x1 - x0, y1 - y0) * .5f + w * .5f, ang = std::atan2(y1 - y0, x1 - x0);
            quad(px + mx * sc, py + my * sc, len * sc, w * .5f * sc, ang, 4, k, false);
        };
        auto box = [&](float x0, float y0, float x1, float y1, Col k) { rect(px + x0 * sc, py + y0 * sc, px + x1 * sc, py + y1 * sc, k, k, k, k, false); };
        auto dot = [&](float x, float y, float r, Col k) { disc(px + x * sc, py + y * sc, r * sc, k, false); };
        auto star = [&](float ro, float ri, Col k) {
            float pts[32];
            for (int i = 0; i < 16; i++) { const float a = (i / 16.0f) * 2 * kPi - kPi / 2, r = (i % 2 == 0) ? ro : ri; pts[i * 2] = std::cos(a) * r; pts[i * 2 + 1] = std::sin(a) * r; }
            poly(pts, 16, k);
        };
        glow(px, py, 34 * sc, C(col, .42f * blink));
        dot(0, 0, 18, dark);
        ringShape(px, py, 18 * sc, cc);
        switch (c.kind) {
            case PK_OVERDRIVE: { static const float P[12] = {3, -11, -7, 2, -1, 2, -4, 11, 7, -3, 1, -3}; poly(P, 6, cc); break; }
            case PK_SHIELD: {
                static const float P[12] = {0, -11, 9, -7, 8, 3, 0, 11, -8, 3, -9, -7}, Q[12] = {0, -6, 4, -4, 3, 2, 0, 6, -3, 2, -4, -4};
                poly(P, 6, cc); poly(Q, 6, dark); break; }
            case PK_MAGNET: {
                line(-7, -8, -7, 0, 4.5f, cc); line(7, -8, 7, 0, 4.5f, cc);
                for (int i = 0; i < 8; i++) { const float a0 = kPi - kPi * i / 8, a1 = kPi - kPi * (i + 1) / 8; line(std::cos(a0) * 7, std::sin(a0) * 7, std::cos(a1) * 7, std::sin(a1) * 7, 4.5f, cc); }
                box(-9.5f, -10, -4.5f, -6, white); box(4.5f, -10, 9.5f, -6, white); break; }
            case PK_NOVA: star(12, 5, cc); dot(0, 0, 3, white); break;
            case PK_HEAL: box(-3.2f, -10, 3.2f, 10, cc); box(-10, -3.2f, 10, 3.2f, cc); break;
            case PK_FREEZE: for (int i = 0; i < 3; i++) { const float a = (i / 3.0f) * kPi; line(std::cos(a) * -11, std::sin(a) * -11, std::cos(a) * 11, std::sin(a) * 11, 2.4f, cc); } break;
            case PK_BOLT: { static const float P[12] = {5, -12, -6, 1, 0, 1, -5, 12, 7, -2, 1, -2}; poly(P, 6, cc); dot(0, 0, 2.2f, white); break; }
            case PK_COINS: {
                static const float P[8] = {0, -11, 8, 0, 0, 11, -8, 0}, Q[8] = {0, -6, 3, -1, 0, 0, -3, -1};
                poly(P, 4, cc); poly(Q, 4, white); break; }
            case PK_PIERCE: line(-9, -7, -2, 0, 3.2f, cc); line(-2, 0, -9, 7, 3.2f, cc); line(-1, -7, 6, 0, 3.2f, cc); line(6, 0, -1, 7, 3.2f, cc); line(8, -5, 8, 5, 3.2f, cc); break;
            case PK_LIFESTEAL: { static const float P[20] = {0, 10, -6, 5, -11, -2, -9, -8, -4, -9, 0, -5, 4, -9, 9, -8, 11, -2, 6, 5}; poly(P, 10, cc); break; }
            case PK_EXPLOSIVE: star(12, 5.5f, cc); dot(0, 0, 2.4f, white); break;
            case PK_HOMING: {
                ringShape(px, py, 8 * sc, cc); dot(0, 0, 3.4f, cc);
                line(-12, 0, -6, 0, 2.4f, cc); line(6, 0, 12, 0, 2.4f, cc); line(0, -12, 0, -6, 2.4f, cc); line(0, 6, 0, 12, 2.4f, cc); break; }
            case PK_REGEN: box(-2.8f, -10, 2.8f, 10, cc); box(-10, -2.8f, 10, 2.8f, cc); break;
            default: {  // PK_XPMULT: four-point sparkle
                static const float P[16] = {0, -12, 1.6f, -1.6f, 12, 0, 1.6f, 1.6f, 0, 12, -1.6f, 1.6f, -12, 0, -1.6f, -1.6f};
                poly(P, 8, cc); dot(0, 0, 2, white); break; }
        }
    }
    if (g.tShield > 0) {  // shield bubble around the player: a clearly larger energy sphere with a soft fill, a bright rim and slow rotating arcs
        float sx, sy; toPx(g, g.playerX, g.playerY, sx, sy);
        const float a = g.tShield < 1.5f ? (.35f + .5f * std::fabs(std::sin(g.tShield * 12))) : .8f;
        const float R = 44 + 2.5f * std::sin(fx.time * 3.0f);
        const Rgb sc2{.32f, .97f, 1};
        glow(sx, sy, R * 2.0f, C(sc2, .20f * a));
        disc(sx, sy, R, C(sc2, .07f * a));
        ringShape(sx, sy, R, C(sc2, .85f * a));
        ringShape(sx, sy, R - 4, C(sc2, .25f * a));
        for (int k = 0; k < 3; k++) {  // rotating highlight arcs
            const float a0 = fx.time * 1.4f + k * 2.0944f;
            for (int j = 0; j < 8; j++) {
                const float t0 = a0 + j * .05f, t1 = a0 + (j + 1) * .05f;
                line(sx + std::cos(t0) * (R + 4), sy + std::sin(t0) * (R + 4), sx + std::cos(t1) * (R + 4), sy + std::sin(t1) * (R + 4), 2.0f, C({1, 1, 1}, .7f * a * (1 - j / 9.0f)));
            }
        }
    }
    // orb.js textures (static, no pulse): purple orb with a white dot, golden rare orb, pink heart with a white cross
    for (const Orb& o : g.orbs) {
        float px, py;
        toPx(g, o.x, o.y, px, py);
        const Col W = C({1, 1, 1}, 1);
        if (o.kind == 2) {
            glow(px, py, 18, C({1.0f, .36f, .60f}, .85f));
            glow(px, py, 6, C({1, 1, 1}, .9f));
            rect(px - 2, py - 7, px + 2, py + 7, W, W, W, W, false); rect(px - 7, py - 2, px + 7, py + 2, W, W, W, W, false);
            continue;
        }
        if (o.kind == 1) {
            glow(px, py, 18, C({1.0f, .82f, .40f}, .85f));
            glow(px, py, 6, C({1, 1, 1}, .9f));
            continue;
        }
        glow(px, py, 14, C({.61f, .42f, 1.0f}, .75f));
        disc(px, py, 5, C({.61f, .42f, 1.0f}, 1), false);
        disc(px - 1, py - 1, 2, W, false);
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
    // vfx.js: the red edge glow / vignette (low HP, hit) is disabled in the original (edge alpha fixed at 0), so it is not drawn here either.
    constexpr bool kRedEdges = false;
    const float s = kRedEdges ? std::clamp(fx.damageFlash * .55f + fx.lowHp * .4f, 0.0f, .8f) : 0.0f;
    if (s > .01f) {
        const Col e{1, .05f, .08f, s}, z{1, .05f, .08f, 0};
        const float w = std::min(W, H) * .28f;
        rect(0, 0, w, H, e, z, z, e, false);            // left
        rect(W - w, 0, W, H, z, e, e, z, false);        // right
        rect(0, 0, W, w, e, e, z, z, false);            // top
        rect(0, H - w, W, H, z, z, e, e, false);        // bottom
    }
    if (fx.pFlash > .001f) {  // #polishFlash: radial colour, opacity .85 -> 0 (ease-out), screen blend
        const float u = 1 - fx.pFlash / .65f, op = .85f * (1 - u * (2 - u));
        glow(vw_ * .5f, vh_ * .5f, std::hypot((float)vw_, (float)vh_) * .38f, C(fx.pFlashCol, op * 2.2f));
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
    if (g.controlMode == 1 || (g.controlMode == 2 && !g.touchActive)) return;  // direct-touch has no stick; the dynamic one shows only while touching
    const JoystickGeometry joy = g.joystick();
    float ox = 0, oy = 0;
    if (g.touchActive) {
        ox = std::clamp(g.touchX - joy.cx, -joy.maxTravel, joy.maxTravel);
        oy = std::clamp(g.touchY - joy.cy, -joy.maxTravel, joy.maxTravel);
        const float m = std::hypot(ox, oy);
        if (m > joy.maxTravel) { ox *= joy.maxTravel / m; oy *= joy.maxTravel / m; }
    }
    // hud.css .stick/.nub at hud-rim.css opacity .55: faint #52f7ff ring (border 33, fill 10..05) and a glowing nub (fill 44..22, border 88)
    const Rgb cy3 = {.322f, .969f, 1.0f};
    const float o = .55f, bw = 2.0f * g.density;
    disc(joy.cx, joy.cy, joy.size * .5f, C(cy3, .05f * o));
    ringShape(joy.cx, joy.cy, joy.size * .5f - bw, C(cy3, .18f * o));
    glow(joy.cx + ox, joy.cy + oy, joy.nub * .8f, C(cy3, .3f * o));
    disc(joy.cx + ox, joy.cy + oy, joy.nub * .5f, C(cy3, .2f * o));
    ringShape(joy.cx + ox, joy.cy + oy, joy.nub * .5f, C(cy3, .53f * o));
}

void Renderer::drawHud(const Game& g, const Fx& fx) {
    const float W = (float)vw_, H = (float)vh_;
    const float s = std::max(1.0f, g.density * .75f);
    const float y = H * .5f * (1.0f - .91f) * 1.0f + 6 * s;
    // owner review: the HP/boss dot rows and the top-edge XP bar are not in the original HUD (Kotlin draws the bars)
    (void)W; (void)H; (void)y; (void)s;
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
    const auto tr0 = std::chrono::steady_clock::now();
    perfFlushMs = 0; perfVerts = 0; perfDraws = 0; perfOver = 0; perfF[0] = perfF[1] = perfF[2] = 0;
    vw_ = std::max(1, g.width);
    vh_ = std::max(1, g.height);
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
    perfBuildMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tr0).count() - perfFlushMs;
}

}  // namespace neon
