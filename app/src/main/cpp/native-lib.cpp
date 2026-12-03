// JNI bridge only. Game logic lives in game/Game.*, drawing in game/Renderer.*.
#include <GLES3/gl3.h>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <android/log.h>
#include <jni.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <vector>

#include "game/Fx.h"
#include "game/Game.h"
#include "game/Renderer.h"

namespace {
constexpr const char* TAG = "NeonRiftNative";
neon::Game g_game;
neon::Renderer g_renderer;
neon::Fx g_fx;
std::mutex g_mu;  // game state is touched by the GL thread and (stats/upgrade calls) the UI thread
std::chrono::steady_clock::time_point g_last;

// AssetManager handed over by Kotlin (NativePlatform.setAssetManager); read on the GL thread by the texture loader.
std::atomic<AAssetManager*> g_assets{nullptr};
jobject g_assetsRef = nullptr;  // global ref keeps the Java AssetManager (and so g_assets) alive

// TextureManager::AssetLoader: reads assets/<name> fully into `bytes`.
bool loadAsset(const std::string& name, std::vector<uint8_t>& bytes) {
    AAssetManager* am = g_assets.load();
    if (!am) return false;
    AAsset* a = AAssetManager_open(am, name.c_str(), AASSET_MODE_BUFFER);
    if (!a) return false;
    const off_t len = AAsset_getLength(a);
    bytes.resize(static_cast<size_t>(len));
    off_t total = 0;
    while (total < len) {
        const int r = AAsset_read(a, bytes.data() + total, static_cast<size_t>(len - total));
        if (r <= 0) break;
        total += r;
    }
    AAsset_close(a);
    return total == len;
}
}  // namespace

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativePlatform_nativeSetAssetManager(JNIEnv* env, jclass, jobject mgr) {
    if (g_assetsRef) {
        g_assets.store(nullptr);
        env->DeleteGlobalRef(g_assetsRef);
        g_assetsRef = nullptr;
    }
    if (mgr) {
        g_assetsRef = env->NewGlobalRef(mgr);
        g_assets.store(AAssetManager_fromJava(env, g_assetsRef));
    }
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeInit(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_renderer.textures().setAssetLoader(loadAsset);
    if (!g_renderer.init()) __android_log_print(ANDROID_LOG_ERROR, TAG, "renderer init failed");
    g_game.start();
    g_fx.reset(g_game);
    g_last = std::chrono::steady_clock::now();
    __android_log_print(ANDROID_LOG_INFO, TAG, "Native game core ready");
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeResize(JNIEnv*, jobject, jint w, jint h, jfloat density) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.resize(w, h, density);
    glViewport(0, 0, w, h);  // real pixels (the game itself works in dp)
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeTouch(JNIEnv*, jobject, jfloat x, jfloat y, jint action) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.touch(x, y, action);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRender(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const auto now = std::chrono::steady_clock::now();
    const float dt = std::chrono::duration<float>(now - g_last).count();
    g_last = now;
    g_game.update(dt);
    g_fx.update(dt, g_game);
    g_renderer.render(g_game, g_fx);
}

// [level, xp, xpNext, wave, hp, maxHp, levelUpPending, gameOver, kills, storyLevel, storyWon, storyStars]
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeStats(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const float v[12] = {(float)g_game.level, g_game.xp, g_game.xpNext, (float)g_game.wave, g_game.playerHp, g_game.playerMaxHp,
                        g_game.levelUpPending ? 1.0f : 0.0f, g_game.gameOver ? 1.0f : 0.0f, (float)g_game.kills,
                         (float)g_game.storyLevel, g_game.storyWon ? 1.0f : 0.0f, (float)g_game.storyStars};
    jfloatArray out = env->NewFloatArray(12);
    env->SetFloatArrayRegion(out, 0, 12, v);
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

extern "C" JNIEXPORT jboolean JNICALL Java_com_oussama_neonrift_NativeGameView_nativeDash(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    return g_game.dash() ? JNI_TRUE : JNI_FALSE;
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

// Start story level 1..200 (chapter = (level+9)/10). Restart then replays the same level; nativeStartEndless returns to endless.
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeStartStory(JNIEnv*, jobject, jint level, jint ng) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.startStory(level, ng);
    g_fx.reset(g_game);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeStartEndless(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.start();
    g_fx.reset(g_game);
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
    g_game.startDaily((unsigned)seed);
    g_fx.reset(g_game);
}

// Current random wave event index (-1 none) for the UI banner; names/subtitles come from the UI strings (we_<id>)
extern "C" JNIEXPORT jint JNICALL Java_com_oussama_neonrift_NativeGameView_nativeWaveEvent(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    return g_game.waveEvent;
}
