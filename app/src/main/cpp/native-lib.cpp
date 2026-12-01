#include <jni.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <random>
#include <vector>

namespace {
constexpr const char* TAG = "NeonRiftNative";
constexpr float PI = 3.1415926535f;
int g_width = 1, g_height = 1;
float g_touch_x = 0.5f, g_touch_y = 0.5f;
bool g_touch_active = false;
GLuint g_program = 0, g_vertex_buffer = 0;
GLint g_offset_location = -1, g_color_location = -1, g_scale_location = -1;
std::chrono::steady_clock::time_point g_last_frame;
float g_player_x = 0.0f, g_player_y = 0.0f;
float g_player_hp = 100.0f, g_fire_timer = 0.0f, g_spawn_timer = 0.5f, g_hit_timer = 0.0f;
int g_score = 0;
struct Enemy { float x,y,hp,r,speed; };
struct Bullet { float x,y,vx,vy,life; };
std::vector<Enemy> g_enemies;
std::vector<Bullet> g_bullets;
std::mt19937 g_rng{std::random_device{}()};

const char* kVertexShader = R"(#version 300 es
layout(location=0) in vec2 aPosition;
uniform vec2 uOffset;
uniform vec2 uScale;
void main(){ gl_Position=vec4(aPosition*uScale+uOffset,0.0,1.0); })";
const char* kFragmentShader = R"(#version 300 es
precision mediump float;
uniform vec4 uColor;
out vec4 outColor;
void main(){ outColor=uColor; })";

GLuint compileShader(GLenum type,const char* src){
    GLuint sh=glCreateShader(type); glShaderSource(sh,1,&src,nullptr); glCompileShader(sh);
    GLint ok=0; glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);
    if(!ok){ char log[1024]={}; glGetShaderInfoLog(sh,1023,nullptr,log); __android_log_print(ANDROID_LOG_ERROR,TAG,"Shader: %s",log); glDeleteShader(sh); return 0; }
    return sh;
}
void createRendererResources(){
    GLuint vs=compileShader(GL_VERTEX_SHADER,kVertexShader), fs=compileShader(GL_FRAGMENT_SHADER,kFragmentShader);
    if(!vs||!fs){if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);return;}
    g_program=glCreateProgram(); glAttachShader(g_program,vs); glAttachShader(g_program,fs); glLinkProgram(g_program);
    glDeleteShader(vs); glDeleteShader(fs);
    GLint ok=0; glGetProgramiv(g_program,GL_LINK_STATUS,&ok);
    if(!ok){char log[1024]={};glGetProgramInfoLog(g_program,1023,nullptr,log);__android_log_print(ANDROID_LOG_ERROR,TAG,"Link: %s",log);glDeleteProgram(g_program);g_program=0;return;}
    // Unit circle triangle fan; reused for every entity to avoid per-frame allocations.
    std::vector<GLfloat> v; v.reserve(66); v.push_back(0);v.push_back(0);
    for(int i=0;i<=32;i++){float a=2*PI*i/32;v.push_back(std::cos(a));v.push_back(std::sin(a));}
    glGenBuffers(1,&g_vertex_buffer);glBindBuffer(GL_ARRAY_BUFFER,g_vertex_buffer);
    glBufferData(GL_ARRAY_BUFFER,v.size()*sizeof(GLfloat),v.data(),GL_STATIC_DRAW);glBindBuffer(GL_ARRAY_BUFFER,0);
    g_offset_location=glGetUniformLocation(g_program,"uOffset");
    g_color_location=glGetUniformLocation(g_program,"uColor");
    g_scale_location=glGetUniformLocation(g_program,"uScale");
}
void drawCircle(float x,float y,float radiusPx,float r,float g,float b){
    float sx=2.0f*radiusPx/static_cast<float>(g_width);
    float sy=2.0f*radiusPx/static_cast<float>(g_height);
    glUniform2f(g_offset_location,x,y);glUniform2f(g_scale_location,sx,sy);
    glUniform4f(g_color_location,r,g,b,1.0f);
    glBindBuffer(GL_ARRAY_BUFFER,g_vertex_buffer);glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,2*sizeof(GLfloat),nullptr);
    glDrawArrays(GL_TRIANGLE_FAN,0,34);glDisableVertexAttribArray(0);
}
float randRange(float a,float b){return std::uniform_real_distribution<float>(a,b)(g_rng);}
void spawnEnemy(){
    float a=randRange(0,2*PI), pad=0.04f;
    float rx=static_cast<float>(g_width)/static_cast<float>(g_height);
    float x=std::cos(a)*0.92f, y=std::sin(a)*0.82f;
    x=std::clamp(x,-rx+pad,rx-pad);
    g_enemies.push_back({x,y,45.0f,13.0f,78.0f});
}
void updateGame(float dt){
    dt=std::clamp(dt,0.0f,0.05f);
    if(g_touch_active){
        float tx=(g_touch_x*2.0f-1.0f)/std::max(0.5f,static_cast<float>(g_width)/g_height);
        float ty=1.0f-g_touch_y*2.0f;
        float dx=tx-g_player_x,dy=ty-g_player_y,d=std::sqrt(dx*dx+dy*dy);
        if(d>0.015f){float step=std::min(d,245.0f*dt*2.0f/static_cast<float>(g_height));g_player_x+=dx/d*step;g_player_y+=dy/d*step;}
    }
    float rx=static_cast<float>(g_width)/static_cast<float>(g_height);
    g_player_x=std::clamp(g_player_x,-rx+0.035f,rx-0.035f);
    g_player_y=std::clamp(g_player_y,-0.92f,0.92f);
    g_fire_timer-=dt;g_spawn_timer-=dt;g_hit_timer=std::max(0.0f,g_hit_timer-dt);
    if(g_spawn_timer<=0&&g_enemies.size()<40){spawnEnemy();g_spawn_timer=1.3f;}
    // Pistol auto-aim: source game uses 18 base damage, 650 px/s bullets, 2 shots/sec.
    if(g_fire_timer<=0&&!g_enemies.empty()){
        int best=-1;float bd=1e9f;
        for(int i=0;i<(int)g_enemies.size();++i){float dx=g_enemies[i].x-g_player_x,dy=g_enemies[i].y-g_player_y,d=dx*dx+dy*dy;if(d<bd){bd=d;best=i;}}
        if(best>=0){auto&e=g_enemies[best];float dx=e.x-g_player_x,dy=e.y-g_player_y,d=std::max(0.0001f,std::sqrt(dx*dx+dy*dy));
            float speed=650.0f*2.0f/static_cast<float>(g_height);
            g_bullets.push_back({g_player_x+dx/d*0.035f,g_player_y+dy/d*0.035f,dx/d*speed,dy/d*speed,1.2f});g_fire_timer=0.5f;}
    }
    for(auto&e:g_enemies){float dx=g_player_x-e.x,dy=g_player_y-e.y,d=std::max(0.0001f,std::sqrt(dx*dx+dy*dy));
        float speed=e.speed*2.0f/static_cast<float>(g_height);e.x+=dx/d*speed*dt;e.y+=dy/d*speed*dt;
        if(d<0.035f&&g_hit_timer<=0){g_player_hp=std::max(0.0f,g_player_hp-3.0f);g_hit_timer=0.5f;}}
    for(auto&b:g_bullets){b.x+=b.vx*dt;b.y+=b.vy*dt;b.life-=dt;}
    for(auto&b:g_bullets){if(b.life<=0)continue;for(auto&e:g_enemies){float dx=b.x-e.x,dy=b.y-e.y;if(dx*dx+dy*dy<0.0018f){e.hp-=18.0f;b.life=0;break;}}}
    g_enemies.erase(std::remove_if(g_enemies.begin(),g_enemies.end(),[](const Enemy&e){if(e.hp<=0){++g_score;return true;}return false;}),g_enemies.end());
    g_bullets.erase(std::remove_if(g_bullets.begin(),g_bullets.end(),[](const Bullet&b){return b.life<=0||std::abs(b.x)>2.0f||std::abs(b.y)>1.2f;}),g_bullets.end());
    if(g_player_hp<=0){g_player_hp=100;g_score=0;g_enemies.clear();g_bullets.clear();}
}
}

extern "C" JNIEXPORT void JNICALL
Java_com_oussama_neonrift_NativeGameView_nativeInit(JNIEnv*,jobject){
    glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);
    glClearColor(0.012f,0.016f,0.04f,1.0f);createRendererResources();
    g_last_frame=std::chrono::steady_clock::now();
    __android_log_print(ANDROID_LOG_INFO,TAG,"Native gameplay prototype initialized");
}
extern "C" JNIEXPORT void JNICALL
Java_com_oussama_neonrift_NativeGameView_nativeResize(JNIEnv*,jobject,jint w,jint h){
    g_width=std::max(1,(int)w);g_height=std::max(1,(int)h);glViewport(0,0,g_width,g_height);
}
extern "C" JNIEXPORT void JNICALL
Java_com_oussama_neonrift_NativeGameView_nativeTouch(JNIEnv*,jobject,jfloat x,jfloat y,jint action){
    g_touch_x=std::clamp((float)x,0.0f,1.0f);g_touch_y=std::clamp((float)y,0.0f,1.0f);
    g_touch_active=(action==0||action==1);
}
extern "C" JNIEXPORT void JNICALL
Java_com_oussama_neonrift_NativeGameView_nativeRender(JNIEnv*,jobject){
    auto now=std::chrono::steady_clock::now();
    float dt=std::chrono::duration<float>(now-g_last_frame).count();g_last_frame=now;updateGame(dt);
    glClear(GL_COLOR_BUFFER_BIT);if(!g_program||!g_vertex_buffer)return;
    glUseProgram(g_program);
    // Faint central grid reference and native gameplay actors.
    for(int i=-4;i<=4;i++){float x=(float)i*0.22f;drawCircle(x,0.0f,1.2f,0.05f,0.12f,0.20f);}
    for(const auto&e:g_enemies)drawCircle(e.x,e.y,e.r,1.0f,0.20f,0.32f);
    for(const auto&b:g_bullets)drawCircle(b.x,b.y,4.0f,0.32f,0.95f,1.0f);
    drawCircle(g_player_x,g_player_y,16.0f,g_hit_timer>0?1.0f:0.08f,g_hit_timer>0?0.25f:0.88f,1.0f);
    glBindBuffer(GL_ARRAY_BUFFER,0);glUseProgram(0);
}
