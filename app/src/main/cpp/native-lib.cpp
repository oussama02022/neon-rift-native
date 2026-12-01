// JNI bridge only. Game logic lives in game/Game.*, drawing in game/Renderer.*.
#include <GLES3/gl3.h>
#include <android/log.h>
#include <jni.h>

#include <chrono>

#include "game/Fx.h"
#include "game/Game.h"
#include "game/Renderer.h"

namespace {
constexpr const char* TAG = "NeonRiftNative";
neon::Game g_game;
neon::Renderer g_renderer;
neon::Fx g_fx;
std::chrono::steady_clock::time_point g_last;
}  // namespace

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeInit(JNIEnv*, jobject) {
    if (!g_renderer.init()) __android_log_print(ANDROID_LOG_ERROR, TAG, "renderer init failed");
    g_game.start();
    g_fx.reset(g_game);
    g_last = std::chrono::steady_clock::now();
    __android_log_print(ANDROID_LOG_INFO, TAG, "Native game core ready");
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeResize(JNIEnv*, jobject, jint w, jint h, jfloat density) {
    g_game.resize(w, h, density);
    glViewport(0, 0, g_game.width, g_game.height);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeTouch(JNIEnv*, jobject, jfloat x, jfloat y, jint action) {
    g_game.touch(x, y, action);
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRender(JNIEnv*, jobject) {
    const auto now = std::chrono::steady_clock::now();
    const float dt = std::chrono::duration<float>(now - g_last).count();
    g_last = now;
    g_game.update(dt);
    g_fx.update(dt, g_game);
    g_renderer.render(g_game, g_fx);
}
