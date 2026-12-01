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
constexpr float PI = 3.14159265358979323846f;
int g_width=1,g_height=1,g_wave=1,g_spawn_left=0;
float g_density=1.0f;
float g_touch_x=.5f,g_touch_y=.5f,g_player_x=0,g_player_y=0,g_player_hp=100;
float g_spawn_timer=.2f,g_fire_timer=0,g_hit_timer=0;
bool g_touch_active=false;
GLuint g_program=0,g_vbo=0;
GLint g_offset=-1,g_scale=-1,g_color=-1;
std::chrono::steady_clock::time_point g_last;
std::mt19937 g_rng{std::random_device{}()};
struct Enemy { int type; float x,y,hp,r,speed,touch,bullet,shot,phase,touchCd; };
struct Bullet { float x,y,vx,vy,life,r,damage; bool enemy; };
std::vector<Enemy> enemies;
std::vector<Bullet> bullets;
// Secondary weapon catalog copied from js/core/config.js (12 source definitions).
struct WeaponDef { const char* id; float interval,damage,speed,life,radius; int pellets,charges; float chargeTime,spread; };
const WeaponDef weapons[12]={
 {"shotgun",.70f,22,550,.55f,6,5,8,1.8f,.45f},
 {"smg",.10f,7,900,.60f,3,1,30,.4f,.12f},
 {"flame",.12f,5,400,.80f,8,1,20,.8f,.18f},
 {"railgun",1.5f,150,2500,.80f,4,1,6,2.8f,0},
 {"cryo",.70f,22,500,1.2f,6,1,10,1.6f,.10f},
 {"rocket",1.2f,70,420,3.0f,9,1,6,3.2f,0},
 {"disc",.9f,38,600,2.5f,6,1,6,3.0f,0},
 {"chain",.6f,50,700,.4f,5,1,5,3.5f,0},
 {"swarm",1.4f,26,500,2.5f,5,5,5,4.0f,.30f},
 {"grenade",2.0f,40,350,2.0f,8,1,5,3.8f,0},
 {"sniper",1.0f,150,1800,1.5f,4,1,4,4.5f,0},
 {"rift",2.5f,220,2000,2.0f,12,1,3,7.0f,0}
};
int g_secondaryIndex=0; float g_secondaryTimer=2.0f; int g_secondaryCharges=8;
struct CompanionDef { const char* id; float damage,interval,range,orbit,hp; int behavior; float cr,cg,cb; };
const CompanionDef companions[12]={
 {"pixie",0,1.0f,0,55,35,0,.49f,1,.69f},{"drone",8,.8f,300,70,50,1,.32f,.95f,1},
 {"firefly",5,.4f,250,60,40,2,1,.82f,.40f},{"medic",0,3.5f,0,50,40,3,1,.36f,.60f},
 {"aegis",0,.4f,0,65,70,4,.30f,.62f,1},{"bat",12,.6f,130,85,45,5,1,.30f,.43f},
 {"wolf",25,1.2f,90,100,100,5,.63f,.85f,1},{"frost",18,3.8f,215,75,70,6,.60f,.90f,1},
 {"mortar",42,2.2f,400,80,70,7,1,.62f,.26f},{"owl",12,.6f,450,90,60,1,.78f,.49f,1},
 {"tesla",16,1.6f,280,70,55,8,1,.90f,.43f},{"phoenix",70,5,460,95,90,9,1,.42f,.17f}
};
int g_companionIndex=1; float g_companionAngle=0,g_companionTimer=.6f;

struct Boss { bool active=false; float x=0,y=0,hp=0,maxHp=0,r=52,speed=58,shot=1.5f,spiral=0,touchCd=0; int phase=1,id=0; } boss;

enum Type { CHASER, SPEEDER, SWARM, SHOOTER, TANK, BOMBER, SPLITTER, BERSERKER, SNIPER, ORBITER };
struct Def { float r,hp,hpW,speed,spW,touch,bullet; int unlock,weight; float cr,cg,cb; bool ranged; };
const Def defs[]={
 {13,45,7,78,1.8f,3,0,1,5,.32f,.95f,1.0f,false},
 {10,28,4,155,2.2f,2,0,2,4,.30f,1.0f,.72f,false},
 {8,18,3,105,2,2,0,3,3,.32f,.95f,1.0f,false},
 {15,65,9,62,1,3,8,4,1,.78f,.49f,1.0f,true},
 {26,200,22,40,.6f,7,0,6,2,1.0f,.62f,.26f,false},
 {16,55,6,95,1.5f,5,0,8,1,1.0f,.30f,.20f,false},
 {18,85,9,70,1,3,0,11,2,1.0f,.82f,.40f,false},
 {15,60,6,72,1.2f,4,0,5,2,1.0f,.48f,.05f,false},
 {16,50,6,48,.8f,4,15,14,1,1.0f,.30f,.43f,true},
 {14,60,6,120,1.5f,3,10,18,1,.60f,.42f,1.0f,true}
};
const char* vertexSrc=R"(#version 300 es
layout(location=0) in vec2 p; uniform vec2 o; uniform vec2 s;
void main(){gl_Position=vec4(p*s+o,0.0,1.0);})";
const char* fragmentSrc=R"(#version 300 es
precision mediump float; uniform vec4 c; out vec4 color;
void main(){color=c;})";
float rnd(float a,float b){return std::uniform_real_distribution<float>(a,b)(g_rng);}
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
int maxRanged(){if(g_wave<4)return 0;if(g_wave<10)return 1;if(g_wave<22)return 2;if(g_wave<40)return 3;return 3+(g_wave-40)/12;}
void spawnOne(int type,float angle,float extra=0){
 const Def&d=defs[type];float rad=std::max(g_width,g_height)*.62f+80+extra;
 float reach=rad*2.0f/g_height;float x=g_player_x+std::cos(angle)*reach,y=g_player_y+std::sin(angle)*reach;
 float hp=(d.hp+g_wave*d.hpW);
 float speed=std::min(d.speed+std::min(g_wave,40)*d.spW,196.0f);
 enemies.push_back({type,x,y,hp,d.r,speed,d.touch,d.bullet,rnd(.6f,1.6f),rnd(0,2*PI),0});
}
void spawnEnemy(){
 int rangedCount=0;for(auto&e:enemies)if(defs[e.type].ranged)rangedCount++;
 int chosen=CHASER;
 std::vector<int> pool;
 if(rangedCount<maxRanged()&&rnd(0,1)<.15f){std::vector<int> av;for(int i=0;i<10;i++)if(defs[i].ranged&&defs[i].unlock<=g_wave)av.push_back(i);if(!av.empty())chosen=av[(int)rnd(0,(float)av.size())%av.size()];else chosen=-1;}else chosen=-1;
 if(chosen<0){for(int i=0;i<10;i++)if(!defs[i].ranged&&defs[i].unlock<=g_wave)for(int n=0;n<defs[i].weight;n++)pool.push_back(i);chosen=pool.empty()?CHASER:pool[(int)rnd(0,(float)pool.size())%pool.size()];}
 float a=rnd(0,2*PI);
 if(chosen==SWARM){int n=3+g_wave/10;for(int i=0;i<n&&enemies.size()<80;i++)spawnOne(chosen,a+rnd(-.5f,.5f),rnd(-40,40));}
 else spawnOne(chosen,a);
}
void beginWave(){g_spawn_left=(g_wave%10==0)?0:std::min(8+g_wave*2,80);g_spawn_timer=.2f;if(g_wave%5==0)g_player_hp=100;if(g_wave%10==0){float a=rnd(0,2*PI),rad=std::max(g_width,g_height)*1.1f;float reach=rad*2.0f/g_height;boss={true,g_player_x+std::cos(a)*reach,g_player_y+std::sin(a)*reach,(600+g_wave*90)*1.25f,(600+g_wave*90)*1.25f,static_cast<float>(52+std::min(20,g_wave/10)),58.0f,1.5f,0,0,1,(g_wave/10-1)%18};}}
void update(float dt){
 dt=std::clamp(dt,0.0f,.05f);
 float aspect=(float)g_width/g_height;
 if(g_touch_active){
  const JoystickGeometry joy=joystickGeometry();
  float dx=(g_touch_x-joy.cx)/joy.maxTravel;
  float dy=(joy.cy-g_touch_y)/joy.maxTravel;
  const float magnitude=std::hypot(dx,dy);
  if(magnitude>1.0f){dx/=magnitude;dy/=magnitude;}
  g_player_x+=dx*245.0f*dt*2.0f/g_height;
  g_player_y+=dy*245.0f*dt*2.0f/g_height;
}
 g_player_x=std::clamp(g_player_x,-aspect+.04f,aspect-.04f);g_player_y=std::clamp(g_player_y,-.94f,.94f);
 g_spawn_timer-=dt;if(g_spawn_left>0&&g_spawn_timer<=0&&enemies.size()<80){spawnEnemy();g_spawn_left--;g_spawn_timer=std::max(.1f,.6f-g_wave*.008f);}
 g_fire_timer-=dt;g_secondaryTimer-=dt;g_hit_timer=std::max(0.0f,g_hit_timer-dt);
 // Companion prototype based on the original twelve-companion catalog.
 const CompanionDef& comp=companions[g_companionIndex];g_companionAngle+=dt*1.2f;
 float cx=g_player_x+std::cos(g_companionAngle)*comp.orbit*2/g_height;
 float cy=g_player_y+std::sin(g_companionAngle)*comp.orbit*2/g_height;
 g_companionTimer-=dt;
 if(g_companionTimer<=0){
  int target=-1;float td=1e9f;
  for(int i=0;i<(int)enemies.size();i++){float dx=enemies[i].x-cx,dy=enemies[i].y-cy,d=dx*dx+dy*dy;if(enemies[i].hp>0&&d<td&&d<std::pow(comp.range*2/g_height,2)){td=d;target=i;}}
  if(target>=0&&comp.damage>0){float dx=enemies[target].x-cx,dy=enemies[target].y-cy,d=std::max(.001f,std::hypot(dx,dy));float v=780*2/g_height;bullets.push_back({cx,cy,dx/d*v,dy/d*v,1.5f,4,comp.damage,false});if(comp.behavior==8){for(int j=0;j<(int)enemies.size();j++)if(j!=target&&enemies[j].hp>0&&std::hypot(enemies[j].x-enemies[target].x,enemies[j].y-enemies[target].y)<180*2/g_height)enemies[j].hp-=comp.damage*.65f;}if(comp.behavior==9){for(auto&e:enemies)if(e.hp>0&&std::hypot(e.x-enemies[target].x,e.y-enemies[target].y)<115*2/g_height)e.hp-=comp.damage*.8f;}g_companionTimer=comp.interval;}
  else if(comp.behavior==3&&g_player_hp<100){g_player_hp=std::min(100.0f,g_player_hp+4);g_companionTimer=comp.interval;}
 }

 if(g_fire_timer<=0&&!enemies.empty()){
  int best=-1;float bd=1e9f;for(int i=0;i<(int)enemies.size();i++){float dx=enemies[i].x-g_player_x,dy=enemies[i].y-g_player_y;if(std::abs(dx)>aspect+.2f||std::abs(dy)>1.2f)continue;float d=dx*dx+dy*dy;if(d<bd){bd=d;best=i;}}
  if(best>=0){auto&e=enemies[best];float dx=e.x-g_player_x,dy=e.y-g_player_y,d=std::max(.001f,std::hypot(dx,dy));float sp=650*2.0f/g_height;bullets.push_back({g_player_x+dx/d*.04f,g_player_y+dy/d*.04f,dx/d*sp,dy/d*sp,1.2f,4,18,false});g_fire_timer=.5f;}else if(boss.active){float dx=boss.x-g_player_x,dy=boss.y-g_player_y,d=std::max(.001f,std::hypot(dx,dy));float sp=650*2.0f/g_height;bullets.push_back({g_player_x+dx/d*.04f,g_player_y+dy/d*.04f,dx/d*sp,dy/d*sp,1.2f,4,18,false});g_fire_timer=.5f;}
 if(g_secondaryTimer<=0&&g_secondaryCharges>0&&(best>=0||boss.active)){
  const WeaponDef&w=weapons[g_secondaryIndex];float tx=best>=0?enemies[best].x:boss.x,ty=best>=0?enemies[best].y:boss.y;
  float aim=std::atan2(ty-g_player_y,tx-g_player_x);int count=w.pellets;
  for(int k=0;k<count;k++){float a=aim+(count==1?0:((float)k-(count-1)*.5f)*w.spread/(count-1));float v=w.speed*2.0f/g_height;
   bullets.push_back({g_player_x,g_player_y,std::cos(a)*v,std::sin(a)*v,w.life,w.radius,w.damage,false});}
  g_secondaryCharges--;g_secondaryTimer=w.interval;
  if(g_secondaryCharges<=0){g_secondaryIndex=(g_secondaryIndex+1)%12;g_secondaryCharges=weapons[g_secondaryIndex].charges;g_secondaryTimer=weapons[g_secondaryIndex].chargeTime;}
 }
 }
 if(boss.active){float dx=g_player_x-boss.x,dy=g_player_y-boss.y,d=std::max(.001f,std::hypot(dx,dy)),a=std::atan2(dy,dx);boss.phase=boss.hp>boss.maxHp*.66f?1:(boss.hp>boss.maxHp*.33f?2:3);const float unit=2.0f/g_height;float speed=boss.speed*(1+(boss.phase-1)*.25f)*unit;if(d>280*unit){boss.x+=std::cos(a)*speed*dt;boss.y+=std::sin(a)*speed*dt;}else if(d<220*unit){boss.x-=std::cos(a)*speed*.6f*dt;boss.y-=std::sin(a)*speed*.6f*dt;}boss.shot-=dt;boss.touchCd=std::max(0.0f,boss.touchCd-dt);if(boss.shot<=0){boss.shot=boss.phase==3?.8f:(boss.phase==2?1.25f:1.8f);int n=boss.phase==3?16:(boss.phase==2?12:8);boss.spiral+=.23f;for(int k=0;k<n;k++){float aa=boss.spiral+2*PI*k/n,sp=(220+boss.phase*35)*2.0f/g_height;bullets.push_back({boss.x,boss.y,std::cos(aa)*sp,std::sin(aa)*sp,3,6,12,true});}float aim=std::atan2(g_player_y-boss.y,g_player_x-boss.x),sp=330*2.0f/g_height;for(int k=0;k<boss.phase*2+1;k++){float aa=aim+(k-boss.phase)*.13f;bullets.push_back({boss.x,boss.y,std::cos(aa)*sp,std::sin(aa)*sp,3,6,12,true});}}if(d<(boss.r+16)*2.0f/g_height&&boss.touchCd<=0){g_player_hp=std::max(0.0f,g_player_hp-7);boss.touchCd=.6f;g_hit_timer=.15f;}}
 for(auto&e:enemies){
  float dx=g_player_x-e.x,dy=g_player_y-e.y,d=std::max(.001f,std::hypot(dx,dy)),a=std::atan2(dy,dx);
  e.touchCd=std::max(0.0f,e.touchCd-dt);
  if(e.type==SHOOTER||e.type==SNIPER||e.type==ORBITER){
   const float unit=2.0f/g_height,step=e.speed*dt*unit;
   const float desired=(e.type==SHOOTER?270:(e.type==SNIPER?490:180))*unit;
   if(d>desired+35*unit){e.x+=std::cos(a)*step;e.y+=std::sin(a)*step;}
   else if(d<desired-35*unit){e.x-=std::cos(a)*step;e.y-=std::sin(a)*step;}
   if(e.type==ORBITER){e.x+=std::cos(a+PI/2)*step*.7f;e.y+=std::sin(a+PI/2)*step*.7f;}
   e.shot-=dt;if(e.shot<=0){e.shot=e.type==SNIPER?2.4f:(e.type==ORBITER?1.6f:1.9f);float sp=e.type==SNIPER?520:(e.type==ORBITER?260:280);float v=sp*2/g_height;bullets.push_back({e.x,e.y,std::cos(a)*v,std::sin(a)*v,3,e.type==SNIPER?5.0f:6.0f,e.bullet,true});}
  }else{e.x+=std::cos(a)*e.speed*dt*2/g_height;e.y+=std::sin(a)*e.speed*dt*2/g_height;}
  if(d<(e.r+16)*2.0f/g_height&&e.touchCd<=0){g_player_hp=std::max(0.0f,g_player_hp-e.touch*(companions[g_companionIndex].behavior==4?.45f:1.0f));e.touchCd=.5f;g_hit_timer=.12f;}
 }
 for(auto&b:bullets){b.x+=b.vx*dt;b.y+=b.vy*dt;b.life-=dt;}
 for(auto&b:bullets)if(b.life>0){if(b.enemy){if(std::hypot(b.x-g_player_x,b.y-g_player_y)<(b.r+16)*2/g_height){g_player_hp=std::max(0.0f,g_player_hp-b.damage*(companions[g_companionIndex].behavior==4?.45f:1.0f));b.life=0;g_hit_timer=.12f;}}
 else {for(auto&e:enemies)if(e.hp>0&&std::hypot(b.x-e.x,b.y-e.y)<(b.r+e.r)*2/g_height){e.hp-=b.damage;b.life=0;break;}if(b.life>0&&boss.active&&std::hypot(b.x-boss.x,b.y-boss.y)<(b.r+boss.r)*2/g_height){boss.hp-=b.damage*(g_secondaryIndex==0?1.0f:.35f);b.life=0;}}}
 std::vector<Enemy> splitChildren;for(auto it=enemies.begin();it!=enemies.end();){if(it->hp<=0){if(it->type==SPLITTER){for(int n=0;n<3&&enemies.size()+splitChildren.size()<80;n++){Enemy child=*it;child.type=SWARM;child.r=7;child.hp=18+g_wave*3;child.speed=105+std::min(g_wave,40)*2;child.x+=rnd(-40,40)*2.0f/g_height;child.y+=rnd(-40,40)*2.0f/g_height;child.touchCd=0;splitChildren.push_back(child);}}it=enemies.erase(it);}else ++it;}enemies.insert(enemies.end(),splitChildren.begin(),splitChildren.end());
 bullets.erase(std::remove_if(bullets.begin(),bullets.end(),[](const Bullet&b){return b.life<=0||std::abs(b.x)>2.5f||std::abs(b.y)>2;}),bullets.end());
 if(boss.active&&boss.hp<=0){boss.active=false;bullets.erase(std::remove_if(bullets.begin(),bullets.end(),[](const Bullet&b){return b.enemy;}),bullets.end());}
 if(g_player_hp<=0){g_player_hp=100;g_wave=1;enemies.clear();bullets.clear();boss.active=false;beginWave();}
 if(g_spawn_left<=0&&enemies.empty()&&!boss.active){g_wave++;beginWave();}
}
}

extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeInit(JNIEnv*,jobject){
 glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glClearColor(.012f,.016f,.04f,1);initGL();g_last=std::chrono::steady_clock::now();beginWave();
 __android_log_print(ANDROID_LOG_INFO,TAG,"Native wave and enemy archetype systems ready");
}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeResize(JNIEnv*,jobject,jint w,jint h,jfloat density){g_width=std::max(1,(int)w);g_height=std::max(1,(int)h);g_density=std::max(.5f,(float)density);glViewport(0,0,g_width,g_height);}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeTouch(JNIEnv*,jobject,jfloat x,jfloat y,jint action){g_touch_x=std::clamp((float)x,0.0f,(float)g_width);g_touch_y=std::clamp((float)y,0.0f,(float)g_height);g_touch_active=action==0||action==1;}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRender(JNIEnv*,jobject){
 auto now=std::chrono::steady_clock::now();float dt=std::chrono::duration<float>(now-g_last).count();g_last=now;update(dt);glClear(GL_COLOR_BUFFER_BIT);if(!g_program||!g_vbo)return;glUseProgram(g_program);
 for(auto&e:enemies){const Def&d=defs[e.type];circle(e.x,e.y,e.r,d.cr,d.cg,d.cb);}
 for(auto&b:bullets)circle(b.x,b.y,b.r,b.enemy?1.0f:.25f,b.enemy?.12f:.92f,b.enemy?.16f:1.0f);
 if(boss.active){circle(boss.x,boss.y,boss.r,1.0f,.12f,.42f);circle(boss.x,boss.y,boss.r*.72f,.22f,.04f,.24f);circle(boss.x,boss.y,boss.r*.22f,1.0f,.55f,.18f);}
 const CompanionDef& activeComp=companions[g_companionIndex];float pcx=g_player_x+std::cos(g_companionAngle)*activeComp.orbit*2/g_height,pcy=g_player_y+std::sin(g_companionAngle)*activeComp.orbit*2/g_height;
 circle(pcx,pcy,9,activeComp.cr,activeComp.cg,activeComp.cb);
 circle(g_player_x,g_player_y,16,g_hit_timer>0?1.0f:.08f,g_hit_timer>0?.22f:.88f,1.0f);
 // Default control matches the original game's joystick-static layout.
 {
  const JoystickGeometry joy=joystickGeometry();
  float ox=0,oy=0;
  if(g_touch_active){ox=std::clamp(g_touch_x-joy.cx,-joy.maxTravel,joy.maxTravel);oy=std::clamp(g_touch_y-joy.cy,-joy.maxTravel,joy.maxTravel);float m=std::hypot(ox,oy);if(m>joy.maxTravel){ox*=joy.maxTravel/m;oy*=joy.maxTravel/m;}}
  const float jx=2.0f*joy.cx/g_width-1.0f;
  const float jy=1.0f-2.0f*joy.cy/g_height;
  circle(jx,jy,joy.size*.5f,.025f,.105f,.145f);
  circle(jx,jy,joy.size*.5f-2.0f*g_density,.012f,.025f,.055f);
  circle(2.0f*(joy.cx+ox)/g_width-1.0f,1.0f-2.0f*(joy.cy+oy)/g_height,
         joy.nub*.5f,.10f,.48f,.58f);
 }
 // Native HUD: ten health pips, updated directly from player health.
 const float hudY=.91f;
 const float hudStart=-((float)g_width/g_height)+24.0f*2.0f/g_height;
 for(int i=0;i<10;i++){
  const bool filled=g_player_hp>(float)i*10.0f;
  circle(hudStart+(float)i*13.0f*2.0f/g_height,hudY,4.5f,
         filled?.12f:.16f,filled?.95f:.20f,filled?.72f:.24f);
 }
 // Boss health is shown as twenty segments while the encounter is active.
 if(boss.active){
  const float totalWidth=220.0f*2.0f/g_height;
  const float left=-totalWidth*.5f;
  for(int i=0;i<20;i++){
   const bool filled=boss.hp>boss.maxHp*(float)i/20.0f;
   circle(left+(float)i*(totalWidth/20.0f)+totalWidth/40.0f,.91f,3.5f,
          filled?1.0f:.18f,filled?.10f:.12f,filled?.32f:.18f);
  }
 }
 glBindBuffer(GL_ARRAY_BUFFER,0);glUseProgram(0);
}
