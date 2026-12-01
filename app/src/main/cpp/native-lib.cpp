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
GLuint g_program = 0;
GLuint g_vertex_buffer = 0;
GLint g_offset_location = -1;
GLint g_color_location = -1;

const char* kVertexShader = R"(#version 300 es
layout(location = 0) in vec2 aPosition;
uniform vec2 uOffset;
void main() {
    gl_Position = vec4(aPosition + uOffset, 0.0, 1.0);
})";

const char* kFragmentShader = R"(#version 300 es
precision mediump float;
uniform vec4 uColor;
out vec4 outColor;
void main() {
    outColor = uColor;
})";

GLuint compileShader(GLenum type, const char* source) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled != GL_TRUE) {
        GLint length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        char log[1024] = {};
        glGetShaderInfoLog(shader, std::min(length, 1023), nullptr, log);
        __android_log_print(ANDROID_LOG_ERROR, TAG, "Shader compile failed: %s", log);
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

void createRendererResources() {
    const GLuint vertex = compileShader(GL_VERTEX_SHADER, kVertexShader);
    const GLuint fragment = compileShader(GL_FRAGMENT_SHADER, kFragmentShader);
    if (!vertex || !fragment) {
        if (vertex) glDeleteShader(vertex);
        if (fragment) glDeleteShader(fragment);
        return;
    }

    g_program = glCreateProgram();
    glAttachShader(g_program, vertex);
    glAttachShader(g_program, fragment);
    glLinkProgram(g_program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    GLint linked = GL_FALSE;
    glGetProgramiv(g_program, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        GLint length = 0;
        glGetProgramiv(g_program, GL_INFO_LOG_LENGTH, &length);
        char log[1024] = {};
        glGetProgramInfoLog(g_program, std::min(length, 1023), nullptr, log);
        __android_log_print(ANDROID_LOG_ERROR, TAG, "Program link failed: %s", log);
        glDeleteProgram(g_program);
        g_program = 0;
        return;
    }

    // A simple pointer-shaped marker used only to validate native geometry,
    // shader compilation, touch coordinates, and the GLES3 draw path.
    constexpr GLfloat vertices[] = {
         0.00f,  0.10f,
        -0.075f, -0.075f,
         0.075f, -0.075f
    };
    glGenBuffers(1, &g_vertex_buffer);
    glBindBuffer(GL_ARRAY_BUFFER, g_vertex_buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    g_offset_location = glGetUniformLocation(g_program, "uOffset");
    g_color_location = glGetUniformLocation(g_program, "uColor");
}
}

extern "C" JNIEXPORT void JNICALL
Java_com_oussama_neonrift_NativeGameView_nativeInit(JNIEnv*, jobject) {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glClearColor(0.012f, 0.016f, 0.04f, 1.0f);
    createRendererResources();
    __android_log_print(ANDROID_LOG_INFO, TAG, "OpenGL ES 3 renderer initialized");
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
    g_touch_active = action == 0 || action == 1;
}

extern "C" JNIEXPORT void JNICALL
Java_com_oussama_neonrift_NativeGameView_nativeRender(JNIEnv*, jobject) {
    glClear(GL_COLOR_BUFFER_BIT);
    if (!g_program || !g_vertex_buffer) return;

    const float aspect = static_cast<float>(g_width) / static_cast<float>(g_height);
    float x = g_touch_x * 2.0f - 1.0f;
    float y = 1.0f - g_touch_y * 2.0f;
    // Keep the marker visually circular on non-square screens.
    x /= std::max(0.5f, aspect);

    glUseProgram(g_program);
    glUniform2f(g_offset_location, x, y);
    const float intensity = g_touch_active ? 1.0f : 0.72f;
    glUniform4f(g_color_location, 0.08f, 0.88f, 1.0f, intensity);

    glBindBuffer(GL_ARRAY_BUFFER, g_vertex_buffer);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(GLfloat), nullptr);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisableVertexAttribArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glUseProgram(0);
}
