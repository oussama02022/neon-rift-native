#include <jni.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>
#include "game.h"

namespace {
using nr::PI;
constexpr const char* TAG = "NeonRiftNative";
nr::Game game;
bool started=false;
int g_width=1,g_height=1;
float g_density=1,g_touch_x=0,g_touch_y=0;
bool g_touch_active=false;
GLuint g_program=0,g_vbo=0;
GLint g_offset=-1,g_scale=-1,g_color=-1;
std::chrono::steady_clock::time_point g_last;
const char* vertexSrc=R"(#version 300 es
layout(location=0) in vec2 p; uniform vec2 o; uniform vec2 s;
void main(){gl_Position=vec4(p*s+o,0.0,1.0);})";
const char* fragmentSrc=R"(#version 300 es
precision mediump float; uniform vec4 c; out vec4 color;
void main(){color=c;})";
GLuint shader(GLenum t,const char*src){GLuint x=glCreateShader(t);glShaderSource(x,1,&src,nullptr);glCompileShader(x);GLint ok=0;glGetShaderiv(x,GL_COMPILE_STATUS,&ok);if(!ok){char l[1024]={};glGetShaderInfoLog(x,1023,nullptr,l);__android_log_print(ANDROID_LOG_ERROR,TAG,"shader %s",l);glDeleteShader(x);return 0;}return x;}
void initGL(){
 GLuint vs=shader(GL_VERTEX_SHADER,vertexSrc),fs=shader(GL_FRAGMENT_SHADER,fragmentSrc);if(!vs||!fs)return;
 g_program=glCreateProgram();glAttachShader(g_program,vs);glAttachShader(g_program,fs);glLinkProgram(g_program);glDeleteShader(vs);glDeleteShader(fs);
 GLint ok=0;glGetProgramiv(g_program,GL_LINK_STATUS,&ok);if(!ok){g_program=0;return;}
 std::vector<float> v{0,0};for(int i=0;i<=32;i++){float a=2*PI*i/32;v.push_back(std::cos(a));v.push_back(std::sin(a));}
 glGenBuffers(1,&g_vbo);glBindBuffer(GL_ARRAY_BUFFER,g_vbo);glBufferData(GL_ARRAY_BUFFER,v.size()*sizeof(float),v.data(),GL_STATIC_DRAW);glBindBuffer(GL_ARRAY_BUFFER,0);
 g_offset=glGetUniformLocation(g_program,"o");g_scale=glGetUniformLocation(g_program,"s");g_color=glGetUniformLocation(g_program,"c");
}
void circle(float x,float y,float radius,float r,float gr,float b){
 glUniform2f(g_offset,x,y);glUniform2f(g_scale,2*radius/g_width,2*radius/g_height);glUniform4f(g_color,r,gr,b,1);
 glBindBuffer(GL_ARRAY_BUFFER,g_vbo);glEnableVertexAttribArray(0);glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,2*sizeof(float),nullptr);glDrawArrays(GL_TRIANGLE_FAN,0,34);glDisableVertexAttribArray(0);
}
struct JoystickGeometry { float cx,cy,size,nub,maxTravel; };
JoystickGeometry joystickGeometry(){
 const float dpW=(float)g_width/g_density,dpH=(float)g_height/g_density;
 const bool portrait=dpW<dpH;
 float size,left,bottom,nub;
 if(portrait){
  if(dpW<=520.0f){size=140;left=18;bottom=24;nub=52;}
  else{size=128;left=24;bottom=30;nub=52;}
 }else if(dpH<400.0f){size=92;left=12;bottom=12;nub=38;}
 else if(dpW>=900.0f){size=140;left=30;bottom=30;nub=58;}
 else{size=110;left=16;bottom=16;nub=46;}
 size*=g_density;left*=g_density;bottom*=g_density;nub*=g_density;
 return {left+size*.5f,(float)g_height-bottom-size*.5f,size,nub,(size-nub)*.5f};
}
// World position (dp) drawn relative to the camera, which is centred on the player.
void dot(float x,float y,float radiusDp,float r,float gr,float b){
 circle((x-game.px)*2/game.viewW,-(y-game.py)*2/game.viewH,radiusDp*g_density,r,gr,b);
}
void render(){
 // Faint grid dots so that movement is visible in the unbounded world.
 constexpr float cell=80;
 for(float x=std::floor((game.px-game.viewW/2)/cell)*cell;x<=game.px+game.viewW/2;x+=cell)
  for(float y=std::floor((game.py-game.viewH/2)/cell)*cell;y<=game.py+game.viewH/2;y+=cell)dot(x,y,1.5f,.10f,.16f,.26f);
 for(auto&o:game.orbs)dot(o.x,o.y,5,.61f,.42f,1.0f);
 for(auto&e:game.enemies){const auto&d=nr::ENEMIES[e.type];dot(e.x,e.y,e.r,d.cr,d.cg,d.cb);}
 for(auto&b:game.bullets)dot(b.x,b.y,b.r,b.enemy?1.0f:.32f,b.enemy?.13f:.97f,b.enemy?.20f:1.0f);
 const auto&boss=game.boss;
 if(boss.active){dot(boss.x,boss.y,boss.r,1,.12f,.42f);dot(boss.x,boss.y,boss.r*.72f,.22f,.04f,.24f);dot(boss.x,boss.y,boss.r*.22f,1,.55f,.18f);}
 const auto&comp=nr::companions[game.companion];
 dot(game.px+std::cos(game.companionAngle)*comp.orbit,game.py+std::sin(game.companionAngle)*comp.orbit,9,comp.cr,comp.cg,comp.cb);
 const bool hit=game.hitFlash>0;
 dot(game.px,game.py,nr::PLAYER_R,hit?1.0f:.08f,hit?.22f:.88f,1);
 // Screen space: joystick and HUD.
 auto screen=[](float x,float y,float radius,float r,float gr,float b){circle(2*x/g_width-1,1-2*y/g_height,radius,r,gr,b);};
 const JoystickGeometry joy=joystickGeometry();
 screen(joy.cx,joy.cy,joy.size*.5f,.025f,.105f,.145f);
 screen(joy.cx,joy.cy,joy.size*.5f-2*g_density,.012f,.025f,.055f);
 screen(joy.cx+game.moveX*joy.maxTravel,joy.cy+game.moveY*joy.maxTravel,joy.nub*.5f,.10f,.48f,.58f);
 for(int i=0;i<10;i++){const bool f=game.hp>game.maxHp*i/10;screen((24+i*13)*g_density,36*g_density,4.5f*g_density,f?.12f:.16f,f?.95f:.20f,f?.72f:.24f);}
 for(int i=0;i<20;i++){const bool f=game.xp>game.xpNext*i/20;screen((24+i*7)*g_density,52*g_density,3*g_density,f?.61f:.16f,f?.42f:.14f,f?1.0f:.24f);}
 if(boss.active)for(int i=0;i<20;i++){const bool f=boss.hp>boss.maxHp*i/20;screen(g_width*.5f+(i-9.5f)*11*g_density,76*g_density,3.5f*g_density,f?1.0f:.18f,f?.10f:.12f,f?.32f:.18f);}
}
void steer(){
 game.moveX=game.moveY=0;
 if(!g_touch_active)return;
 const JoystickGeometry joy=joystickGeometry();
 float dx=(g_touch_x-joy.cx)/joy.maxTravel,dy=(g_touch_y-joy.cy)/joy.maxTravel;
 const float m=std::hypot(dx,dy);if(m>1){dx/=m;dy/=m;}
 game.moveX=dx;game.moveY=dy;
}
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeInit(JNIEnv*,jobject){
 glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glClearColor(.012f,.016f,.04f,1);initGL();
 g_last=std::chrono::steady_clock::now();started=false;g_touch_active=false;
}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeResize(JNIEnv*,jobject,jint w,jint h,jfloat density){
 g_width=std::max(1,(int)w);g_height=std::max(1,(int)h);g_density=std::max(.5f,(float)density);glViewport(0,0,g_width,g_height);
 game.viewW=g_width/g_density;game.viewH=g_height/g_density;
 if(!started){nr::startRun(game);started=true;__android_log_print(ANDROID_LOG_INFO,TAG,"run started");}
}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeTouch(JNIEnv*,jobject,jfloat x,jfloat y,jint action){g_touch_x=x;g_touch_y=y;g_touch_active=action==0||action==1;}
// [pendingKind, option0, option1, option2, weapon (-1 = none), usingSecondary, charges, exhausted, level]
extern "C" JNIEXPORT jintArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeState(JNIEnv* env,jobject){
 jint v[9]={nr::pendingChoice(game),-1,-1,-1,game.secondary,game.usingSecondary,game.secondaryCharges,game.exhausted,game.level};
 for(size_t i=0;i<game.choices.size()&&i<3;i++)v[1+i]=game.choices[i];
 jintArray out=env->NewIntArray(9);if(out)env->SetIntArrayRegion(out,0,9,v);return out;
}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeChoose(JNIEnv*,jobject,jint i){nr::choose(game,i);}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSwitchWeapon(JNIEnv*,jobject){nr::switchWeapon(game);}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRender(JNIEnv*,jobject){
 const auto now=std::chrono::steady_clock::now();const float dt=std::chrono::duration<float>(now-g_last).count();g_last=now;
 steer();if(started)nr::update(game,dt);
 glClear(GL_COLOR_BUFFER_BIT);if(!g_program||!g_vbo)return;glUseProgram(g_program);render();
 glBindBuffer(GL_ARRAY_BUFFER,0);glUseProgram(0);
}
