#pragma once
#include <vector>
#include "game_data.h"
// Platform-independent simulation: no JNI or OpenGL here, so it can be tested on a PC.
namespace nr {
struct Enemy { int type; float x,y,hp,maxHp,r,speed,touch,bullet,shot,phase,touchCd,
               healTimer,teleTimer,stateTimer,postTeleport; int state; float frozen=0; };
struct Bullet { float x,y,vx,vy,life,r,damage; bool enemy; int fx=0,pierce=0,bounce=0; float aoe=0,aoeDmg=0; int last=-1,hom=0; };
struct FirePatch { float x,y,r,life,dmg; };
struct Boss { bool active=false; float x=0,y=0,hp=0,maxHp=0,r=52,speed=58,shot=1.5f,spiral=0,touchCd=0; int phase=1,id=0; float burstT=0; int burstLeft=0; };
struct Burst { float x,y,r,g,b,size; };
struct Orb { float x,y,value; };
// Things that happened since the platform layer last cleared Game::events (used for sound).
enum Event { EV_SHOOT=1, EV_HIT=2, EV_ENEMY_DIE=4, EV_XP=8, EV_LEVEL=16, EV_HURT=32, EV_BOSS_SPAWN=64, EV_BOSS_DIE=128 };
struct Game {
 unsigned events=0;
 // The world is unbounded and the camera follows the player, as in the original.
 float viewW=360,viewH=800;
 float px=0,py=0,hp=PLAYER_HP,inv=0,hitFlash=0,fireCooldown=0;
 float dashT=0,dashDx=1,dashDy=0,dashCd=0,grace=0,time=0; int kills=0; bool dead=false,paused=false; std::vector<Burst> bursts; // bursts are for effects only
 float moveX=0,moveY=0; // joystick, length <= 1, +y is down
 int wave=1,spawnLeft=0,waveTotal=0; float spawnTimer=.2f;
 // Secondary weapon: -1 until the first pick at level 5. Charges refill over time.
 int secondary=-1,secondaryCharges=0; float chargeTimer=0; bool usingSecondary=false,exhausted=false;
 int level=1; float xp=0,xpNext=XP_BASE; std::vector<Orb> orbs;
 float maxHp=PLAYER_HP,damageMul=1,speedMul=1,rateMul=1,magnetMul=1,crit=CRIT_CHANCE,critDmg=CRIT_MUL,bulletSize=1;
 int multi=0; int upgradeLevel[UPGRADE_COUNT]={}; float tempT[UPGRADE_COUNT]={};
 // While a choice is pending the simulation is paused.
 int pendingLevels=0; bool weaponPick=false; std::vector<int> choices;
 int companion=1; float companionAngle=0,companionTimer=.6f;
 std::vector<Enemy> enemies; std::vector<Bullet> bullets; std::vector<FirePatch> fires; Boss boss;
};
void startRun(Game& g);
void beginWave(Game& g);
void spawnAt(Game& g,int type,float x,float y);
void applyFx(Bullet& b,int w);
void update(Game& g,float dt);
void gainXp(Game& g,float v);
// 0 = nothing to choose, 1 = upgrade, 2 = secondary weapon. Options are in g.choices.
int pendingChoice(const Game& g);
void choose(Game& g,int index);
void switchWeapon(Game& g);
bool dash(Game& g);
}
