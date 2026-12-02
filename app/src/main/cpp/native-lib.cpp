// JNI bridge only. Game logic lives in game/Game.*, drawing in game/Renderer.*.
#include <GLES3/gl3.h>
#include <android/log.h>
#include <jni.h>

#include <chrono>
#include <mutex>

#include "game/Fx.h"
#include "game/Game.h"
#include "game/Renderer.h"
#include "game/Settings.h"

namespace {
constexpr const char* TAG = "NeonRiftNative";
neon::Game g_game;
neon::Renderer g_renderer;
neon::Fx g_fx;
neon::Settings g_settings;
bool g_settingsOpen = false;
std::mutex g_mu;  // game state is touched by the GL thread and (stats/upgrade calls) the UI thread
std::chrono::steady_clock::time_point g_last;
}  // namespace


extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeSettingsGLView_nativeOpenSettings(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_settingsOpen = true;
}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeSettingsGLView_nativeCloseSettings(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_settingsOpen = false;
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeInit(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    if (!g_renderer.init()) __android_log_print(ANDROID_LOG_ERROR, TAG, "renderer init failed");
    g_game.start();
    g_fx.reset(g_game);
    g_last = std::chrono::steady_clock::now();
    __android_log_print(ANDROID_LOG_INFO, TAG, "Native game core ready");
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetAtlas(JNIEnv*, jobject, jint tex) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_renderer.setAtlas((GLuint)tex);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeResize(JNIEnv*, jobject, jint w, jint h, jfloat density) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.resize(w, h, density);
    glViewport(0, 0, g_game.width, g_game.height);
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
    g_renderer.render(g_game, g_fx, g_settings, g_settingsOpen);
}

// [level, xp, xpNext, wave, hp, maxHp, levelUpPending, gameOver, kills]
extern "C" JNIEXPORT jfloatArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeStats(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const float v[9] = {(float)g_game.level, g_game.xp, g_game.xpNext, (float)g_game.wave, g_game.playerHp, g_game.playerMaxHp,
                        g_game.levelUpPending ? 1.0f : 0.0f, g_game.gameOver ? 1.0f : 0.0f, (float)g_game.kills};
    jfloatArray out = env->NewFloatArray(9);
    env->SetFloatArrayRegion(out, 0, 9, v);
    return out;
}

// Pairs of (upgradeId, currentLevel) for each offered card; empty when no level-up is pending.
extern "C" JNIEXPORT jintArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeChoices(JNIEnv* env, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const int n = g_game.levelUpPending ? g_game.choiceCount : 0;
    jintArray out = env->NewIntArray(n * 2);
    for (int i = 0; i < n; i++) {
        const jint pair[2] = {g_game.choices[i], g_game.upLevel[g_game.choices[i]]};
        env->SetIntArrayRegion(out, i * 2, 2, pair);
    }
    return out;
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativePick(JNIEnv*, jobject, jint slot) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.pickUpgrade(slot);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRestart(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_game.start();
    g_fx.reset(g_game);
}

// Sound-effect bits accumulated since the last call (see Fx::sfx); also reports whether a boss is alive.
extern "C" JNIEXPORT jint JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSfx(JNIEnv*, jobject) {
    std::lock_guard<std::mutex> lock(g_mu);
    const unsigned b = g_fx.sfx;
    g_fx.sfx = 0;
    return (jint)(b | (g_game.boss.active ? 256u : 0u));
}
