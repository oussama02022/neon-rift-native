// Host test: g++ -std=c++17 -Iapp/src/main/cpp tests/game_test.cpp app/src/main/cpp/game.cpp
#include <cmath>
#include <cstdio>
#include "game.h"
using namespace nr;
int fails=0;
void check(bool ok,const char* what){printf("%s %s\n",ok?"OK  ":"FAIL",what);fails+=!ok;}
Game arena(){Game g;g.spawnLeft=1;g.spawnTimer=1e9f;g.secondaryTimer=1e9f;g.companionTimer=1e9f;g.fireCooldown=1e9f;return g;}
void run(Game& g,float sec){for(int i=0;i<sec*60;i++){g.hp=100;update(g,1.0f/60);}}
int main(){
 const int types[]={SHOOTER,SNIPER,ORBITER,HEALER};const float lo[]={215,380,140,255},hi[]={325,600,260,345};
 for(int i=0;i<4;i++){Game g=arena();spawnAt(g,types[i],900,0);run(g,40);
  const float d=std::hypot(g.enemies[0].x-g.px,g.enemies[0].y-g.py);printf("     type %d settles at %.0f\n",types[i],d);check(d>lo[i]&&d<hi[i],"ranged distance");}
 {Game g=arena();g.moveX=1;run(g,10);check(std::abs(g.px-2450)<5,"unbounded movement at 245/s");}
 {Game g=arena();g.fireCooldown=0;spawnAt(g,CHASER,200,0);run(g,5);check(g.enemies.empty()||g.wave>1,"pistol kills a chaser");}
 {Game g=arena();g.bullets={{0,0,0,0,1,5,10,true},{0,0,0,0,1,5,10,true}};update(g,.001f);check(g.hp==90,"invulnerability after a bullet");}
 {Game g=arena();spawnAt(g,SPLITTER,500,0);g.enemies[0].hp=0;update(g,.001f);check(g.enemies.size()==3,"splitter makes 3");}
 // Soak: an immortal player who chases the first enemy (or boss) must keep progressing through waves and bosses.
 {Game g;startRun(g);int top=1;bool boss=false;
  for(int i=0;i<60*60*40&&g.wave<21;i++){g.hp=100;g.moveX=g.moveY=0;
    if(g.boss.active||!g.enemies.empty()){const float dx=(g.boss.active?g.boss.x:g.enemies[0].x)-g.px,dy=(g.boss.active?g.boss.y:g.enemies[0].y)-g.py,d=std::hypot(dx,dy);
     if(d>150){g.moveX=dx/d;g.moveY=dy/d;}}
    update(g,1.0f/60);boss|=g.boss.active;if(g.wave>top)top=g.wave;}
  printf("     reached wave %d\n",top);check(top>=11&&boss,"waves advance past first boss");}
 return fails;
}
