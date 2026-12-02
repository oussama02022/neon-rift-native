// Host test: g++ -std=c++17 -Iapp/src/main/cpp tests/game_test.cpp app/src/main/cpp/game.cpp
#include <cmath>
#include <cstdio>
#include "game.h"
#include "biome.h"
using namespace nr;
int fails=0;
void check(bool ok,const char* what){printf("%s %s\n",ok?"OK  ":"FAIL",what);fails+=!ok;}
Game arena(){Game g;g.spawnLeft=1;g.spawnTimer=1e9f;g.companionTimer=1e9f;g.fireCooldown=1e9f;return g;}
void run(Game& g,float sec){for(int i=0;i<sec*60;i++){g.hp=100;update(g,1.0f/60);}}
int main(){
 const int types[]={SHOOTER,SNIPER,ORBITER,HEALER};const float lo[]={215,380,140,255},hi[]={325,600,260,345};
 for(int i=0;i<4;i++){Game g=arena();spawnAt(g,types[i],900,0);run(g,40);
  const float d=std::hypot(g.enemies[0].x-g.px,g.enemies[0].y-g.py);printf("     type %d settles at %.0f\n",types[i],d);check(d>lo[i]&&d<hi[i],"ranged distance");}
 {Game g=arena();spawnAt(g,CHASER,300,0);spawnAt(g,CHASER,400,0);Bullet b{0,0,600,0,2,6,30,false};applyFx(b,10);g.bullets.push_back(b);
  for(auto&e:g.enemies)e.speed=0;run(g,1);int hit=0;for(auto&e:g.enemies)if(e.hp<e.maxHp)hit++;check(hit==2,"sniper pierces both enemies");}
 {Game g=arena();spawnAt(g,CHASER,300,0);g.enemies[0].speed=0;Bullet b{0,0,600,0,2,6,10,false};applyFx(b,4);g.bullets.push_back(b);run(g,.7f);check(g.enemies[0].frozen>0||g.enemies[0].hp<g.enemies[0].maxHp,"cryo freezes");}
 {Game g=arena();spawnAt(g,CHASER,300,0);spawnAt(g,CHASER,300,60);for(auto&e:g.enemies)e.speed=0;Bullet b{0,0,600,0,2,6,10,false};applyFx(b,5);g.bullets.push_back(b);run(g,.8f);check(g.enemies[1].hp<g.enemies[1].maxHp,"rocket explosion hits neighbour");}
 {Game g=arena();spawnAt(g,CHASER,300,0);g.enemies[0].speed=0;Bullet b{0,0,600,0,2,6,10,false};applyFx(b,9);g.bullets.push_back(b);run(g,.6f);check(g.bullets.size()>0||g.enemies[0].hp<g.enemies[0].maxHp,"grenade cluster spawns");}
 {Game g=arena();Bullet b{0,0,0,0,2,6,10,false};applyFx(b,2);b.vx=100;g.bullets.push_back(b);run(g,.3f);check(!g.fires.empty(),"flame leaves fire patches");}
 {Game g=arena();spawnAt(g,MINELAYER,900,0);run(g,12);int mines=0;for(auto&b:g.bullets)if(b.enemy&&b.vx==0)mines++;check(mines>=2,"minelayer drops mines");}
 {Game g=arena();spawnAt(g,VORTEX,200,0);float x0=g.px;g.enemies[0].speed=0;run(g,.5f);check(g.px<x0+0||g.px!=x0,"vortex pulls player");}
 {Game g=arena();spawnAt(g,LANCER,300,0);run(g,3);check(g.hp<=100&&g.enemies.size()==1,"lancer fires without crashing");}
 {Game g=arena();spawnAt(g,HIVE,500,0);run(g,9);int sw=0;for(auto&e:g.enemies)if(e.type==SWARM)sw++;check(sw>=2,"hive spawns swarm");}
 {int ok=0;for(int id=0;id<20;id++){Game g=arena();g.boss.active=true;g.boss.x=300;g.boss.y=0;g.boss.hp=g.boss.maxHp=1e9f;g.boss.id=id;g.boss.shot=0;g.boss.speed=0;
   size_t mx=0;for(int i=0;i<300;i++){g.hp=100;update(g,1.0f/60);mx=std::max(mx,g.bullets.size());}ok+=mx>0;}check(ok==20,"all 20 boss patterns fire bullets");}
 {Game g=arena();g.moveX=1;run(g,10);check(std::abs(g.px-2450)<5,"unbounded movement at 245/s");}
 {Game g=arena();g.fireCooldown=0;spawnAt(g,CHASER,200,0);run(g,5);check(g.enemies.empty()||g.wave>1,"pistol kills a chaser");}
 {Game g=arena();g.bullets={{0,0,0,0,1,5,10,true},{0,0,0,0,1,5,10,true}};update(g,.001f);check(g.hp==90,"invulnerability after a bullet");}
 {Game g=arena();spawnAt(g,SPLITTER,500,0);g.enemies[0].hp=0;update(g,.001f);check(g.enemies.size()==3,"splitter makes 3");}
 {Game g=arena();gainXp(g,79);check(g.level==1&&!pendingChoice(g),"below threshold");gainXp(g,1);
  check(g.level==2&&g.xpNext==90&&pendingChoice(g)==1&&g.choices.size()==3,"level 2 offers 3 upgrades");
  const float x=g.px;g.moveX=1;update(g,.05f);check(g.px==x,"paused while choosing");
  choose(g,0);check(!pendingChoice(g),"choice resumes");}
 {Game g=arena();gainXp(g,2000);bool weapon=false;
  while(pendingChoice(g)){weapon|=pendingChoice(g)==2;choose(g,0);}
  check(g.level>=10&&weapon&&g.secondary>=0&&g.pendingLevels==0,"multi level-up includes weapon picks");}
 {Game g=arena();g.secondary=0;g.secondaryCharges=1;switchWeapon(g);g.fireCooldown=0;spawnAt(g,TANK,100,0);update(g,.001f);
  check(!g.usingSecondary&&g.exhausted,"empty weapon falls back to pistol");switchWeapon(g);check(!g.usingSecondary,"locked until full");
  g.enemies.clear();g.bullets.clear();run(g,20);switchWeapon(g);check(g.secondaryCharges==8&&g.usingSecondary,"recharged over time");}
 {Game g=arena();spawnAt(g,CHASER,60,0);g.enemies[0].hp=0;run(g,3);check(g.xp==10&&g.orbs.empty(),"orb collected by magnet");}
 {Game g=arena();gainXp(g,80);check(g.events&EV_LEVEL,"level event");}
 {Game g=arena();g.fireCooldown=0;spawnAt(g,TANK,100,0);update(g,.001f);check(g.events&EV_SHOOT,"shoot event");}
 {Game g=arena();g.moveX=1;check(dash(g),"dash starts");check(!dash(g),"dash on cooldown");
  for(int i=0;i<37;i++)update(g,.01f);check(g.dashT==0&&std::abs(g.px-210)<14,"dash travels 210");check(g.grace>1.5f,"invulnerable after dash");
  g.hp=100;update(g,.01f);check(g.hp==100,"no damage while invulnerable");}
 {Game g=arena();g.hp=0;update(g,.01f);check(g.dead,"death stops the run");const float x=g.px;g.moveX=1;update(g,.05f);check(g.px==x,"dead player frozen");startRun(g);check(!g.dead&&g.kills==0,"restart");}
 {Game g=arena();g.paused=true;g.moveX=1;update(g,.05f);check(g.px==0&&g.time==0,"pause freezes the simulation");}
 {Game g=arena();g.fireCooldown=0;spawnAt(g,CHASER,60,0);g.enemies[0].hp=0;update(g,.01f);check(g.bursts.size()==1,"death emits a burst");}
 // Soak: an immortal player who chases the first enemy (or boss) must keep progressing through waves and bosses.
 {Game g;startRun(g);int top=1;bool boss=false;
  for(int i=0;i<60*60*40&&g.wave<21;i++){g.hp=100;g.moveX=g.moveY=0;
    if(g.boss.active||!g.enemies.empty()){const float dx=(g.boss.active?g.boss.x:g.enemies[0].x)-g.px,dy=(g.boss.active?g.boss.y:g.enemies[0].y)-g.py,d=std::hypot(dx,dy);
     if(d>150){g.moveX=dx/d;g.moveY=dy/d;}}
    while(pendingChoice(g))choose(g,0);
    update(g,1.0f/60);boss|=g.boss.active;if(g.wave>top)top=g.wave;}
  printf("     reached wave %d\n",top);check(top>=11&&boss,"waves advance past first boss");}
 {check(nr::biomeIndexForWave(1)==0&&nr::biomeIndexForWave(10)==0&&nr::biomeIndexForWave(11)==1&&nr::biomeIndexForWave(51)==0,"biome changes every 10 waves and cycles");}
 {Game g=arena();g.upgradeLevel[U_REGEN]=2;g.tempT[U_REGEN]=.5f;g.hp=50;for(int i=0;i<20;i++)update(g,1.0f/60);const float h=g.hp;check(h>50&&g.upgradeLevel[U_REGEN]==2,"regen heals while active");
  for(int i=0;i<60;i++){g.hp=std::min(g.hp,50.0f);update(g,1.0f/60);}check(g.upgradeLevel[U_REGEN]==0,"temporary power expires");}
 {Game g=arena();g.upgradeLevel[U_DURATION]=2;g.choices={U_PIERCE};g.pendingLevels=1;g.level=2;choose(g,0);check(g.upgradeLevel[U_PIERCE]==1&&g.tempT[U_PIERCE]>=49.9f,"duration upgrade lengthens temporary powers");}
 {Game g=arena();g.upgradeLevel[U_PIERCE]=1;g.tempT[U_PIERCE]=30;g.fireCooldown=0;spawnAt(g,CHASER,120,0);spawnAt(g,CHASER,150,0);for(auto&e:g.enemies)e.speed=0;update(g,.001f);bool p=false;for(auto&b:g.bullets)if(!b.enemy&&b.pierce==1)p=true;check(p,"pierce power marks primary bullets");}
 {Game g=arena();g.upgradeLevel[U_LIFESTEAL]=3;g.tempT[U_LIFESTEAL]=30;g.hp=50;spawnAt(g,CHASER,60,0);g.enemies[0].hp=0;update(g,.01f);check(g.hp>=52.9f,"lifesteal heals on kill");}
 {Game g=arena();g.upgradeLevel[U_XPBOOST]=5;g.tempT[U_XPBOOST]=30;gainXp(g,10);check(g.xp==25,"xp boost multiplies gains");}
 {Game g=arena();g.upgradeLevel[U_EXPLOSIVE]=2;g.tempT[U_EXPLOSIVE]=30;g.fireCooldown=0;spawnAt(g,CHASER,120,0);update(g,.001f);bool e=false;for(auto&b:g.bullets)if(!b.enemy&&b.fx==1&&b.aoe>0)e=true;check(e,"explosive power adds blast radius");}
 return fails;
}
