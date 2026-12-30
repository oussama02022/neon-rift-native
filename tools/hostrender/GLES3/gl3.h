// Minimal real-valued GLES3 declarations for the host render harness (links against Mesa's libGLESv2).
#pragma once
#include <cstddef>
typedef unsigned int GLuint; typedef unsigned int GLenum; typedef int GLint; typedef int GLsizei; typedef float GLfloat;
typedef unsigned char GLboolean; typedef ptrdiff_t GLsizeiptr; typedef unsigned int GLbitfield;
#define GL_DEPTH_TEST 0x0B71
#define GL_CULL_FACE 0x0B44
#define GL_BLEND 0x0BE2
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_ARRAY_BUFFER 0x8892
#define GL_DYNAMIC_DRAW 0x88E8
#define GL_FLOAT 0x1406
#define GL_FALSE 0
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_TRIANGLES 4
#define GL_SRC_ALPHA 0x0302
#define GL_ONE 1
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE1 0x84C1
#define GL_RGBA 0x1908
#define GL_UNSIGNED_BYTE 0x1401
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_LINEAR 0x2601
#define GL_NEAREST 0x2600
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_CLAMP_TO_EDGE 0x812F
extern "C" {
void glDisable(GLenum); void glEnable(GLenum); void glClearColor(float, float, float, float); GLuint glCreateShader(GLenum);
void glShaderSource(GLuint, GLsizei, const char* const*, const GLint*); void glCompileShader(GLuint); void glGetShaderiv(GLuint, GLenum, GLint*);
void glGetShaderInfoLog(GLuint, GLsizei, GLsizei*, char*); void glDeleteShader(GLuint); GLuint glCreateProgram(); void glAttachShader(GLuint, GLuint);
void glLinkProgram(GLuint); void glGetProgramiv(GLuint, GLenum, GLint*); void glGenBuffers(GLsizei, GLuint*); void glBindBuffer(GLenum, GLuint);
void glBufferData(GLenum, GLsizeiptr, const void*, GLenum); GLint glGetUniformLocation(GLuint, const char*); void glUniform2f(GLint, float, float);
void glUniform1i(GLint, GLint); void glUniform1f(GLint, float); void glEnableVertexAttribArray(GLuint); void glDisableVertexAttribArray(GLuint);
#define GL_TEXTURE2 0x84C2
#define GL_LINEAR_MIPMAP_LINEAR 0x2703
void glUniform4f(GLint, float, float, float, float); void glGenerateMipmap(GLenum);
void glVertexAttribPointer(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*); void glDrawArrays(GLenum, GLint, GLsizei); void glClear(GLbitfield);
void glUseProgram(GLuint); void glViewport(int, int, int, int); void glBlendFunc(GLenum, GLenum); void glBindTexture(GLenum, GLuint); void glActiveTexture(GLenum);
void glGenTextures(GLsizei, GLuint*); void glDeleteTextures(GLsizei, const GLuint*); void glPixelStorei(GLenum, GLint); void glTexParameteri(GLenum, GLenum, GLint); void glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*);
void glReadPixels(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*); void glFinish();
}
