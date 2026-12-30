#include <chrono>
#include <algorithm>
// Host render harness: runs the real Game + Fx + Renderer on Mesa software GLES and writes screenshots (PPM).
// Usage: hostrender <scene> <out.ppm> [width height density] ; scenes: start, mid, boss, late
#include "art/ArtAtlas.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "Fx.h"
#include "Game.h"
#include "Renderer.h"

extern "C" {
typedef void* EGLDisplay; typedef void* EGLConfig; typedef void* EGLContext; typedef void* EGLSurface; typedef int EGLint; typedef unsigned EGLBoolean; typedef unsigned EGLenum;
EGLDisplay eglGetDisplay(void*); EGLBoolean eglInitialize(EGLDisplay, EGLint*, EGLint*); EGLBoolean eglBindAPI(EGLenum);
EGLBoolean eglChooseConfig(EGLDisplay, const EGLint*, EGLConfig*, EGLint, EGLint*);
EGLSurface eglCreatePbufferSurface(EGLDisplay, EGLConfig, const EGLint*); EGLContext eglCreateContext(EGLDisplay, EGLConfig, EGLContext, const EGLint*);
EGLBoolean eglMakeCurrent(EGLDisplay, EGLSurface, EGLSurface, EGLContext);
}

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: hostrender <scene> <out.ppm> [w h density] [atlas.rgba]\n"); return 2; }
    const std::string scene = argv[1];
    const int W = argc > 3 ? std::atoi(argv[3]) : 2400, H = argc > 4 ? std::atoi(argv[4]) : 1080;
    const float density = argc > 5 ? (float)std::atof(argv[5]) : 2.75f;
    const char* atlasPath = argc > 6 ? argv[6] : nullptr;

    EGLDisplay dpy = eglGetDisplay(nullptr); eglInitialize(dpy, nullptr, nullptr); eglBindAPI(0x30A0 /*OPENGL_ES_API*/);
    const EGLint ca[] = {0x3033, 1 /*PBUFFER_BIT*/, 0x3040, 0x40 /*ES3*/, 0x3024, 8, 0x3023, 8, 0x3022, 8, 0x3021, 8, 0x3038};
    EGLConfig cfg; EGLint n = 0;
    if (!eglChooseConfig(dpy, ca, &cfg, 1, &n) || n < 1) { std::fprintf(stderr, "no EGL config\n"); return 1; }
    const EGLint pa[] = {0x3057, W, 0x3056, H, 0x3038};
    EGLSurface surf = eglCreatePbufferSurface(dpy, cfg, pa);
    const EGLint cx[] = {0x3098, 3, 0x3038};
    EGLContext ctx = eglCreateContext(dpy, cfg, nullptr, cx);
    if (!eglMakeCurrent(dpy, surf, surf, ctx)) { std::fprintf(stderr, "make current failed\n"); return 1; }

    neon::Renderer r;
    if (!r.init()) { std::fprintf(stderr, "renderer init failed\n"); return 1; }
    if (atlasPath) {
        const int CELLPX = std::getenv("ATLASCELL") ? std::atoi(std::getenv("ATLASCELL")) : 128, ATLASPX = CELLPX * 12;
        std::vector<unsigned char> px((size_t)ATLASPX * ATLASPX * 4);
        if (FILE* f = std::fopen(atlasPath, "rb")) { if (std::fread(px.data(), 1, px.size(), f) != px.size()) std::fprintf(stderr, "short atlas\n"); std::fclose(f); }
        art::renderAtlasCells(px.data(), CELLPX, 12, false);  // sprites drawn by C++ code
        GLuint tex; glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, ATLASPX, ATLASPX, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        r.setAtlas(tex, 12);
        if (const char* lq = std::getenv("LITQ"); lq && std::atoi(lq) > 0) {  // visual-25d lit atlas: 3 columns (albedo|normal|emissive) x LA_COUNT rows of 512 px cells
            const int rows = 4; std::vector<unsigned char> lp((size_t)1536 * 512 * rows * 4);
            if (FILE* f = std::fopen((std::string(atlasPath) + ".lit.rgba").c_str(), "rb")) { if (std::fread(lp.data(), 1, lp.size(), f) != lp.size()) std::fprintf(stderr, "short lit atlas\n"); std::fclose(f); }
            GLuint lt; glGenTextures(1, &lt); glBindTexture(GL_TEXTURE_2D, lt);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1536, 512 * rows, 0, GL_RGBA, GL_UNSIGNED_BYTE, lp.data()); glGenerateMipmap(GL_TEXTURE_2D);
            r.setLitAtlas(lt, rows); r.setLitQuality(std::atoi(lq));
        }
        if (!std::getenv("NOBOSSHI")) {  // high-resolution boss atlas next to the main one (<atlas>.boss.rgba / .boss.mask), as the app builds it
            std::vector<unsigned char> hp(2048 * 2048 * 4); unsigned mask = 0;
            if (FILE* f = std::fopen((std::string(atlasPath) + ".boss.rgba").c_str(), "rb")) { if (std::fread(hp.data(), 1, hp.size(), f) == hp.size()) { if (FILE* m = std::fopen((std::string(atlasPath) + ".boss.mask").c_str(), "r")) { std::fscanf(m, "%u", &mask); std::fclose(m); } } std::fclose(f); }
            if (mask) {
                GLuint ht; glGenTextures(1, &ht); glBindTexture(GL_TEXTURE_2D, ht);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 2048, 2048, 0, GL_RGBA, GL_UNSIGNED_BYTE, hp.data());
                r.setBossAtlas(ht, 4, mask);
            }
        }
        if (const char* sk = std::getenv("SKIN")) r.setSkin(std::atoi(sk));
    }
    neon::Game g(7); g.resize(W, H, density); glViewport(0, 0, W, H);
    neon::Fx fx; g.start(); fx.reset(g);

    float seconds = 8;
    if (scene == "mid") { g.wave = 12; g.upLevel[neon::UP_MULTISHOT] = 2; g.upLevel[neon::UP_OVERCLOCK] = 3; g.upLevel[neon::UP_PIERCE] = 1; seconds = 14; }
    else if (scene == "boss") { g.wave = 9; g.enemies.clear(); g.spawnLeft = 0; seconds = 6; }
    else if (scene.rfind("boss", 0) == 0 && scene.size() > 4) {  // bossN: force boss id N (B3), phase 3
        g.wave = 9; g.enemies.clear(); g.spawnLeft = 0; g.spawnBoss(std::atoi(scene.c_str() + 4)); seconds = 0.5f;
        g.boss.phase = std::getenv("BOSSPHASE") ? std::atoi(std::getenv("BOSSPHASE")) : 3; g.boss.x = g.playerX + .55f; g.boss.y = g.playerY + .1f; g.boss.entrance = 0;
        if (std::getenv("BOSSBUL")) {  // designed bullet looks: a fan of the boss's own bullet style (+ the "just fired" glow)
            const int bi = std::atoi(scene.c_str() + 4);
            for (int i = 0; i < 9; i++) {
                const float a = 2.3f + i * .12f;
                neon::Bullet b{g.boss.x + std::cos(a) * .3f, g.boss.y + std::sin(a) * .3f, std::cos(a) * .35f, std::sin(a) * .35f, 3.45f, 6, 10, true, neon::KIND_BOSS};
                b.bStyle = bi + 1; g.bullets.push_back(b);
            }
        }
    }
    else if (scene == "lit25") {  // visual-25d prototype: the player + a few TANKs (the baked 3D enemy); LITQ=0 legacy / 1 medium / 2 high
        g.enemies.clear(); g.spawnLeft = 0; seconds = 0.2f; g.wave = 1;
        const float xs[4] = {.34f, -.42f, .12f, -.1f}, ys[4] = {.05f, -.12f, -.26f, .27f};
        for (int i = 0; i < 4; i++) {
            neon::Enemy e{}; e.type = neon::TANK; e.r = 17; e.hp = e.maxHp = 400; e.phase = (float)i; e.x = g.playerX + xs[i]; e.y = g.playerY + ys[i];
            g.enemies.push_back(e);
        }
    }
    else if (scene == "shapes") {  // B2: one of each procedural enemy around the player
        g.enemies.clear(); g.spawnLeft = 0; seconds = 0.2f;
        const int ts[4] = {neon::MINELAYER, neon::VORTEX, neon::LANCER, neon::HIVE};
        const float rs[4] = {15, 17, 15, 24};
        for (int i = 0; i < 4; i++) {
            neon::Enemy e{}; e.type = ts[i]; e.r = rs[i]; e.hp = e.maxHp = 100; e.x = g.playerX + (i - 1.5f) * 0.28f; e.y = g.playerY + 0.15f;
            g.enemies.push_back(e);
        }
    }
    else if (scene == "damaged" || scene == "fly") {  // realismFX: wounded enemies, boss-free arena, player at low HP
        g.enemies.clear(); g.spawnLeft = 0; seconds = 3; g.playerHp = 20;
        for (int i = 0; i < 6; i++) {
            neon::Enemy e{}; e.type = i % 3 ? neon::TANK : neon::CHASER; e.uid = 100 + i; e.x = g.playerX + (i - 2.5f) * .3f; e.y = g.playerY + (i % 2 ? .3f : -.3f);
            e.r = neon::kEnemyDefs[e.type].r; e.maxHp = 100; e.hp = i < 3 ? 12.0f : 40.0f; e.speed = 0; g.enemies.push_back(e);
        }
    }
    else if (scene == "fly") { seconds = 3; }  // lifeFX: player in motion, dash at the end (renders every frame)
    else if (scene == "hazards") {  // requests 22/23: meteor warning/falling/impact, fire patches, black holes
        g.enemies.clear(); g.spawnLeft = 0; seconds = 0.02f;
        const float px = g.playerX, py = g.playerY;
        const float ts[5] = {.25f, .9f, 1.05f, 1.2f, 1.43f};  // early warning, late warning, three stages of falling, impact
        for (int i = 0; i < 5; i++) {
            const bool hit = i == 4;
            g.meteors.push_back({px + (i - 2.0f) * .55f, py + (i % 2 ? -.18f : .12f), 66, hit ? 1.3f + .13f : ts[i], hit, false, i % 2 ? -.45f : .5f, -1.0f});
        }
        g.firePatches.push_back({px - .5f, py - .55f, 90, 3.0f, 3.5f, 0, 0});
        g.firePatches.push_back({px - .1f, py - .6f, 50, 1.0f, 2.0f, 0, 0});
        g.blackHoles.push_back({px + .55f, py - .5f, 220, 400, 2.5f, 3.0f, 0, 0, 1.0f});
    }
    else if (scene == "pickups") {  // owner 56/41: every power-up icon and the three orb kinds
        g.enemies.clear(); g.spawnLeft = 0; seconds = 1;
        for (int k = 0; k < neon::kPickupKinds; k++) g.pickups.push_back({k, -.36f + (k % 5) * .18f, .14f + (k / 5) * .12f, 14.0f, 0.0f});
        g.orbs.push_back({-.15f, -.2f, 5, 0}); g.orbs.push_back({0, -.2f, 5, 1}); g.orbs.push_back({.15f, -.2f, 0, 2});
    }
    else if (scene == "allen") {  // owner 80: every enemy type in a grid (designed sprites + animation)
        g.enemies.clear(); g.spawnLeft = 0; seconds = 0.02f;
        { neon::Enemy e{}; e.type = neon::CHASER; e.golden = true; e.uid = 900; e.x = g.playerX - .5f; e.y = g.playerY - .1f; e.r = 17; e.hp = e.maxHp = 100; e.speed = 0; e.goldVx = 1; e.goldVy = 0; e.goldLife = 30; g.enemies.push_back(e); }
        for (int i = 0; i < neon::kEnemyTypeCount; i++) {
            neon::Enemy e{}; e.type = i; e.uid = 500 + i; e.x = g.playerX + ((i % 7) - 3) * .21f; e.y = g.playerY + .55f - (i / 7) * .22f;
            e.r = neon::kEnemyDefs[i].r; e.hp = e.maxHp = 100; e.speed = 0; g.enemies.push_back(e);
        }
    }
    else if (scene == "story") {  // story enemies (B2): grunt..healer2 in a row
        g.enemies.clear(); g.spawnLeft = 0; seconds = 0.02f;
        for (int i = 0; i < 10; i++) {
            neon::Enemy e{}; e.type = neon::GRUNT + i; e.x = g.playerX + (i - 4.5f) * .3f; e.y = g.playerY + (i % 2 ? .25f : -.25f);
            e.r = neon::kEnemyDefs[e.type].r; e.hp = e.maxHp = 100; g.enemies.push_back(e);
        }
    }
    else if (scene.rfind("lvl", 0) == 0) {  // lvlN: story level N in an empty arena (story background check)
        g.startStory(std::atoi(scene.c_str() + 3)); g.enemies.clear(); g.spawnLeft = 0; seconds = 6;
    }
    else if (scene.rfind("sboss", 0) == 0) {  // sbossN: story boss of level N*10 (phase 2) next to the player
        g.startStory(std::atoi(scene.c_str() + 5) * 10); g.enemies.clear(); g.spawnLeft = 0; seconds = 0.02f;
        g.boss.x = g.playerX + .45f; g.boss.y = g.playerY + .1f; g.boss.phase = 2; g.boss.entrance = 0;
    }
    else if (scene.rfind("biome", 0) == 0 && scene.size() > 5) {  // biomeN: endless wave N*10+1 in an empty arena
        g.wave = std::atoi(scene.c_str() + 5) * 10 + 1; g.enemies.clear(); g.spawnLeft = 0; seconds = 6;
    }
    else if (scene == "late") { g.wave = 34; g.upLevel[neon::UP_MULTISHOT] = 3; g.upLevel[neon::UP_OVERCLOCK] = 6; g.upLevel[neon::UP_BLADES] = 3; seconds = 16; }
    const neon::JoystickGeometry js = g.joystick();  // static stick: drive it around its own centre (dp -> px)
    const float k = density, cxp = js.cx * k, cyp = js.cy * k, travel = js.maxTravel * .55f;
    g.touch(cxp, cyp, 0);
    const float dt = 1.0f / 60;
    for (int i = 0; i < (int)(seconds * 60); i++) {
        const float a = i * dt * 1.1f;  // wander in a circle
        g.touch(cxp + std::cos(a) * travel * k, cyp + std::sin(a) * travel * k, 1);
        g.update(dt); fx.update(dt, g);
        if (g.gameOver) { g.restart(); fx.reset(g); }
        g.playerHp = std::max(g.playerHp, g.playerMaxHp * .6f);
        if (scene == "damaged") { if (scene == "damaged") { g.playerHp = 20; for (auto& e : g.enemies) e.hp = std::min(e.hp, 40.0f); } if (scene == "fly" && i == (int)(seconds * 60) - 12) g.dash(); glViewport(0, 0, W, H); r.clearFrame(); r.render(g, fx); }  // realismFX needs frames to emit puffs
    }
    if (const char* vid = std::getenv("BOSSVIDEO"); vid && scene.rfind("boss", 0) == 0 && scene.size() > 4 && g.boss.active) {
        // BOSSVIDEO=<out.mp4> [BOSSNAME=<label>]: a scripted 15 s clip of one designed boss (phase 1 -> 2 -> 3, three wind-ups + volleys, death), 30 fps.
        const int bi = std::atoi(scene.c_str() + 4), CW = 900, CH = 660, x0 = W / 2 - 120, y0 = H / 2 - 330;
        const char* nm = std::getenv("BOSSNAME") ? std::getenv("BOSSNAME") : scene.c_str();
        char cmd[2048];
        std::snprintf(cmd, sizeof cmd,
            "ffmpeg -y -loglevel error -f rawvideo -pix_fmt rgb24 -s %dx%d -r 30 -i - -vf \"drawtext=fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf:text='%s':x=20:y=18:fontsize=34:fontcolor=white:box=1:boxcolor=black@0.5:boxborderw=8,"
            "drawtext=fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf:text='PHASE 1':x=20:y=%d:fontsize=28:fontcolor=0x9fe8ff:enable='between(t,0,4)',"
            "drawtext=fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf:text='PHASE 2':x=20:y=%d:fontsize=28:fontcolor=0xffd36b:enable='between(t,4,8)',"
            "drawtext=fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf:text='PHASE 3':x=20:y=%d:fontsize=28:fontcolor=0xff7b7b:enable='between(t,8,12.5)',"
            "drawtext=fontfile=/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf:text='DEFEATED':x=20:y=%d:fontsize=28:fontcolor=white:enable='gte(t,12.6)'\" -c:v libx264 -pix_fmt yuv420p -crf 26 \"%s\"",
            CW, CH, nm, CH - 56, CH - 56, CH - 56, CH - 56, vid);
        FILE* pipe = popen(cmd, "w");
        if (!pipe) { std::fprintf(stderr, "no ffmpeg\n"); return 1; }
        const float tele0[6] = {1.2f, 2.8f, 5.2f, 6.8f, 9.2f, 10.8f};
        std::vector<unsigned char> buf((size_t)W * H * 4), row((size_t)CW * CH * 3);
        const int frames = 450;
        for (int f = 0; f < frames; f++) {
            const float t = f / 30.0f;
            g.boss.entrance = 0; g.boss.phaseFlash = 0;
            if (t < 12.5f) { g.boss.active = true; g.boss.phase = t < 4 ? 1 : t < 8 ? 2 : 3; }
            for (int sub = 0; sub < 2; sub++) {
                for (int k2 = 0; k2 < 6; k2++) {
                    if (std::fabs(t + sub / 60.0f - tele0[k2]) < 1 / 120.0f) g.boss.telegraph = .35f;
                    if (std::fabs(t + sub / 60.0f - (tele0[k2] + .35f)) < 1 / 120.0f) {
                        for (int i = 0; i < 14; i++) {
                            const float a = 1.2f + i * .45f;
                            neon::Bullet b{g.boss.x + std::cos(a) * .3f, g.boss.y + std::sin(a) * .3f, std::cos(a) * .45f, std::sin(a) * .45f, 3.49f, 6, 10, true, neon::KIND_BOSS};
                            b.bStyle = bi + 1; g.bullets.push_back(b);
                        }
                    }
                }
                if (g.boss.telegraph > 0) g.boss.telegraph = std::max(0.0f, g.boss.telegraph - dt);
                for (auto& b : g.bullets) { b.x += b.vx * dt; b.y += b.vy * dt; b.life -= dt; }
                for (size_t i = g.bullets.size(); i-- > 0;) if (g.bullets[i].life <= 0) g.bullets.erase(g.bullets.begin() + (long)i);
                if (f == 375 && sub == 0) g.boss.hp = g.boss.maxHp * .1f;
                if (f == 378 && sub == 0) g.boss.active = false;  // the death animation starts
                fx.update(dt, g);
            }
            r.clearFrame(); r.render(g, fx); glFinish();
            glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, buf.data());
            for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
                const unsigned char* sp = &buf[((size_t)(H - 1 - (y0 + y)) * W + (x0 + x)) * 4];
                unsigned char* dp = &row[((size_t)y * CW + x) * 3]; dp[0] = sp[0]; dp[1] = sp[1]; dp[2] = sp[2];
            }
            std::fwrite(row.data(), 1, row.size(), pipe);
        }
        pclose(pipe);
        return 0;
    }
    glViewport(0, 0, W, H);
    if (scene.rfind("boss", 0) == 0 && scene.size() > 4 && g.boss.active) {  // contact-sheet states (tools/hostrender/boss_sheet.sh): BOSSTELE=1 wind-up, BOSSFIRE=1 a volley just left the boss
        g.boss.entrance = 0; g.boss.phaseFlash = 0;
        if (std::getenv("BOSSTELE")) g.boss.telegraph = .12f;  // the real wind-up counts .35 -> 0
        if (std::getenv("BOSSFIRE")) {
            const int bi = std::atoi(scene.c_str() + 4);
            for (int i = 0; i < 12; i++) {
                const float a = 1.2f + i * .43f;
                neon::Bullet b{g.boss.x + std::cos(a) * .3f, g.boss.y + std::sin(a) * .3f, std::cos(a) * .3f, std::sin(a) * .3f, 3.49f, 6, 10, true, neon::KIND_BOSS};
                b.bStyle = bi + 1; g.bullets.push_back(b);
            }
        }
        for (int i = 0; i < 3; i++) { fx.update(dt, g); r.clearFrame(); r.render(g, fx); }  // the renderer reads "fresh bullets" and eases its envelopes
        if (const char* de = std::getenv("BOSSDEATH")) {  // BOSSDEATH=<frames after the kill>: the designed-boss death (parts fly off, hull dissolves)
            g.boss.hp = g.boss.maxHp * .1f;
            for (int i = 0; i < 2; i++) { fx.update(dt, g); r.clearFrame(); r.render(g, fx); }
            g.boss.active = false;
            for (int i = 0, n = std::atoi(de); i < n; i++) { fx.update(dt, g); r.clearFrame(); r.render(g, fx); }
        }
    }
    if (scene == "allen" || scene == "lit25") for (int i = 0; i < 70; i++) { fx.update(dt, g); r.clearFrame(); r.render(g, fx); }  // let the spawn-in animation finish
    r.clearFrame(); r.render(g, fx); glFinish();
    if (std::getenv("PERFLOOP")) {  // relative shader/fill cost on the software rasterizer (CPU, not a phone GPU): median of 15 frames with glFinish
        std::vector<double> v;
        for (int i = 0; i < 15; i++) { auto t0 = std::chrono::steady_clock::now(); glViewport(0, 0, W, H); r.clearFrame(); r.render(g, fx); glFinish(); v.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); }
        std::sort(v.begin(), v.end()); std::fprintf(stderr, "[frame] median=%.1fms min=%.1fms\n", v[7], v[0]);
    }
    std::fprintf(stderr, "[perf] scene=%s verts=%d draws=%d overdraw=x%.1f build=%.2fms flush=%.2fms\n", scene.c_str(), r.perfVerts, r.perfDraws, r.perfOver, r.perfBuildMs, r.perfFlushMs);
    std::vector<unsigned char> buf((size_t)W * H * 4);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, buf.data());
    FILE* o = std::fopen(argv[2], "wb"); std::fprintf(o, "P6\n%d %d\n255\n", W, H);
    for (int y = H - 1; y >= 0; y--) for (int x = 0; x < W; x++) std::fwrite(&buf[((size_t)y * W + x) * 4], 1, 3, o);
    std::fclose(o);
    std::fprintf(stderr, "boss active=%d id=%d x=%.2f\n", g.boss.active, g.boss.id, g.boss.x);
    std::fprintf(stderr, "scene=%s wave=%d enemies=%zu hp=%.0f\n", scene.c_str(), g.wave, g.enemies.size(), g.playerHp);
    return 0;
}
