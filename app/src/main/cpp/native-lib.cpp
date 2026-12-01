#include <jni.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>

namespace {
constexpr const char* TAG = "NeonRiftNative";
int g_width = 1;
int g_height = 1;
float g_touch_x = 0.5f;
float g_touch_y = 0.5f;
bool g_touch_active = false;
}

extern "C" JNIEXPORT void JNICALL
Java_com_oussama_neonrift_NativeGameView_nativeInit(JNIEnv*, jobject) {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glClearColor(0.012f, 0.016f, 0.04f, 1.0f);
    __android_log_print(ANDROID_LOG_INFO, TAG, "OpenGL ES 3 native renderer initialized");
}

extern "C" JNIEXPORT void JNICALL
Java_com_oussama_neonrift_NativeGameView_nativeResize(JNIEnv*, jobject, jint width, jint height) {
    g_width = std::max(1, static_cast<int>(width));
    g_height = std::max(1, static_cast<int>(height));
    glViewport(0, 0, g_width, g_height);
}

extern "C" JNIEXPORT void JNICALL
Java_com_oussama_neonrift_NativeGameView_nativeTouch(JNIEnv*, jobject, jfloat x, jfloat y, jint action) {
    g_touch_x = std::clamp(static_cast<float>(x), 0.0f, 1.0f);
    g_touch_y = std::clamp(static_cast<float>(y), 0.0f, 1.0f);
    g_touch_active = action != 2 && action != 3;
}

extern "C" JNIEXPORT void JNICALL
Java_com_oussama_neonrift_NativeGameView_nativeRender(JNIEnv*, jobject) {
    glClear(GL_COLOR_BUFFER_BIT);

    // Temporary native-renderer smoke-test background.
    // The actual Neon Rift gameplay systems will be ported in subsequent stages.
    const float pulse = g_touch_active ? 0.10f : 0.0f;
    glClearColor(0.012f + pulse * g_touch_x,
                 0.016f + pulse * (1.0f - g_touch_y),
                 0.04f + pulse,
                 1.0f);
}
