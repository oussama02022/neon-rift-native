#include <jni.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>
#include <chrono>
#include <random>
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
// Sprites exported from the original game's art: 0..13 enemies (order of nr::Type), 14 player, 15 soft glow.
constexpr int SPRITES=38,SPRITE_PLAYER=14,SPRITE_GLOW=15,SPRITE_BOSS=16,SPRITE_STAR=36,SPRITE_WHITE=37; // 20 bosses
GLuint g_textures[SPRITES]={},g_spriteProgram=0;
GLint g_sCenter=-1,g_sSize=-1,g_sRot=-1,g_sScreen=-1,g_sTint=-1;
float g_playerAngle=-1.5708f;
const char* spriteVertex=R"(#version 300 es
layout(location=0) in vec2 p; uniform vec2 center,screen,rot,size; out vec2 uv;
void main(){
 vec2 q=(p-0.5)*size; vec2 w=center+vec2(q.x*rot.x-q.y*rot.y,q.x*rot.y+q.y*rot.x);
 gl_Position=vec4(w.x/screen.x*2.0-1.0,1.0-w.y/screen.y*2.0,0.0,1.0); uv=p;})";
const char* spriteFragment=R"(#version 300 es
precision mediump float; uniform sampler2D t; uniform vec4 tint; in vec2 uv; out vec4 color;
void main(){color=texture(t,uv)*tint;})";
const float quad[8]={0,0,1,0,0,1,1,1};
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
// Draws a premultiplied-alpha sprite centred at a world position, rotated to face `angle`.
// All sprite drawing goes through this: centre and size in screen pixels.
void spritePx(int id,float cx,float cy,float wPx,float hPx,float angle,float r,float gr,float b,float a){
 if(!g_spriteProgram||!g_textures[id])return;
 glUseProgram(g_spriteProgram);glBindTexture(GL_TEXTURE_2D,g_textures[id]);
 glUniform2f(g_sCenter,cx,cy);
 glUniform2f(g_sScreen,g_width,g_height);glUniform2f(g_sSize,wPx,hPx);
 glUniform2f(g_sRot,std::cos(angle),std::sin(angle));glUniform4f(g_sTint,r*a,gr*a,b*a,a);
 glBindBuffer(GL_ARRAY_BUFFER,0);glEnableVertexAttribArray(0);glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,0,quad);
 glDrawArrays(GL_TRIANGLE_STRIP,0,4);glDisableVertexAttribArray(0);
 glUseProgram(g_program);
}
void sprite(int id,float x,float y,float sizeDp,float angle,float r=1,float gr=1,float b=1,float a=1){
 spritePx(id,(x-game.px)*g_density+g_width*.5f,(y-game.py)*g_density+g_height*.5f,sizeDp*g_density,sizeDp*g_density,angle,r,gr,b,a);
}
// Filled rectangle in world space (dp), centred on (x,y).
void rect(float x,float y,float wDp,float hDp,float r,float gr,float b,float a=1){
 spritePx(SPRITE_WHITE,(x-game.px)*g_density+g_width*.5f,(y-game.py)*g_density+g_height*.5f,wDp*g_density,hDp*g_density,0,r,gr,b,a);
}
float hash01(int x,int y,int n){unsigned h=(unsigned)(x*374761393)+(unsigned)(y*668265263)+(unsigned)(n*2246822519u);h=(h^(h>>13))*1274126177u;h^=h>>16;return (h&0xffff)/65535.0f;}
// Deep-space backdrop like the original: three parallax star layers, sparkles and soft nebula blobs.
void background(){
 struct Layer{float parallax,cell,size,alpha;int stars;bool sparkle;};
 const Layer layers[]={{.12f,260,520,.045f,1,false},{.25f,150,5,.55f,2,false},{.5f,170,12,.8f,1,true},{.8f,230,16,.9f,1,true}};
 int li=0;
 for(const Layer&L:layers){
  const float camX=game.px*L.parallax,camY=game.py*L.parallax;
  const int x0=(int)std::floor((camX-game.viewW/2-L.size)/L.cell),x1=(int)std::floor((camX+game.viewW/2+L.size)/L.cell);
  const int y0=(int)std::floor((camY-game.viewH/2-L.size)/L.cell),y1=(int)std::floor((camY+game.viewH/2+L.size)/L.cell);
  for(int cx=x0;cx<=x1;cx++)for(int cy=y0;cy<=y1;cy++)for(int s=0;s<L.stars;s++){
   const int k=li*8+s;
   if(hash01(cx,cy,k)>(L.sparkle?.55f:1.0f))continue;
   const float wx=(cx+hash01(cx,cy,k+100))*L.cell-camX,wy=(cy+hash01(cx,cy,k+200))*L.cell-camY;
   const float px=wx*g_density+g_width*.5f,py=wy*g_density+g_height*.5f,tint=hash01(cx,cy,k+300);
   const float cr=.55f+.45f*tint,cg=.75f+.25f*tint,cb=1.0f;
   if(li==0){glBlendFunc(GL_ONE,GL_ONE);spritePx(SPRITE_GLOW,px,py,L.size*g_density,L.size*g_density,0,.10f,.30f+.25f*tint,.55f,L.alpha);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);}
   else if(L.sparkle)spritePx(SPRITE_STAR,px,py,L.size*g_density,L.size*g_density,0,cr,cg,cb,L.alpha*(.6f+.4f*hash01(cx,cy,k+400)));
   else spritePx(SPRITE_GLOW,px,py,(2+3*hash01(cx,cy,k+500))*g_density,(2+3*hash01(cx,cy,k+500))*g_density,0,cr,cg,cb,L.alpha*(.4f+.6f*hash01(cx,cy,k+600)));
  }
  li++;
 }
}
struct Particle{float x,y,vx,vy,life,maxLife,size,r,g,b;};
std::vector<Particle> particles;
std::mt19937 particleRng{12345};
float prand(float a,float b){return std::uniform_real_distribution<float>(a,b)(particleRng);}
void updateParticles(float dt){
 for(const auto&b:game.bursts){
  const int n=b.size>30?14:9;
  for(int i=0;i<n&&particles.size()<400;i++){
   const float a=prand(0,2*PI),sp=prand(40,170)*(b.size>30?1.6f:1.0f),life=prand(.3f,.7f);
   particles.push_back({b.x,b.y,std::cos(a)*sp,std::sin(a)*sp,life,life,b.size*prand(.35f,.6f),b.r,b.g,b.b});
  }
 }
 game.bursts.clear();
 for(auto&p:particles){p.x+=p.vx*dt;p.y+=p.vy*dt;p.vx*=1-2.2f*dt;p.vy*=1-2.2f*dt;p.life-=dt;}
 particles.erase(std::remove_if(particles.begin(),particles.end(),[](const Particle&p){return p.life<=0;}),particles.end());
}
void drawParticles(){
 glBlendFunc(GL_ONE,GL_ONE);
 for(const auto&p:particles){const float t=p.life/p.maxLife;sprite(SPRITE_GLOW,p.x,p.y,p.size*(.5f+t),0,p.r,p.g,p.b,t);}
 glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
}
void healthBar(float x,float y,float wDp,float frac){
 rect(x,y,wDp+2,4,0,0,0,.55f);rect(x-wDp*(1-frac)/2,y,wDp*frac,2.4f,.0f,.9f,1.0f,1);
}
void glow(float x,float y,float sizeDp,float r,float gr,float b){
 glBlendFunc(GL_ONE,GL_ONE);sprite(SPRITE_GLOW,x,y,sizeDp,0,r,gr,b,.8f);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
}
void dot(float x,float y,float radiusDp,float r,float gr,float b){
 circle((x-game.px)*2/game.viewW,-(y-game.py)*2/game.viewH,radiusDp*g_density,r,gr,b);
}
void render(){
 background();
 for(auto&o:game.orbs){glow(o.x,o.y,28,.61f,.42f,1.0f);dot(o.x,o.y,4,.80f,.70f,1.0f);}
 for(auto&f:game.fires){const float k=std::min(1.0f,f.life);glow(f.x,f.y,f.r*2*k,1.0f,.45f,.12f);}
 // The original art is r*5 dp wide and faces +x.
 for(auto&e:game.enemies){{static const int sp[4]={3,9,8,4};static const float tc[4][3]={{1,.75f,.2f},{.7f,.55f,1},{1,.35f,.5f},{.4f,1,.7f}};const int k=e.type-nr::MINELAYER;if(k>=0)sprite(sp[k],e.x,e.y,e.r*5,std::atan2(game.py-e.y,game.px-e.x),tc[k][0],tc[k][1],tc[k][2]);else sprite(e.type,e.x,e.y,e.r*5,std::atan2(game.py-e.y,game.px-e.x));}if(e.hp<e.maxHp)healthBar(e.x,e.y-e.r-8,e.r*1.8f,std::max(0.0f,e.hp/e.maxHp));}
 for(auto&b:game.bullets){
  const float r=b.enemy?1.0f:.32f,gr=b.enemy?.13f:.97f,bl=b.enemy?.20f:1.0f;
  glow(b.x,b.y,b.r*7,r,gr,bl);dot(b.x,b.y,b.r*.8f,b.enemy?1.0f:.85f,b.enemy?.55f:1.0f,b.enemy?.55f:1.0f);
 }
 drawParticles();
 const auto&boss=game.boss;
 if(boss.active){glow(boss.x,boss.y,boss.r*4,.45f,.10f,.25f);sprite(SPRITE_BOSS+boss.id,boss.x,boss.y,boss.r*3.4f,0);}
 const auto&comp=nr::companions[game.companion];
 dot(game.px+std::cos(game.companionAngle)*comp.orbit,game.py+std::sin(game.companionAngle)*comp.orbit,9,comp.cr,comp.cg,comp.cb);
 // Face the nearest enemy on screen, otherwise the direction of movement.
 float nearest=1e12f;
 for(auto&e:game.enemies){const float dx=e.x-game.px,dy=e.y-game.py,d=dx*dx+dy*dy;
  if(d<nearest&&std::abs(dx)<game.viewW/2&&std::abs(dy)<game.viewH/2){nearest=d;g_playerAngle=std::atan2(dy,dx);}}
 if(nearest>=1e12f&&(game.moveX||game.moveY))g_playerAngle=std::atan2(game.moveY,game.moveX);
 const bool hit=game.hitFlash>0;
 sprite(SPRITE_PLAYER,game.px,game.py,128,g_playerAngle,1,hit?.3f:1,hit?.3f:1,game.grace>0?.55f:1.0f);
 // Screen space: joystick and HUD.
 auto screen=[](float x,float y,float radius,float r,float gr,float b){circle(2*x/g_width-1,1-2*y/g_height,radius,r,gr,b);};
 const JoystickGeometry joy=joystickGeometry();
 screen(joy.cx,joy.cy,joy.size*.5f,.025f,.105f,.145f);
 screen(joy.cx,joy.cy,joy.size*.5f-2*g_density,.012f,.025f,.055f);
 screen(joy.cx+game.moveX*joy.maxTravel,joy.cy+game.moveY*joy.maxTravel,joy.nub*.5f,.10f,.48f,.58f);
 if(boss.active)for(int i=0;i<20;i++){const bool f=boss.hp>boss.maxHp*i/20;screen(g_width*.5f+(i-9.5f)*11*g_density,96*g_density,3.5f*g_density,f?1.0f:.18f,f?.10f:.12f,f?.32f:.18f);}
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
 glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);glClearColor(.012f,.016f,.04f,1);initGL();
 const GLuint vs=shader(GL_VERTEX_SHADER,spriteVertex),fs=shader(GL_FRAGMENT_SHADER,spriteFragment);
 g_spriteProgram=glCreateProgram();glAttachShader(g_spriteProgram,vs);glAttachShader(g_spriteProgram,fs);glLinkProgram(g_spriteProgram);glDeleteShader(vs);glDeleteShader(fs);
 g_sCenter=glGetUniformLocation(g_spriteProgram,"center");g_sScreen=glGetUniformLocation(g_spriteProgram,"screen");
 g_sRot=glGetUniformLocation(g_spriteProgram,"rot");g_sSize=glGetUniformLocation(g_spriteProgram,"size");g_sTint=glGetUniformLocation(g_spriteProgram,"tint");
 g_last=std::chrono::steady_clock::now();started=false;g_touch_active=false;
}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSetSprites(JNIEnv* env,jobject,jintArray ids){
 jint v[SPRITES]={};env->GetIntArrayRegion(ids,0,SPRITES,v);for(int i=0;i<SPRITES;i++)g_textures[i]=v[i];
}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeResize(JNIEnv*,jobject,jint w,jint h,jfloat density){
 g_width=std::max(1,(int)w);g_height=std::max(1,(int)h);g_density=std::max(.5f,(float)density);glViewport(0,0,g_width,g_height);
 game.viewW=g_width/g_density;game.viewH=g_height/g_density;
 if(!started){nr::startRun(game);started=true;__android_log_print(ANDROID_LOG_INFO,TAG,"run started");}
}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeTouch(JNIEnv*,jobject,jfloat x,jfloat y,jint action){g_touch_x=x;g_touch_y=y;g_touch_active=action==0||action==1;}
// [pendingKind, option0..2, weapon (-1 = none), usingSecondary, charges, exhausted, level, hp, maxHp, wave, xp, xpNext, enemiesLeft, waveTotal, bossAlive]
extern "C" JNIEXPORT jintArray JNICALL Java_com_oussama_neonrift_NativeGameView_nativeState(JNIEnv* env,jobject){
 const int left=game.spawnLeft+(int)game.enemies.size()+(game.boss.active?1:0);
 jint v[22]={nr::pendingChoice(game),-1,-1,-1,game.secondary,game.usingSecondary,game.secondaryCharges,game.exhausted,game.level,
  (int)std::ceil(game.hp),(int)game.maxHp,game.wave,(int)game.xp,(int)game.xpNext,left,game.waveTotal,game.boss.active?1:0,
  game.dead,(int)std::ceil(game.dashCd),game.kills,(int)game.time,game.paused};
 for(size_t i=0;i<game.choices.size()&&i<3;i++)v[1+i]=game.choices[i];
 jintArray out=env->NewIntArray(22);if(out)env->SetIntArrayRegion(out,0,22,v);return out;
}
// Returns and clears the event bits; bit 8 is set while a boss is alive.
extern "C" JNIEXPORT jint JNICALL Java_com_oussama_neonrift_NativeGameView_nativeEvents(JNIEnv*,jobject){
 const jint v=static_cast<jint>(game.events)|(game.boss.active?256:0);game.events=0;return v;
}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeChoose(JNIEnv*,jobject,jint i){nr::choose(game,i);}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeDash(JNIEnv*,jobject){nr::dash(game);}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRestart(JNIEnv*,jobject){nr::startRun(game);particles.clear();}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativePause(JNIEnv*,jobject,jint on){game.paused=on!=0;}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSwitchWeapon(JNIEnv*,jobject){nr::switchWeapon(game);}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRender(JNIEnv*,jobject){
 const auto now=std::chrono::steady_clock::now();const float dt=std::chrono::duration<float>(now-g_last).count();g_last=now;
 steer();if(started){nr::update(game,dt);updateParticles(game.paused?0.0f:std::min(dt,.05f));}
 glClear(GL_COLOR_BUFFER_BIT);if(!g_program||!g_vbo)return;glUseProgram(g_program);render();
 glBindBuffer(GL_ARRAY_BUFFER,0);glUseProgram(0);
}
