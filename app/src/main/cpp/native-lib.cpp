#include <jni.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>
#include <chrono>
#include <random>
#include <cmath>
#include <vector>
#include "game.h"
#include "biome.h"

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
float g_sx=0,g_sy=0; // screen-shake offset in pixels, applied to world drawing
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
 spritePx(id,(x-game.px)*g_density+g_width*.5f+g_sx,(y-game.py)*g_density+g_height*.5f+g_sy,sizeDp*g_density,sizeDp*g_density,angle,r,gr,b,a);
}
// Filled rectangle in world space (dp), centred on (x,y).
void rect(float x,float y,float wDp,float hDp,float r,float gr,float b,float a=1){
 spritePx(SPRITE_WHITE,(x-game.px)*g_density+g_width*.5f+g_sx,(y-game.py)*g_density+g_height*.5f+g_sy,wDp*g_density,hDp*g_density,0,r,gr,b,a);
}
std::mt19937 particleRng{12345};
float prand(float a,float b){return std::uniform_real_distribution<float>(a,b)(particleRng);}
float hash01(int x,int y,int n){unsigned h=(unsigned)(x*374761393)+(unsigned)(y*668265263)+(unsigned)(n*2246822519u);h=(h^(h>>13))*1274126177u;h^=h>>16;return (h&0xffff)/65535.0f;}
// Deep-space backdrop like the original: three parallax star layers, sparkles and soft nebula blobs.
// ---- Biome + screen effects (renderer-side only; the simulation never reads these) ----
struct FxState{
 bool init=false;int idx=0,prev=0;float blend=1,flash=0,shake=0,sx=0,sy=0,damage=0,lowHp=0,levelRing=0,bossBoom=0,time=0;
 nr::Rgb inner{},outer{},star{},accent{},from[4]{};
 int lastKills=0,lastLevel=1;float lastHit=0;bool lastBoss=false;
}fx;
void resetFx(){fx=FxState{};}
void updateFx(float dt){
 const int want=nr::biomeIndexForWave(game.wave);
 const nr::BiomeDef&b=nr::BIOMES[want];
 if(!fx.init){fx.init=true;fx.idx=fx.prev=want;fx.blend=1;fx.inner=b.inner;fx.outer=b.outer;fx.star=b.star;fx.accent=b.accent;
  fx.lastKills=game.kills;fx.lastLevel=game.level;fx.lastBoss=game.boss.active;fx.lastHit=game.hitFlash;}
 if(want!=fx.idx){fx.from[0]=fx.inner;fx.from[1]=fx.outer;fx.from[2]=fx.star;fx.from[3]=fx.accent;fx.prev=fx.idx;fx.idx=want;fx.blend=0;fx.flash=1;}
 if(fx.blend<1){fx.blend=std::min(1.0f,fx.blend+dt/nr::BIOME_TRANSITION);
  fx.inner=nr::mixRgb(fx.from[0],b.inner,fx.blend);fx.outer=nr::mixRgb(fx.from[1],b.outer,fx.blend);
  fx.star=nr::mixRgb(fx.from[2],b.star,fx.blend);fx.accent=nr::mixRgb(fx.from[3],b.accent,fx.blend);}
 fx.time=game.time;
 // Shake and flashes are triggered by comparing game state between frames.
 if(game.hitFlash>fx.lastHit+.01f){fx.shake=std::max(fx.shake,5.0f);fx.damage=1;}
 if(game.kills>fx.lastKills)fx.shake=std::max(fx.shake,std::min(3.0f,.6f*(game.kills-fx.lastKills)+1));
 if(game.level>fx.lastLevel)fx.levelRing=1;
 if(fx.lastBoss&&!game.boss.active){fx.shake=14;fx.bossBoom=1;}
 fx.lastKills=game.kills;fx.lastLevel=game.level;fx.lastBoss=game.boss.active;fx.lastHit=game.hitFlash;
 fx.flash=std::max(0.0f,fx.flash-dt*.8f);fx.damage=std::max(0.0f,fx.damage-dt*3.0f);
 fx.levelRing=std::max(0.0f,fx.levelRing-dt*1.4f);fx.bossBoom=std::max(0.0f,fx.bossBoom-dt*1.2f);
 fx.shake*=std::exp(-dt*9.0f);
 g_sx=fx.shake>.05f?prand(-1,1)*fx.shake*g_density*.5f:0;g_sy=fx.shake>.05f?prand(-1,1)*fx.shake*g_density*.5f:0;
 fx.lowHp=game.hp<35?(1-game.hp/35.0f)*(.55f+.45f*std::sin(fx.time*6.0f)):0;
}
float frac1(float v){return v-std::floor(v);}
void tintBand(float y0,float y1,nr::Rgb c){ // full-width horizontal band, opaque
 spritePx(SPRITE_WHITE,g_width*.5f,(y0+y1)*.5f,(float)g_width+2,(y1-y0)+1,0,c.r,c.g,c.b,1);
}
void drawLandmark(const nr::BiomeDef&b,float a){
 if(a<=.02f)return;
 const float H=(float)g_height,r=b.lmR*H*.5f,x=b.lmX*g_width-game.px*.01f*g_density,y=b.lmY*H-game.py*.01f*g_density+r*.35f;
 const nr::Rgb c=b.lmCol;
 glBlendFunc(GL_ONE,GL_ONE);
 spritePx(SPRITE_GLOW,x,y,r*(b.lm==nr::Landmark::Sun?5.2f:3.6f),r*(b.lm==nr::Landmark::Sun?5.2f:3.6f),0,c.r,c.g,c.b,a*.35f);
 glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
 const auto toNdc=[&](float px,float py,float rad,float cr,float cg,float cb){circle(2*px/g_width-1,1-2*py/g_height,rad,cr*a,cg*a,cb*a);};
 switch(b.lm){
  case nr::Landmark::Sun:toNdc(x,y,r,c.r,c.g*.9f,c.b*.7f);break;
  case nr::Landmark::Moon:toNdc(x,y,r,c.r*.8f,c.g*.8f,c.b*.8f);toNdc(x+r*.3f,y-r*.2f,r*.18f,c.r*.5f,c.g*.5f,c.b*.5f);break;
  case nr::Landmark::Planet:toNdc(x,y,r,fx.inner.r*.65f+c.r*.35f,fx.inner.g*.65f+c.g*.35f,fx.inner.b*.65f+c.b*.35f);toNdc(x+r*.25f,y+r*.2f,r*.75f,.02f,.02f,.04f);
   glBlendFunc(GL_ONE,GL_ONE);spritePx(SPRITE_GLOW,x,y,r*3.4f,r,-.35f,c.r,c.g,c.b,a*.45f);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);break;
  case nr::Landmark::Hole:
   glBlendFunc(GL_ONE,GL_ONE);spritePx(SPRITE_GLOW,x,y,r*3.2f,r*1.1f,-.25f,c.r,c.g,c.b,a*.6f);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
   toNdc(x,y,r*.62f,.01f,0,.02f);break;
 }
}
void biomeBackdrop(){
 // vertical gradient inner (top) -> outer (bottom)
 const int bands=16;
 for(int i=0;i<bands;i++){const float t=(i+.5f)/bands;tintBand(g_height*i/bands,g_height*(i+1)/bands,nr::mixRgb(fx.inner,fx.outer,t));}
 glBlendFunc(GL_ONE,GL_ONE);
 spritePx(SPRITE_GLOW,g_width*.5f,g_height*.45f,g_width*1.6f,g_height*1.2f,0,fx.accent.r,fx.accent.g,fx.accent.b,.10f);
 glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
 if(fx.blend<1)drawLandmark(nr::BIOMES[fx.prev],1-fx.blend);
 drawLandmark(nr::BIOMES[fx.idx],fx.blend);
}
void biomeMotes(){
 const nr::BiomeDef&b=nr::BIOMES[fx.idx];const float t=fx.time,W=(float)g_width,H=(float)g_height,d=g_density;
 glBlendFunc(GL_ONE,GL_ONE);
 for(int i=0;i<b.moteCount;i++){
  const float u0=hash01(i,3,1),v0=hash01(i,3,2),an=hash01(i,3,3)*2*PI,sz=(1.2f+2.0f*hash01(i,3,4))*d,ph=hash01(i,3,5)*6.28f+t*1.6f;
  float u=u0,v=v0,a=.3f*(.65f+.35f*std::sin(ph)),m=1;
  switch(b.mote){
   case nr::Mote::Drift:u=frac1(u0+std::cos(an)*b.moteSpeed*.05f*t);v=frac1(v0+std::sin(an)*b.moteSpeed*.05f*t);break;
   case nr::Mote::Rise:v=frac1(v0-b.moteSpeed*.09f*t);u=frac1(u0+std::sin(ph)*.02f);break;
   case nr::Mote::Fall:v=frac1(v0+b.moteSpeed*.08f*t);u=frac1(u0+std::sin(ph*.7f)*.03f);break;
   case nr::Mote::Pulse:u=frac1(u0+std::cos(an)*b.moteSpeed*.02f*t);v=frac1(v0+std::sin(an)*b.moteSpeed*.02f*t);m=1+.6f*std::sin(ph);a=.12f+.22f*(.5f+.5f*std::sin(ph));break;
   case nr::Mote::Orbit:{const float ang=an+t*b.moteSpeed*.5f,rad=.08f+.34f*hash01(i,3,6);u=.5f+std::cos(ang)*rad*1.2f;v=.5f+std::sin(ang)*rad*.9f;}break;
  }
  const float size=sz*4*m;
  spritePx(SPRITE_GLOW,u*W,v*H,size,size,0,fx.accent.r,fx.accent.g,fx.accent.b,a*1.2f);
 }
 glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
}
void screenFx(){ // flashes drawn over the world, under the HUD
 glBlendFunc(GL_ONE,GL_ONE);
 const float W=(float)g_width,H=(float)g_height;
 if(fx.flash>.01f)spritePx(SPRITE_WHITE,W*.5f,H*.5f,W,H,0,fx.accent.r,fx.accent.g,fx.accent.b,fx.flash*.4f);
 const float dmg=std::min(.7f,fx.damage*.45f+fx.lowHp*.35f);
 if(dmg>.01f){ // red vignette from four edge glows
  spritePx(SPRITE_GLOW,W*.5f,-H*.05f,W*1.5f,H*.45f,0,1,.05f,.08f,dmg);spritePx(SPRITE_GLOW,W*.5f,H*1.05f,W*1.5f,H*.45f,0,1,.05f,.08f,dmg);
  spritePx(SPRITE_GLOW,-W*.05f,H*.5f,W*.45f,H*1.5f,0,1,.05f,.08f,dmg);spritePx(SPRITE_GLOW,W*1.05f,H*.5f,W*.45f,H*1.5f,0,1,.05f,.08f,dmg);}
 if(fx.levelRing>.01f){const float k=1-fx.levelRing,sz=(60+420*k)*g_density;
  spritePx(SPRITE_GLOW,W*.5f+g_sx,H*.5f+g_sy,sz,sz,0,1,.82f,.4f,fx.levelRing*.6f);}
 if(fx.bossBoom>.01f)spritePx(SPRITE_WHITE,W*.5f,H*.5f,W,H,0,1,.55f,.25f,fx.bossBoom*.35f);
 glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
}
void background(){
 biomeBackdrop();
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
   const float cr=fx.star.r*(.7f+.3f*tint),cg=fx.star.g*(.7f+.3f*tint),cb=fx.star.b*(.7f+.3f*tint);
   if(li==0){glBlendFunc(GL_ONE,GL_ONE);spritePx(SPRITE_GLOW,px,py,L.size*g_density,L.size*g_density,0,fx.accent.r*.35f,fx.accent.g*.35f+.1f*tint,fx.accent.b*.35f+.1f*tint,L.alpha);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);}
   else if(L.sparkle)spritePx(SPRITE_STAR,px,py,L.size*g_density,L.size*g_density,0,cr,cg,cb,L.alpha*(.6f+.4f*hash01(cx,cy,k+400)));
   else spritePx(SPRITE_GLOW,px,py,(2+3*hash01(cx,cy,k+500))*g_density,(2+3*hash01(cx,cy,k+500))*g_density,0,cr,cg,cb,L.alpha*(.4f+.6f*hash01(cx,cy,k+600)));
  }
  li++;
 }
}
struct Particle{float x,y,vx,vy,life,maxLife,size,r,g,b;};
std::vector<Particle> particles;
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
 circle((x-game.px)*2/game.viewW+2*g_sx/g_width,-(y-game.py)*2/game.viewH-2*g_sy/g_height,radiusDp*g_density,r,gr,b);
}
void render(){
 background();biomeMotes();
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
 screenFx();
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
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRestart(JNIEnv*,jobject){nr::startRun(game);particles.clear();resetFx();}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativePause(JNIEnv*,jobject,jint on){game.paused=on!=0;}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeSwitchWeapon(JNIEnv*,jobject){nr::switchWeapon(game);}
extern "C" JNIEXPORT void JNICALL Java_com_oussama_neonrift_NativeGameView_nativeRender(JNIEnv*,jobject){
 const auto now=std::chrono::steady_clock::now();const float dt=std::chrono::duration<float>(now-g_last).count();g_last=now;
 steer();if(started){nr::update(game,dt);updateParticles(game.paused?0.0f:std::min(dt,.05f));updateFx(game.paused?0.0f:std::min(dt,.05f));}
 glClear(GL_COLOR_BUFFER_BIT);if(!g_program||!g_vbo)return;glUseProgram(g_program);render();
 glBindBuffer(GL_ARRAY_BUFFER,0);glUseProgram(0);
}
