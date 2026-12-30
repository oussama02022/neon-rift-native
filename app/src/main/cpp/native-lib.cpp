// JNI bridge only. Game logic lives in game/Game.*, drawing in game/Renderer.*.
#include <algorithm>
#include "game/art/ArtAtlas.h"
#include <GLES3/gl3.h>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <android/log.h>
#include <jni.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

#include "audio/AudioBridge.h"
#include "audio/AudioEngine.h"
#include "audio/Mixer.h"
#include "audio/Music.h"
#include "audio/OggDecoder.h"
#include "game/Fx.h"
#include "game/FixedStep.h"
#include "game/Game.h"
#include "game/GameState.h"
#include "game/StoryCarryIO.h"
#include "game/Renderer.h"

namespace {
constexpr const char* TAG = "NeonRiftNative";
neon::Game g_game;
neon::Renderer g_renderer;
neon::Fx g_fx;
// Owner 40: the graphics options (resolution, auto quality, 30 fps cap) were removed by owner decision; there is one fixed
// visual budget (the original's mobile profile: 160/250 of the particles and 90/120 of the stars).
constexpr size_t kParticleCap = 448;     // 700 * 160 / 250
constexpr float kStarFraction = 0.75f;   // 90 / 120
neon::audio::Mixer g_mixer;
neon::audio::AudioEngine g_engine{g_mixer};
neon::audio::AudioBridge g_bridge{g_mixer};
neon::audio::MusicPlayer g_music;  // E4: music tracks decoded on demand, played through the mixer
std::atomic<bool> g_musicLoading[(int)neon::audio::MusicSlot::Count];
neon::StoryState g_story;  // story progress + carried player (GameState.h); D6 plugs it into Game later
neon::FixedStep g_step;  // fixed 60 Hz simulation step (fixedStep.js); Fx stays per-frame
AAssetManager* g_assets = nullptr;  // owned by the Java AssetManager (kept alive by a global ref)
std::atomic<bool> g_sfxLoaded{false};  // assets/sfx decoded into the mixer (E3b): when true the effects are played natively
std::mutex g_snapMu;  // guards g_statsSnap only: the UI poll reads this copy instead of waiting for g_mu (held by the whole render frame)
float g_statsSnap[20] = {};
// P0-1: touches never wait for the render frame. The UI thread (single producer) pushes into a lock-free ring; the GL thread
// (single consumer) drains it at the start of nativeRender, under g_mu, in arrival order.
struct TouchEv { float x, y; int action; };
constexpr unsigned kTouchCap = 256;  // power of two
TouchEv g_touchQ[kTouchCap];
std::atomic<unsigned> g_touchHead{0}, g_touchTail{0};  // head: next write (UI), tail: next read (GL)
void pushTouch(float x, float y, int action) {
    const unsigned h = g_touchHead.load(std::memory_order_relaxed);
    if (h - g_touchTail.load(std::memory_order_acquire) >= kTouchCap) return;  // full (GL thread stalled): drop the move, keep order
    g_touchQ[h & (kTouchCap - 1)] = {x, y, action};
    g_touchHead.store(h + 1, std::memory_order_release);
}
void drainTouches() {  // caller holds g_mu
    unsigned t = g_touchTail.load(std::memory_order_relaxed);
    const unsigned h = g_touchHead.load(std::memory_order_acquire);
    for (; t != h; t++) { const TouchEv& e = g_touchQ[t & (kTouchCap - 1)]; g_game.touch(e.x, e.y, e.action); }
    g_touchTail.store(t, std::memory_order_release);
}
// Perf probe for the owner's device report (OWNER 25): time spent waiting for / holding g_mu and in update/fx/render, logged every 2 s
// to logcat tag NeonPerf (adb logcat -s NeonPerf).
struct PerfAcc { double wait = 0, hold = 0, upd = 0, ren = 0, maxHold = 0, maxDt = 0, flu = 0, bld = 0, verts = 0, draws = 0, over = 0, clr = 0, f0 = 0, f1 = 0, f2 = 0; int n = 0, j20 = 0, j27 = 0; };  // j20/j27: frames that took >20ms / >27ms (a dropped or late vsync)
PerfAcc g_perf;
float g_perfShown[19] = {};  // fps, lockWait, hold, update, render, maxHold, frames (on-screen perf overlay)
double g_perfClock = 0;
// A run started from Kotlin (story / daily / challenge / resume / endless) before the GL surface exists must survive nativeInit,
// which used to call g_game.start() unconditionally and turned every story level into an endless wave run. NativeGameView's init
// block clears the flag (nativeNewRun) for each new view; every start path sets it; nativeInit only starts an endless run when none was started.
bool g_runStarted = false;
std::mutex g_mu;  // game state is touched by the GL thread and (stats/upgrade calls) the UI thread
std::chrono::steady_clock::time_point g_last;

// Reads one named file of the APK assets folder (textures and sound effects share it).
bool readAsset(const std::string& name, std::vector<uint8_t>& bytes) {
    if (!g_assets) return false;
    AAsset* a = AAssetManager_open(g_assets, name.c_str(), AASSET_MODE_BUFFER);
    if (!a) return false;
    const off_t len = AAsset_getLength(a);
    bytes.resize(static_cast<size_t>(len));
    const int got = len > 0 ? AAsset_read(a, bytes.data(), static_cast<size_t>(len)) : 0;
    AAsset_close(a);
    return got == len;
}
}  // namespace

// Platform layer for neon::TextureManager: named assets are read from the APK's assets folder.
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetAssetManager(JNIEnv* env, jobject, jobject mgr) {
    std::lock_guard<std::mutex> lock(g_mu);
    static jobject s_ref = nullptr;
    if (s_ref) env->DeleteGlobalRef(s_ref);
    s_ref = env->NewGlobalRef(mgr);
    g_assets = AAssetManager_fromJava(env, s_ref);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeInit(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_renderer.textures().setAssetLoader(readAsset);
    g_mixer.setMusicSource(&g_music);
    if (!g_sfxLoaded && g_assets) {  // decode assets/sfx once; the bank outlives GL context loss (E3b)
        const int n = neon::audio::loadSfxBank(readAsset, g_mixer);
        g_mixer.applyFallbacks();
        g_sfxLoaded = n > 0;
        __android_log_print(ANDROID_LOG_INFO, TAG, "sfx bank: %d sounds", n);
    }
    if (!g_renderer.init()) __android_log_print(ANDROID_LOG_ERROR, TAG, "renderer init failed");
    if (!g_runStarted) { g_game.start(); g_runStarted = true; }
    g_fx.reset(g_game);
    g_step.reset();
    g_last = std::chrono::steady_clock::now();
    if (!g_engine.running()) {
        if (!g_engine.start()) __android_log_print(ANDROID_LOG_WARN, TAG, "audio engine unavailable, running silent");
    } else {
        g_engine.resume();  // the stream is kept between games but may have been paused with the previous view
    }
    __android_log_print(ANDROID_LOG_INFO, TAG, "Native game core ready");
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeResize(JNIEnv*, jobject, jint w, jint h, jfloat density) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.resize(w, h, density);
    glViewport(0, 0, w, h);  // real pixels (the game itself works in dp)
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeTouch(JNIEnv*, jobject, jfloat x, jfloat y, jint action) {
    pushTouch(x, y, action);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetUiScale(JNIEnv*, jobject, jfloat k) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.setUiScale(k);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetControls(JNIEnv*, jobject, jint mode, jboolean right, jfloat sens) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.setControls(mode, right == JNI_TRUE, sens);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetFire(JNIEnv*, jobject, jint mode, jboolean held) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.fireMode = mode < 0 ? 0 : mode > 2 ? 2 : mode; g_game.manualFireHeld = held == JNI_TRUE;
}

// Called with g_mu held (end of every frame and after state-changing calls): copies the stats the UI polls.
static void publishStats() {
    int ecLeft = -1, ecTotal = 0; g_game.enemyCounter(ecLeft, ecTotal);
    const float v[20] = {(float)g_game.level, g_game.xp, g_game.xpNext, (float)g_game.wave, g_game.playerHp, g_game.playerMaxHp,
                         g_game.levelUpPending ? 1.0f : 0.0f, g_game.gameOver ? 1.0f : 0.0f, (float)g_game.kills,
                         (float)g_game.storyLevel, g_game.storyWon ? 1.0f : 0.0f, (float)g_game.storyStars, g_game.endlessVictory ? 1.0f : 0.0f,
                         (float)ecLeft, (float)ecTotal,  // [13] enemies left (-1 hidden), [14] wave total
                         g_game.combo.n >= 3 ? (float)g_game.combo.n : 0.0f, g_game.combo.t / neon::Game::Combo::kMax,  // [15] combo (0 = hidden), [16] time left 0..1
                         (float)g_game.combo.popSeq, (float)g_game.combo.popN, (float)g_game.combo.popBonus};  // [17..19] milestone pop-up
    std::lock_guard<std::mutex> l(g_snapMu);
    std::copy(v, v + 20, g_statsSnap);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRender(JNIEnv*, jobject) {
    const auto t0 = std::chrono::steady_clock::now();
    g_renderer.clearFrame();  // may block ~a vsync waiting for the next buffer: do it BEFORE taking g_mu so the UI thread (stats, touches, menus) is never stalled behind it
    g_renderer.perfClearMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    const auto t0b = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(g_mu);
    const auto now = std::chrono::steady_clock::now();
    const float dt = std::chrono::duration<float>(now - g_last).count();
    g_last = now;
    if (dt > 0.25f) g_touchTail.store(g_touchHead.load(std::memory_order_acquire), std::memory_order_release);  // render was paused (menu/overlay): drop stale touches
    else drainTouches();
    // juice.js hit-stop (main.js `_hitStopUntil`): the simulation freezes for a moment after a hit / elite kill / boss kill while
    // effects and rendering keep running; the freeze is counted down in real time and the fixed-step accumulator is not fed meanwhile.
    if (g_fx.hitStop > 0) g_fx.hitStop = std::max(0.0f, g_fx.hitStop - dt);
    else g_step.frame(dt, [](float d) { g_game.interpCapture(); g_game.update(d); }, false);  // a >0.1s stall (e.g. back from background) resets inside frame()
    const auto t1 = std::chrono::steady_clock::now();
    // Sounds read the events after update() and BEFORE Fx::update(), which clears them.
    { neon::audio::AudioBridge::Listener ls{g_game.playerX, g_game.playerY, g_game.height > 0 ? (float)g_game.width / g_game.height : 1.0f, 1.0f};  // world: the screen height spans 2 units
      g_bridge.consume(g_game.events, std::chrono::duration<double, std::milli>(now.time_since_epoch()).count(), &ls); }
    g_fx.particleCap = kParticleCap;
    g_fx.starFraction = kStarFraction;
    g_fx.update(dt, g_game);
    const auto t2 = std::chrono::steady_clock::now();
    // render interpolation (main.js _interpOn): positions blend between the last two fixed steps; off at fps cap 30
    const bool interp = !g_game.gameOver;
    if (interp) g_game.interpApply((float)g_step.alpha(), 140.0f);
    g_renderer.render(g_game, g_fx);
    if (interp) g_game.interpRestore();
    {
        using ms = std::chrono::duration<double, std::milli>;
        const auto t3 = std::chrono::steady_clock::now();
        const double hold = ms(t3 - now).count();
        g_perf.wait += ms(now - t0b).count(); g_perf.hold += hold; g_perf.upd += ms(t1 - now).count(); g_perf.ren += ms(t3 - t2).count();
        g_perf.maxHold = std::max(g_perf.maxHold, hold); g_perf.n++;
        g_perf.flu += g_renderer.perfFlushMs; g_perf.bld += g_renderer.perfBuildMs; g_perf.verts += g_renderer.perfVerts; g_perf.draws += g_renderer.perfDraws; g_perf.over += g_renderer.perfOver; g_perf.clr += g_renderer.perfClearMs; g_perf.f0 += g_renderer.perfF[0]; g_perf.f1 += g_renderer.perfF[1]; g_perf.f2 += g_renderer.perfF[2];
        if (dt < 0.25f) { g_perf.maxDt = std::max(g_perf.maxDt, (double)dt * 1000); if (dt > 0.020f) g_perf.j20++; if (dt > 0.027f) g_perf.j27++; }
        g_perfClock += dt;
        if (g_perfClock >= 2.0 && g_perf.n > 0) {
            const double n = g_perf.n;
            { std::lock_guard<std::mutex> ps(g_snapMu); g_perfShown[0] = (float)(n / g_perfClock); g_perfShown[1] = (float)(g_perf.wait / n); g_perfShown[2] = (float)(g_perf.hold / n); g_perfShown[3] = (float)(g_perf.upd / n); g_perfShown[4] = (float)(g_perf.ren / n); g_perfShown[5] = (float)g_perf.maxHold; g_perfShown[6] = (float)n; g_perfShown[7] = (float)g_perf.j20; g_perfShown[8] = (float)g_perf.j27; g_perfShown[9] = (float)g_perf.maxDt; g_perfShown[10] = (float)g_perf.flu / n; g_perfShown[11] = (float)g_perf.bld / n; g_perfShown[12] = (float)g_perf.verts / n; g_perfShown[13] = (float)g_perf.draws / n; g_perfShown[14] = (float)g_perf.over / n; g_perfShown[15] = (float)g_perf.clr / n; g_perfShown[16] = (float)g_perf.f0 / n; g_perfShown[17] = (float)g_perf.f1 / n; g_perfShown[18] = (float)g_perf.f2 / n; }
            __android_log_print(ANDROID_LOG_INFO, "NeonPerf", "frames=%d lockWait=%.2fms hold=%.2fms (update+events=%.2f render=%.2f) maxHold=%.2fms",
                                g_perf.n, g_perf.wait / n, g_perf.hold / n, g_perf.upd / n, g_perf.ren / n, g_perf.maxHold);
            g_perf = PerfAcc(); g_perfClock = 0;
        }
    }
    publishStats();
}

// [level, xp, xpNext, wave, hp, maxHp, levelUpPending, gameOver, kills, storyLevel, storyWon, storyStars, endlessVictory]
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeStats(JNIEnv* env, jobject) {
    // Fresh read when the game lock is free (also covers paused/menu states where render is not running);
    // while a frame holds it, return the copy published at the end of the previous frame instead of blocking the UI thread.
    if (g_mu.try_lock()) { publishStats(); g_mu.unlock(); }
    float v[20];
    {
        std::lock_guard<std::mutex> lock(g_snapMu);
        std::copy(g_statsSnap, g_statsSnap + 20, v);
    }
    jfloatArray out = env->NewFloatArray(20);
    env->SetFloatArrayRegion(out, 0, 20, v);
    return out;
}

// Lifetime-achievement counters of the current run (plan D8): [bossKills, nukes, noDamageWaves, weaponsUsedMask, bestLevel, weaponKills x12]
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRunStats(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    float v[5 + neon::kWeaponCount] = {(float)g_game.run.bossKills, (float)g_game.run.nukes, (float)g_game.run.noDamageWaves,
                                       (float)g_game.run.weaponsUsed, (float)g_game.level};
    for (int i = 0; i < neon::kWeaponCount; i++) v[5 + i] = (float)g_game.run.weaponKills[i];
    jfloatArray out = env->NewFloatArray(5 + neon::kWeaponCount);
    env->SetFloatArrayRegion(out, 0, 5 + neon::kWeaponCount, v);
    return out;
}

// ---- Daily challenges (plan D8): generator + engine -------------------------------------------------------------
// nativeChallengeGenerate(seed, lastValues "k=v;k=v") -> challenge lines (Challenges.h dump format) then "LAST|k=v;..." (updated lastValues)
extern "C" JNIEXPORT jstring JNICALL Java_com_oussama_neonrift_NativePlatform_nativeChallengeGenerate(JNIEnv* env, jclass, jlong seed, jstring lastJ) {
    std::map<std::string, double> last;
    const char* lc = env->GetStringUTFChars(lastJ, nullptr);
    { std::string s(lc); size_t a = 0; while (a < s.size()) { size_t b = s.find(';', a); if (b == std::string::npos) b = s.size(); const std::string kv = s.substr(a, b - a); const size_t e = kv.find('='); if (e != std::string::npos) last[kv.substr(0, e)] = std::atof(kv.c_str() + e + 1); a = b + 1; } }
    env->ReleaseStringUTFChars(lastJ, lc);
    std::string out;
    for (const auto& c : neon::generateDailyChallenges((int64_t)seed, last)) out += neon::dumpChallenge(c) + "\n";
    out += "LAST|";
    for (const auto& kv : last) out += kv.first + "=" + std::to_string((int)kv.second) + ";";
    return env->NewStringUTF(out.c_str());
}

// Starts one generated challenge (a dump line). Returns false when the line cannot be parsed.
extern "C" JNIEXPORT jboolean JNICALL Java_com_oussama_neonrift_NativePlatform_nativeStartChallenge(JNIEnv* env, jclass, jstring lineJ, jint seed) {
    const char* lc = env->GetStringUTFChars(lineJ, nullptr);
    const std::string line(lc);
    env->ReleaseStringUTFChars(lineJ, lc);
    neon::Challenge c;
    if (!neon::parseChallenge(line, c)) return JNI_FALSE;
    std::lock_guard<std::mutex> lock(g_mu);
    g_runStarted = true;
    g_game.startChallenge(c, (unsigned)seed);
    g_fx.reset(g_game);
    g_step.reset();
    return JNI_TRUE;
}

// [active, done, failed, timeSurvived, kills, bossKills, roundsCompleted, shardsEarned, noDamageRounds, goal0 progress, goal1 progress]
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativePlatform_nativeChallengeState(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> lock(g_mu);
    const auto& r = g_game.chal;
    float v[11] = {r.active ? 1.f : 0.f, r.done ? 1.f : 0.f, r.failed ? 1.f : 0.f, r.timeSurvived, (float)r.kills, (float)r.bossKills, (float)r.roundsCompleted,
                   r.shardsEarned, (float)r.noDamageRounds, 0, 0};
    for (size_t i = 0; i < 2 && i < r.c.goals.size(); i++) v[9 + i] = (float)g_game.challengeProgress(r.c.goals[i]);
    jfloatArray out = env->NewFloatArray(11);
    env->SetFloatArrayRegion(out, 0, 11, v);
    return out;
}

// meta.js permanent upgrades: levels in MetaData.kt order (vitality .. armor); run shards earned so far (native economy)
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativePlatform_nativeSetMeta(JNIEnv* env, jclass, jintArray levels) {
    std::lock_guard<std::mutex> lock(g_mu);
    const jsize n = env->GetArrayLength(levels);
    std::vector<jint> v((size_t)n);
    env->GetIntArrayRegion(levels, 0, n, v.data());
    g_game.setMeta(v.data(), (int)n);
}
extern "C" JNIEXPORT jfloat JNICALL Java_com_oussama_neonrift_NativePlatform_nativeRunShards(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(g_mu);
    return g_game.shards;
}

// Revive after death (extra life / rewarded ad). Returns false when the run cannot be revived (won, or no-damage challenge breach).
extern "C" JNIEXPORT jboolean JNICALL Java_com_oussama_neonrift_NativePlatform_nativeRevive(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(g_mu);
    return g_game.revive() ? JNI_TRUE : JNI_FALSE;
}

// Endless run snapshot (save.js saveGame/loadGame). nativeRunSave returns "" when the run is not saveable; the seq grows at every wave start.
extern "C" JNIEXPORT jint JNICALL Java_com_oussama_neonrift_NativePlatform_nativeRunSaveSeq(JNIEnv*, jclass) {
    std::lock_guard<std::mutex> lock(g_mu);
    return g_game.saveable() ? g_game.runSaveSeq : -1;
}
extern "C" JNIEXPORT jstring JNICALL Java_com_oussama_neonrift_NativePlatform_nativeRunSave(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> lock(g_mu);
    return env->NewStringUTF(g_game.saveable() ? g_game.saveRun().c_str() : "");
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_oussama_neonrift_NativePlatform_nativeRunLoad(JNIEnv* env, jclass, jstring text) {
    std::lock_guard<std::mutex> lock(g_mu);
    const char* c = env->GetStringUTFChars(text, nullptr);
    const bool ok = g_game.loadRun(c);
    if (ok) g_runStarted = true;  // a failed load leaves the endless start to nativeInit
    env->ReleaseStringUTFChars(text, c);
    if (ok) { g_fx.reset(g_game); g_step.reset(); }
    return ok ? JNI_TRUE : JNI_FALSE;
}

// Meteor-shower banner flag (plan request 24): returns true once, then clears hazAlertPending
extern "C" JNIEXPORT jboolean JNICALL Java_com_oussama_neonrift_NativeGameView_nativeHazAlert(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const bool v = g_game.hazAlertPending;
    g_game.hazAlertPending = false;
    return v ? JNI_TRUE : JNI_FALSE;
}

// Boss HUD bar (plan request 25): [active, hp, maxHp, phase]
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeBoss(JNIEnv* env, jobject) {
    static float v[5] = {0, 0, 0, 0, 0};  // OWNER 25: poll never blocks the UI thread on the frame lock; busy -> last value
    std::unique_lock<std::mutex> lock(g_mu, std::try_to_lock);
    if (lock.owns_lock()) {
        v[0] = g_game.boss.active ? 1.0f : 0.0f; v[1] = g_game.boss.hp; v[2] = g_game.boss.maxHp; v[3] = (float)g_game.boss.phase;
        v[4] = g_game.boss.story ? -1.0f - g_game.boss.id : (float)g_game.boss.id;  // [4]: endless boss index, or -1 - chapter boss index
    }
    jfloatArray out = env->NewFloatArray(5);
    env->SetFloatArrayRegion(out, 0, 5, v);
    return out;
}

// extras.js banner: (sequence << 8) | ExtraEventId; 0 = none yet
extern "C" JNIEXPORT jint JNICALL Java_com_oussama_neonrift_NativeGameView_nativeExtraBanner(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    return g_game.extraBannerId < 0 ? 0 : (g_game.extraBannerSeq << 8) | g_game.extraBannerId;
}

extern "C" JNIEXPORT jint JNICALL Java_com_oussama_neonrift_NativeGameView_nativeEventsCleared(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    return g_game.eventsCleared;
}

// runSummary.js: [seconds played, bosses killed, top weapon (kWeapons index or -1), its kills, events cleared]
extern "C" JNIEXPORT jintArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRunSummary(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    int best = -1, bk = 0;
    for (int i = 0; i < neon::kWeaponCount; i++) if (g_game.run.weaponKills[i] > bk) { bk = g_game.run.weaponKills[i]; best = i; }
    const jint v[5] = {(jint)g_game.runTime, g_game.run.bossKills, best, bk, g_game.eventsCleared};
    jintArray out = env->NewIntArray(5);
    env->SetIntArrayRegion(out, 0, 5, v);
    return out;
}

// companions.js: the equipped companion (kCompanions index) or -1 for none.
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetCompanion(JNIEnv*, jobject, jint idx) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.companionOn = idx >= 0 && idx < neon::kCompanionCount;
    if (g_game.companionOn) g_game.companionIndex = idx;
}

// hud.js updateCompanionHud: [companion index or -1, hp 0..1 (0 while it is dead)]
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeCompanionHud(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const jfloat v[2] = {g_game.companionOn ? (float)g_game.companionIndex : -1.0f,
                         (g_game.companionOn && g_game.compMaxHp > 0 && g_game.compDeadT <= 0) ? std::clamp(g_game.compHp / g_game.compMaxHp, 0.0f, 1.0f) : 0.0f};
    jfloatArray out = env->NewFloatArray(2);
    env->SetFloatArrayRegion(out, 0, 2, v);
    return out;
}

// storyApplyWeaponToPlayer: playerWeaponEquip(kWeapons index) right after startStory.
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeEquipWeapon(JNIEnv*, jobject, jint idx) {
    std::lock_guard<std::mutex> lock(g_mu);
    if (idx >= 0 && idx < 12) g_game.equipWeapon(idx);
}

// weaponSelect.js: [forced(1 = no skip), w0, w1, w2] kWeapons indices while the choice is open, else empty.
extern "C" JNIEXPORT jintArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeWeaponOffer(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const int n = g_game.weaponPending ? g_game.weaponChoiceCount : 0;
    jintArray out = env->NewIntArray(n > 0 ? n + 1 : 0);
    if (n > 0) {
        jint v[4] = {g_game.weaponForced() ? 1 : 0, 0, 0, 0};
        for (int i = 0; i < n; i++) v[i + 1] = g_game.weaponChoices[i];
        env->SetIntArrayRegion(out, 0, n + 1, v);
    }
    return out;
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeWeaponPick(JNIEnv*, jobject, jint slot) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.pickWeapon(slot);
}

// [secondary kWeapons index or -1, active(1) / pistol(0), charges, max charges, exhausted]
extern "C" JNIEXPORT jintArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeWeaponState(JNIEnv* env, jobject) {
    static jint v[5] = {-1, 0, 0, 0, 0};  // OWNER 25: try_lock, stale value when busy
    std::unique_lock<std::mutex> lock(g_mu, std::try_to_lock);
    if (lock.owns_lock()) {
        const int w = g_game.secondaryWeapon();
        v[0] = w; v[1] = g_game.secondaryActive() ? 1 : 0; v[2] = g_game.secondaryChargeCount(); v[3] = w >= 0 ? g_game.maxCharges(w) : 0; v[4] = g_game.secondaryExhausted() ? 1 : 0;
    }
    jintArray out = env->NewIntArray(5);
    env->SetIntArrayRegion(out, 0, 5, v);
    return out;
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSwitchWeapon(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    return g_game.switchWeapon() ? JNI_TRUE : JNI_FALSE;
}

// hud.js updatePowersHud: seconds left of the temporary upgrades [pierce, lifesteal, explosive, homing, regen, xpBoost] (0 = inactive)
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativePowers(JNIEnv* env, jobject) {
    using namespace neon;
    static float v[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};  // OWNER 25: try_lock, stale value when the frame holds the lock
    std::unique_lock<std::mutex> lock(g_mu, std::try_to_lock);
    const int ids[6] = {UP_PIERCE, UP_LIFESTEAL, UP_EXPLOSIVE, UP_HOMING, UP_REGEN, UP_XPBOOST};
    if (lock.owns_lock()) {
    for (int i = 0; i < 6; i++) v[i] = (g_game.tempTimer[ids[i]] > 0 && g_game.upLevel[ids[i]] > 0) ? g_game.tempTimer[ids[i]] : 0.0f;
    v[6] = g_game.tOverdrive > 0 ? g_game.tOverdrive : 0.0f;  // extras.js xFxHud chips (dur 10 s each)
    v[7] = g_game.tShield > 0 ? g_game.tShield : 0.0f;
    v[8] = g_game.tMagnet > 0 ? g_game.tMagnet : 0.0f;
    }
    jfloatArray out = env->NewFloatArray(9);
    env->SetFloatArrayRegion(out, 0, 9, v);
    return out;
}

// enemyPointer.js: nearest living enemy as [found, distanceWorld, screenAngle]; Kotlin converts to dp and keeps the idle timer.
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeNearestEnemy(JNIEnv* env, jobject) {
    static float v[3] = {0, 0, 0};  // OWNER 25: try_lock, stale value when busy
    std::unique_lock<std::mutex> lock(g_mu, std::try_to_lock);
    if (!lock.owns_lock()) { jfloatArray o = env->NewFloatArray(3); env->SetFloatArrayRegion(o, 0, 3, v); return o; }
    v[0] = v[1] = v[2] = 0;
    float best = 1e18f;
    for (const neon::Enemy& e : g_game.enemies) {
        if (e.hp <= 0) continue;
        const float dx = e.x - g_game.playerX, dy = e.y - g_game.playerY, dd = dx * dx + dy * dy;
        if (dd < best) { best = dd; v[0] = 1; v[1] = std::sqrt(dd); v[2] = std::atan2(-dy, dx); }
    }
    jfloatArray out = env->NewFloatArray(3);
    env->SetFloatArrayRegion(out, 0, 3, v);
    return out;
}

// hudRim.js yieldTick: screen points (dp) the HUD must not cover: [x, y, radius, ...] for the player (centre), up to 90 enemies and 60 hostile bullets
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeYieldPoints(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    std::vector<float> v;
    const float W = (float)g_game.width, H = (float)g_game.height, cx = W / 2, cy = H / 2, k = H * .5f;
    v.insert(v.end(), {cx, cy, 34.0f});
    int n = 0;
    for (const neon::Enemy& e : g_game.enemies) {
        if (e.hp <= 0) continue;
        const float x = cx + (e.x - g_game.playerX) * k, y = cy - (e.y - g_game.playerY) * k;
        if (x < -40 || x > W + 40 || y < -40 || y > H + 40) continue;
        v.insert(v.end(), {x, y, e.r + 4}); if (++n >= 90) break;
    }
    n = 0;
    for (const neon::Bullet& b : g_game.bullets) {
        if (!b.enemy) continue;
        const float x = cx + (b.x - g_game.playerX) * k, y = cy - (b.y - g_game.playerY) * k;
        if (x < -20 || x > W + 20 || y < -20 || y > H + 20) continue;
        v.insert(v.end(), {x, y, b.r + 6}); if (++n >= 60) break;
    }
    jfloatArray out = env->NewFloatArray((jsize)v.size());
    env->SetFloatArrayRegion(out, 0, (jsize)v.size(), v.data());
    return out;
}

// extras.js golden pointer: [shown, distance in world units, screen angle, seconds left]; hidden closer than 220 px
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeGolden(JNIEnv* env, jobject) {
    static float v[4] = {0, 0, 0, 0};  // OWNER 25: try_lock, stale value when busy
    std::unique_lock<std::mutex> lock(g_mu, std::try_to_lock);
    if (!lock.owns_lock()) { jfloatArray o = env->NewFloatArray(4); env->SetFloatArrayRegion(o, 0, 4, v); return o; }
    v[0] = v[1] = v[2] = v[3] = 0;
    for (const neon::Enemy& e : g_game.enemies) {
        if (!e.golden || e.hp <= 0) continue;
        const float dx = e.x - g_game.playerX, dy = e.y - g_game.playerY, d = std::sqrt(dx * dx + dy * dy);
        if (d * g_game.height * .5f >= 220 && !g_game.gameOver) { v[0] = 1; v[1] = d; v[2] = std::atan2(-dy, dx); v[3] = e.goldLife; }
        break;
    }
    jfloatArray out = env->NewFloatArray(4);
    env->SetFloatArrayRegion(out, 0, 4, v);
    return out;
}

// Player stats panel (plan request 25): damage, fireRate(/s), speed, magnet, multi, crit(0..1), critDmg(x), bulletSize,
// thorns, powerDuration, pierce, lifesteal, explosive, homing, regen, xpBonus levels, enemiesLeft
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativePlayerStats(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    using namespace neon;
    const float fi = g_game.fireInterval();
    const float v[17] = {g_game.damageMul(), fi > 0 ? 1.0f / fi : 0.0f, g_game.speedMul(), g_game.magnetRadius(),
                         (float)(g_game.multiShot() + 1), g_game.critChance(), g_game.critMul(), g_game.bulletSizeMul(),
                         (float)g_game.upLevel[UP_THORNS], (float)g_game.upLevel[UP_DURATION], (float)g_game.upLevel[UP_PIERCE],
                         (float)g_game.upLevel[UP_LIFESTEAL], (float)g_game.upLevel[UP_EXPLOSIVE], (float)g_game.upLevel[UP_HOMING],
                         (float)g_game.upLevel[UP_REGEN], (float)g_game.upLevel[UP_XPBOOST], (float)g_game.enemies.size()};
    jfloatArray out = env->NewFloatArray(17);
    env->SetFloatArrayRegion(out, 0, 17, v);
    return out;
}

// Triples of (upgradeId, currentLevel, rarity 0..3) for each offered card; empty when no level-up is pending.
extern "C" JNIEXPORT jintArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeChoices(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const int n = g_game.levelUpPending ? g_game.choiceCount : 0;
    jintArray out = env->NewIntArray(n * 3);
    for (int i = 0; i < n; i++) {
        const jint pair[3] = {g_game.choices[i], g_game.upLevel[g_game.choices[i]], g_game.choiceRarity[i]};
        env->SetIntArrayRegion(out, i * 3, 3, pair);
    }
    return out;
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativePick(JNIEnv*, jobject, jint slot) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.pickUpgrade(slot);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRestart(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.restart();
    g_fx.reset(g_game);
    g_step.reset();
}

// Sound-effect bits accumulated since the last call (see Fx::sfx); also reports whether a boss is alive.
extern "C" JNIEXPORT jint JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSfx(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const unsigned b = g_fx.sfx;
    g_fx.sfx = 0;
    return (jint)(b | (g_game.boss.active ? 256u : 0u));
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetAtlas(JNIEnv*, jobject, jint tex, jint cells) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_renderer.setAtlas((GLuint)tex, cells);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetBossAtlas(JNIEnv*, jobject, jint tex, jint cells, jint mask) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_renderer.setBossAtlas((GLuint)tex, cells, (unsigned)mask);  // 512 px boss art; mask = which of the 16 cells are filled
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetLitAtlas(JNIEnv*, jobject, jint tex, jint rows, jint quality) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_renderer.setLitAtlas((GLuint)tex, rows); g_renderer.setLitQuality(tex ? quality : 0);  // visual-25d: 0 = legacy art
}

// Draws the C++-generated sprites (game/art) over the atlas bitmap that Kotlin assembled (direct RGBA buffer, premultiplied).
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeArtOverlay(JNIEnv* env, jobject, jobject buf, jint cell, jint cells) {
    auto* p = static_cast<uint8_t*>(env->GetDirectBufferAddress(buf));
    if (p) art::renderAtlasCells(p, cell, cells, true);
}

// info.js seen-tracking: [enemy types, endless bosses, story bosses] bitmasks ever spawned (Kotlin ORs them into its saved set).
extern "C" JNIEXPORT jlongArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSeen(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const jlong v[3] = {(jlong)g_game.seenEnemies, (jlong)g_game.seenBosses, (jlong)g_game.seenStoryBosses};
    jlongArray out = env->NewLongArray(3);
    env->SetLongArrayRegion(out, 0, 3, v);
    return out;
}

// Info database: same C++-generated sprites as the in-game atlas, rendered into a Kotlin-owned bitmap buffer.
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_ArtSheet_nativeArtSheet(JNIEnv* env, jclass, jobject buf, jint cell, jint cells) {
    auto* p = static_cast<uint8_t*>(env->GetDirectBufferAddress(buf));
    if (p) art::renderAtlasCells(p, cell, cells, true);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetSkin(JNIEnv*, jobject, jint idx) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_renderer.setSkin(idx);
    g_game.setSkin(idx);  // stat bonus, special ability and pistol proc
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_oussama_neonrift_NativeGameView_nativeDash(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    return g_game.dash() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetDashAuto(JNIEnv*, jobject, jboolean on) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.dashAuto = on == JNI_TRUE;
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetSynergies(JNIEnv*, jobject, jboolean on) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.synergyOn = on == JNI_TRUE;  // docs/SYNERGY_PLAN.md: endless mode only (Game::synergyActive gates the rest)
}

// docs/SYNERGY_PLAN.md: active items per element tag (all zero while synergies are off / not in endless mode)
extern "C" JNIEXPORT jintArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSynergyCounts(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    jint v[neon::kSynTagCount] = {};
    if (g_game.synergyActive()) for (int i = 0; i < neon::kSynTagCount; i++) v[i] = g_game.synCount[i];
    jintArray out = env->NewIntArray(neon::kSynTagCount);
    env->SetIntArrayRegion(out, 0, neon::kSynTagCount, v);
    return out;
}

// bit mask of the named combos that were active at some point this run (docs/SYNERGY_PLAN.md S4)
extern "C" JNIEXPORT jint JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSynergyFound(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    return (jint)g_game.synFound;
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetShake(JNIEnv*, jobject, jfloat k) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_fx.shakeScale = k < 0 ? 0 : (k > 1 ? 1 : k);  // owner: screen-shake intensity setting (visual only)
}

// Seconds until the dash is ready again (0 = ready).
extern "C" JNIEXPORT jfloat JNICALL Java_com_oussama_neonrift_NativeGameView_nativeDashCooldown(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    return g_game.dashCd;
}

// Equip relics by index into kRelics (see Data.h). Call before or during a run; bonuses persist across restarts.
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetRelics(JNIEnv* env, jobject, jintArray ids) {
    std::lock_guard<std::mutex> lock(g_mu);
    const jsize n = env->GetArrayLength(ids);
    std::vector<jint> v(n > 0 ? n : 1);
    if (n > 0) env->GetIntArrayRegion(ids, 0, n, v.data());
    g_game.equipRelics(v.data(), (int)n);
}

extern "C" JNIEXPORT jint JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRerollState(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    return g_game.rerollState();
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_oussama_neonrift_NativeGameView_nativeReroll(JNIEnv*, jobject, jboolean adWatched) {
    std::lock_guard<std::mutex> lock(g_mu);
    return g_game.rerollLevelUp(adWatched);
}

// Shop relic levels (1..3) in RelicData.kt order.
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetRelicLevels(JNIEnv* env, jobject, jintArray levels) {
    std::lock_guard<std::mutex> lock(g_mu);
    const jsize n = env->GetArrayLength(levels);
    std::vector<jint> v(n > 0 ? n : 1);
    if (n > 0) env->GetIntArrayRegion(levels, 0, n, v.data());
    g_game.setRelicLevels(v.data(), (int)n);
}

// In-run relic choice: kRelics indices while the choice screen is pending, else empty.
extern "C" JNIEXPORT jintArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRelicChoices(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const int n = g_game.relicPending ? g_game.relicChoiceCount : 0;
    jintArray out = env->NewIntArray(n);
    if (n > 0) env->SetIntArrayRegion(out, 0, n, g_game.relicChoices);
    return out;
}

// Per offered relic: (kEvos index or -1, 1 when it evolves the current secondary weapon).
extern "C" JNIEXPORT jintArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRelicEvolutions(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const int n = g_game.relicPending ? g_game.relicChoiceCount : 0;
    jintArray out = env->NewIntArray(n * 2);
    for (int i = 0; i < n; i++) {
        const int r = g_game.relicChoices[i];
        const jint pair[2] = {neon::Game::relicEvolution(r), g_game.relicEvolvesCurrent(r) ? 1 : 0};
        env->SetIntArrayRegion(out, i * 2, 2, pair);
    }
    return out;
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativePickRelic(JNIEnv*, jobject, jint slot) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.pickRelic(slot);
}

// Relic picked up since the last call (kRelics index), or -1.
extern "C" JNIEXPORT jint JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRelicFound(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const int i = g_game.relicFound;
    g_game.relicFound = -1;
    return i;
}

// Shop weapon upgrade levels, 12 weapons x 3 in WeaponData.kt order.
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetWeaponUpgrades(JNIEnv* env, jobject, jintArray levels) {
    std::lock_guard<std::mutex> lock(g_mu);
    const jsize n = env->GetArrayLength(levels);
    std::vector<jint> v(n > 0 ? n : 1);
    if (n > 0) env->GetIntArrayRegion(levels, 0, n, v.data());
    g_game.setWeaponUpgrades(v.data(), (int)n);
}

// Start story level 1..200 (chapter = (level+9)/10). Restart then replays the same level; nativeStartEndless returns to endless.
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeStartStory(JNIEnv*, jobject, jint level, jint ng) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_runStarted = true;
    g_game.startStory(level, ng);
    g_fx.reset(g_game);
    g_step.reset();
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeNewRun(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_runStarted = false;
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeStartEndless(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_runStarted = true;
    g_game.start();
    g_fx.reset(g_game);
    g_step.reset();
}

// difficulty.js: 0 normal, 1 hard, 2 nightmare (the app passes SettingsStore "difficulty" before each endless start / restart).
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetDifficulty(JNIEnv*, jobject, jint level) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.setDifficulty(level);
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_oussama_neonrift_NativeGameView_nativeNuke(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    return g_game.nuke() ? JNI_TRUE : JNI_FALSE;
}

// [unlocked 0/1, ready 0..3, charge 0..100]
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeNukeState(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const float v[3] = {g_game.nukeUnlocked() ? 1.0f : 0.0f, (float)g_game.nukeReady, g_game.nukeCharge};
    jfloatArray out = env->NewFloatArray(3);
    env->SetFloatArrayRegion(out, 0, 3, v);
    return out;
}

// Daily challenge: pass e.g. the day number (yyyymmdd) as the seed; the same seed gives the same mutator.
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeStartDaily(JNIEnv*, jobject, jint seed) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_runStarted = true;
    g_game.startDaily((unsigned)seed);
    g_fx.reset(g_game);
    g_step.reset();
}

// Current random wave event index (-1 none) for the UI banner; names/subtitles come from the UI strings (we_<id>)
extern "C" JNIEXPORT jint JNICALL Java_com_oussama_neonrift_NativeGameView_nativeWaveEvent(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    return g_game.waveEvent;
}

// ---- audio control (track E engine; settings come from the UI) ----
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeAudioPause(JNIEnv*, jobject) { g_engine.pause(); }
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeAudioResume(JNIEnv*, jobject) { g_engine.resume(); }

// state.audioOn + sfx volume 0..1 (original default 0.9)
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeAudioSettings(JNIEnv*, jobject, jboolean on, jfloat sfxVolume) {
    g_mixer.setEnabled(on == JNI_TRUE);
    g_mixer.setSfxVolume(sfxVolume);
}

// ---- NativeAudio.kt (static JNI, same pattern as NativePlatform): GameAudio hands the game effects to the native mixer ----
// true only when the sound bank is loaded and the output stream is running; otherwise Kotlin keeps playing the effects itself.
extern "C" JNIEXPORT jboolean JNICALL Java_com_oussama_neonrift_NativeAudio_nativeActive(JNIEnv*, jclass) {
    return (g_sfxLoaded.load() && g_engine.running()) ? JNI_TRUE : JNI_FALSE;
}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeAudio_nativeSettings(JNIEnv*, jclass, jboolean on, jfloat sfxVolume) {
    g_mixer.setEnabled(on == JNI_TRUE);
    g_mixer.setSfxVolume(sfxVolume);
}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeAudio_nativeCategoryVolume(JNIEnv*, jclass, jint cat, jfloat v) { g_mixer.setCategoryVolume(cat, v); }
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeAudio_nativePause(JNIEnv*, jclass) { g_engine.pause(); }
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeAudio_nativeResume(JNIEnv*, jclass) { g_engine.resume(); }

// ---- E4 music: Kotlin names the track, the native player decodes it once (background thread) and cross-fades ----
namespace {
bool musicSlotFor(const std::string& n, neon::audio::MusicSlot& slot, std::string& file) {
    using neon::audio::MusicSlot;
    // music.js fileKey(): "<id>" (classic), "<id>_calm", "<id>_rhythm" with id = menu_a | game_a | boss_a | victory | defeat
    std::string b = n;
    for (const char* suf : {"_calm", "_rhythm"}) { const std::string s = suf; if (b.size() > s.size() && b.compare(b.size() - s.size(), s.size(), s) == 0) b.resize(b.size() - s.size()); }
    if (b == "menu_a") slot = MusicSlot::Menu; else if (b == "game_a") slot = MusicSlot::Game; else if (b == "boss_a") slot = MusicSlot::Boss;
    else if (b == "victory") slot = MusicSlot::Win; else if (b == "defeat") slot = MusicSlot::Lose;
    else return false;  // unknown name: the caller keeps its fallback
    file = "music/" + n + ".ogg";
    return true;
}
std::mutex g_musicMu;
std::string g_musicFile[(int)neon::audio::MusicSlot::Count];  // file each slot holds / is loading (the style can change it)
void musicEnsure(neon::audio::MusicSlot slot, const std::string& file) {
    {
        std::lock_guard<std::mutex> l(g_musicMu);
        if (g_musicFile[(int)slot] == file && (g_music.hasTrack(slot) || g_musicLoading[(int)slot].load())) return;
        g_musicFile[(int)slot] = file;  // new file (first request or a style change): load it, the old track stays until it is ready
        g_musicLoading[(int)slot] = true;
    }
    std::thread([slot, file] {
        std::vector<uint8_t> bytes;
        auto t = std::make_shared<neon::audio::PcmTrack>();
        if (readAsset(file, bytes) && neon::audio::decodeOggPcm16(bytes.data(), bytes.size(), *t)) {
            std::lock_guard<std::mutex> l(g_musicMu);
            if (g_musicFile[(int)slot] == file) g_music.setTrack(slot, t);  // a newer style request wins
            __android_log_print(ANDROID_LOG_INFO, TAG, "music %s: %d frames @ %d Hz", file.c_str(), t->frames(), t->sampleRate);
        } else {
            __android_log_print(ANDROID_LOG_WARN, TAG, "music %s: decode failed", file.c_str());
            std::lock_guard<std::mutex> l(g_musicMu);
            if (g_musicFile[(int)slot] == file) { g_musicLoading[(int)slot] = false; g_musicFile[(int)slot].clear(); }  // lets a later request retry
        }
    }).detach();
}
}  // namespace

// true when the native player took the track (engine running and a known name); false -> Kotlin plays it with MediaPlayer.
extern "C" JNIEXPORT jboolean JNICALL Java_com_oussama_neonrift_NativeAudio_nativeMusicPlay(JNIEnv* env, jclass, jstring name) {
    if (!name || !g_sfxLoaded.load() || !g_engine.running()) return JNI_FALSE;
    const char* c = env->GetStringUTFChars(name, nullptr);
    const std::string n = c ? c : "";
    if (c) env->ReleaseStringUTFChars(name, c);
    neon::audio::MusicSlot slot; std::string file;
    if (!musicSlotFor(n, slot, file)) return JNI_FALSE;
    musicEnsure(slot, file);
    g_music.play(slot);
    return JNI_TRUE;
}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeAudio_nativeMusicSettings(JNIEnv*, jclass, jboolean on, jfloat volume) {
    g_music.setEnabled(on == JNI_TRUE);
    g_music.setVolume(volume);
}
// UI sounds (click / menu_open / coin ...): by name through the same mixer path. The mixer ring has a single producer
// (the GL thread, which holds g_mu while it consumes events), so the UI thread takes g_mu too.
extern "C" JNIEXPORT jboolean JNICALL Java_com_oussama_neonrift_NativeAudio_nativePlaySfx(JNIEnv* env, jclass, jstring name) {
    if (!name || !g_sfxLoaded.load() || !g_engine.running()) return JNI_FALSE;
    const char* c = env->GetStringUTFChars(name, nullptr);
    const std::string n = c ? c : "";
    if (c) env->ReleaseStringUTFChars(name, c);
    int id = -1;
    for (int i = 1; i < (int)neon::audio::Sfx::Count; i++) if (n == neon::audio::kSfxCfg[i].name) { id = i; break; }
    if (id < 0) return JNI_FALSE;
    const double nowMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
    std::lock_guard<std::mutex> lock(g_mu);
    g_mixer.trigger((neon::audio::Sfx)id, nowMs);
    return JNI_TRUE;
}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeAudio_nativeMusicStop(JNIEnv*, jclass) { g_music.stop(); }

// Ads (AdsBridge): hold = true silences new sounds and pauses the stream; false resumes.
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeAudioHold(JNIEnv*, jobject, jboolean hold) {
    g_mixer.setHold(hold == JNI_TRUE);
    if (hold == JNI_TRUE) g_engine.pause(); else g_engine.resume();
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeAudio_nativeHold(JNIEnv*, jclass, jboolean hold) {
    g_mixer.setHold(hold == JNI_TRUE);
    if (hold == JNI_TRUE) g_engine.pause(); else g_engine.resume();
}

// ---- story save text (request 14): native line-based text from GameState.h; Kotlin stores it (StoryStateStore) ----
extern "C" JNIEXPORT jstring JNICALL Java_com_oussama_neonrift_NativePlatform_nativeStorySave(JNIEnv* env, jclass) {
    std::lock_guard<std::mutex> lock(g_mu);
    neon::storyCarryToState(g_game, g_story);  // the carried player rides in StoryPlayer
    return env->NewStringUTF(neon::saveStory(g_story).c_str());
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_oussama_neonrift_NativePlatform_nativeStoryLoad(JNIEnv* env, jclass, jstring text) {
    if (!text) return JNI_FALSE;
    const char* c = env->GetStringUTFChars(text, nullptr);
    if (!c) return JNI_FALSE;
    const std::string t(c);
    env->ReleaseStringUTFChars(text, c);
    std::lock_guard<std::mutex> lock(g_mu);
    const bool ok = neon::loadStory(t, g_story);
    if (ok) neon::storyCarryFromState(g_game, g_story);
    return ok ? JNI_TRUE : JNI_FALSE;
}

// On-screen perf overlay (no adb needed): [fps, lockWait ms, hold ms, update ms, render ms, maxHold ms, frames] of the last 2 s.

extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativePerf(JNIEnv* env, jobject) {
    float v[19];
    { std::lock_guard<std::mutex> l(g_snapMu); std::copy(g_perfShown, g_perfShown + 19, v); }
    jfloatArray out = env->NewFloatArray(19);
    env->SetFloatArrayRegion(out, 0, 19, v);
    return out;
}
