#pragma once
#include <vector>
#include "game_data.h"
// Platform-independent simulation: no JNI or OpenGL here, so it can be tested on a PC.
namespace nr {
struct Enemy { int type; float x,y,hp,maxHp,r,speed,touch,bullet,shot,phase,touchCd,
               healTimer,teleTimer,stateTimer,postTeleport; int state; };
struct Bullet { float x,y,vx,vy,life,r,damage; bool enemy; };
struct Boss { bool active=false; float x=0,y=0,hp=0,maxHp=0,r=52,speed=58,shot=1.5f,spiral=0,touchCd=0; int phase=1,id=0; };
struct Game {
 // The world is unbounded and the camera follows the player, as in the original.
 float viewW=360,viewH=800;
 float px=0,py=0,hp=PLAYER_HP,inv=0,hitFlash=0,fireCooldown=0;
 float moveX=0,moveY=0; // joystick, length <= 1, +y is down
 int wave=1,spawnLeft=0; float spawnTimer=.2f;
 int secondary=0,secondaryCharges=8; float secondaryTimer=2;
 int companion=1; float companionAngle=0,companionTimer=.6f;
 std::vector<Enemy> enemies; std::vector<Bullet> bullets; Boss boss;
};
void startRun(Game& g);
void beginWave(Game& g);
void spawnAt(Game& g,int type,float x,float y);
void update(Game& g,float dt);
}
