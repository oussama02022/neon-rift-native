#include "game.h"
#include <algorithm>
#include <cmath>
#include <random>

namespace nr {
namespace {
std::mt19937 rng{std::random_device{}()};
float rnd(float a,float b){return std::uniform_real_distribution<float>(a,b)(rng);}
void damagePlayer(Game& g,float d,bool touch){
 if(g.grace>0)return;
 if(!touch&&g.inv>0)return;
 if(companions[g.companion].behavior==4)d*=.45f;
 g.hp=std::max(0.0f,g.hp-d);g.hitFlash=.15f;g.events|=EV_HURT;
 if(!touch)g.inv=.5f;
}
int maxRanged(int w){if(w<4)return 0;if(w<10)return 1;if(w<22)return 2;if(w<40)return 3;return 3+(w-40)/12;}
int pickType(Game& g){
 int ranged=0;for(auto&e:g.enemies)if(ENEMIES[e.type].ranged)ranged++;
 std::vector<int> pool;
 if(ranged<maxRanged(g.wave)&&rnd(0,1)<.15f)
  for(int i=0;i<TYPE_COUNT;i++)if(ENEMIES[i].ranged&&ENEMIES[i].unlock<=g.wave)pool.push_back(i);
 if(pool.empty())
  for(int i=0;i<TYPE_COUNT;i++)if(!ENEMIES[i].ranged&&ENEMIES[i].unlock<=g.wave)
   for(int n=0;n<ENEMIES[i].weight;n++)pool.push_back(i);
 return pool[std::uniform_int_distribution<int>(0,(int)pool.size()-1)(rng)];
}
void spawnEnemy(Game& g){
 const int type=pickType(g);
 const float rad=std::max(g.viewW,g.viewH)*.62f+80,a=rnd(0,2*PI);
 if(type==SWARM){const int n=3+g.wave/10;for(int i=0;i<n;i++){const float aa=a+rnd(-.5f,.5f),rr=rad+rnd(-40,40);spawnAt(g,type,g.px+std::cos(aa)*rr,g.py+std::sin(aa)*rr);}}
 else spawnAt(g,type,g.px+std::cos(a)*rad,g.py+std::sin(a)*rad);
}
void enemyShoot(Game& g,const Enemy& e,float c,float s,float speed,float r){g.bullets.push_back({e.x,e.y,c*speed,s*speed,3,r,e.bullet,true});}
void updateEnemy(Game& g,Enemy& e,float dt){
 float dx=g.px-e.x,dy=g.py-e.y,d=std::max(.001f,std::hypot(dx,dy)),c=dx/d,s=dy/d,a=std::atan2(dy,dx),sp=e.speed*(e.frozen>0?.4f:1.f);
 if(e.postTeleport>0){
  e.postTeleport-=dt;if(d<200){e.x-=c*sp*.4f*dt;e.y-=s*sp*.4f*dt;}
  if(e.postTeleport<=0)e.shot=.8f;
  return;
 }
 e.touchCd=std::max(0.0f,e.touchCd-dt);
 if(d<e.r+PLAYER_R){
  if(e.touchCd<=0){damagePlayer(g,e.touch,true);e.touchCd=.5f;}
  e.x-=c*180*dt;e.y-=s*180*dt;
  if(e.type==BOMBER){damagePlayer(g,25+g.wave*2,false);e.hp=0;}
  return;
 }
 auto move=[&](float cx,float cy,float v){e.x+=cx*v*dt;e.y+=cy*v*dt;};
 auto keep=[&](float nearD,float farD){if(d>farD)move(c,s,sp);else if(d<nearD)move(c,s,-sp);};
 auto side=[&](float v){move(std::cos(a+PI/2),std::sin(a+PI/2),v);};
 switch(e.type){
  case SHOOTER:keep(220,320);e.shot-=dt;if(e.shot<=0){e.shot=1.9f;enemyShoot(g,e,c,s,280,6);}break;
  case SNIPER:keep(420,560);side(std::sin(e.phase*2)*sp*.6f);e.phase+=dt;e.shot-=dt;if(e.shot<=0){e.shot=2.4f;enemyShoot(g,e,c,s,520,5);}break;
  case ORBITER:keep(150,210);side(sp*.7f);e.shot-=dt;if(e.shot<=0){e.shot=1.6f;enemyShoot(g,e,c,s,260,5);}break;
  case HEALER:keep(260,340);e.healTimer-=dt;if(e.healTimer<=0){e.healTimer=3;for(auto&o:g.enemies)if(&o!=&e&&o.hp>0&&std::hypot(o.x-e.x,o.y-e.y)<200)o.hp=std::min(o.maxHp,o.hp+25+g.wave*2);}break;
  case MINELAYER:keep(200,300);side(sp*.5f);e.shot-=dt;if(e.shot<=0){e.shot=3;g.bullets.push_back({e.x,e.y,0,0,8,9,e.bullet,true});}break;
  case VORTEX:move(c,s,sp);if(d<260){g.px-=c*90*dt;g.py-=s*90*dt;}break;
  case LANCER:keep(240,360);e.shot-=dt;if(e.shot<=0){e.shot=2.2f;enemyShoot(g,e,c,s,700,4);}break;
  case HIVE:move(c,s,sp);e.shot-=dt;if(e.shot<=0){e.shot=4;int n=0;for(auto&o:g.enemies)if(o.type==SWARM&&std::hypot(o.x-e.x,o.y-e.y)<300)n++;if(n<8)for(int i=0;i<2;i++)spawnAt(g,SWARM,e.x+rnd(-15,15),e.y+rnd(-15,15));}break;
  case BERSERKER:{const float rage=1+(1-std::max(0.0f,e.hp/e.maxHp))*1.1f;move(c,s,std::min(sp*rage,MAX_ENEMY_SPEED*1.3f));}break;
  case BOMBER:if(d>e.r+PLAYER_R+15)move(c,s,sp);else{damagePlayer(g,25+g.wave*2,false);e.hp=0;}break;
  case GHOST:e.teleTimer-=dt;if(e.teleTimer<=0&&d>160){e.teleTimer=3.5f;const float ta=rnd(0,2*PI),tr=rnd(150,240);e.x=g.px+std::cos(ta)*tr;e.y=g.py+std::sin(ta)*tr;e.postTeleport=2;e.shot=std::max(e.shot,1.5f);}else move(c,s,sp);break;
  case DASHER:
   e.stateTimer-=dt;
   if(e.state==0){move(c,s,sp*.6f);if(d<260&&e.stateTimer<=0){e.state=1;e.stateTimer=.4f;}}
   else if(e.state==1){if(e.stateTimer<=0){e.state=2;e.stateTimer=.35f;}}
   else{move(c,s,sp*3);if(e.stateTimer<=0){e.state=0;e.stateTimer=1.2f;}}
   break;
  default:move(c,s,sp);
 }
}
// Draw up to three distinct entries from a pool.
std::vector<int> draw3(std::vector<int> pool){
 std::shuffle(pool.begin(),pool.end(),rng);if(pool.size()>3)pool.resize(3);return pool;
}
void offer(Game& g){
 std::vector<int> pool;
 if(g.weaponPick){for(int i=0;i<12;i++)if(i!=g.secondary)pool.push_back(i);}
 else for(int i=0;i<UPGRADE_COUNT;i++)if(g.upgradeLevel[i]<UPGRADE_MAX[i])pool.push_back(i);
 g.choices=draw3(pool);
}
// Opens the next level-up if one is waiting and has something to offer.
void nextChoice(Game& g){
 g.choices.clear();
 while(g.pendingLevels>0){offer(g);if(!g.choices.empty())return;g.pendingLevels--;}
}
// Nearest living enemy that is on screen, or -1.
int nearestVisible(const Game& g){
 int best=-1;float bd=1e12f;
 for(int i=0;i<(int)g.enemies.size();i++){const Enemy&e=g.enemies[i];const float dx=e.x-g.px,dy=e.y-g.py;
  if(e.hp<=0||std::abs(dx)>g.viewW/2+e.r||std::abs(dy)>g.viewH/2+e.r)continue;
  if(dx*dx+dy*dy<bd){bd=dx*dx+dy*dy;best=i;}}
 return best;
}
// Secondary weapon effects: 1 explode, 2 freeze, 3 chain, 4 cluster, 5 homing, 6 bounce, 7 fire trail.
}
void applyFx(Bullet&b,int w){
 switch(w){
  case 2:b.fx=7;break;                                   // flame leaves fire
  case 3:b.fx=0;b.pierce=999;break;                      // railgun pierces
  case 4:b.fx=2;break;                                   // cryo freezes
  case 5:b.fx=1;b.aoe=90;b.aoeDmg=45;break;              // rocket explodes
  case 6:b.fx=6;b.pierce=999;b.bounce=8;break;           // disc bounces
  case 7:b.fx=3;b.bounce=5;break;                        // chain jumps
  case 8:b.fx=5;b.aoe=50;b.aoeDmg=18;break;              // swarm homes + small blast
  case 9:b.fx=4;break;                                   // grenade cluster
  case 10:b.pierce=999;break;                            // sniper pierces
  case 11:b.fx=1;b.pierce=999;b.aoe=300;b.aoeDmg=150;break; // rift blast
 }
}
namespace {
void explode(Game&g,float x,float y,float r,float dmg,bool freeze=false){
 for(auto&e:g.enemies)if(e.hp>0&&std::hypot(e.x-x,e.y-y)<r+e.r){e.hp-=dmg;if(freeze)e.frozen=2;}
 if(g.boss.active&&std::hypot(g.boss.x-x,g.boss.y-y)<r+g.boss.r)g.boss.hp-=dmg;
 g.bursts.push_back({x,y,1,.6f,.2f,r*.5f});g.events|=EV_HIT;
}
// Boss attack patterns, one per boss (ported from js/entities/boss.js).
constexpr int BOSS_PAT[20]={0,1,2,3,4,5,6,7,8,9,2,3,12,5,1,15,12,8,15,19};
constexpr float BOSS_DMG[20]={12,12,13,11,13,12,14,14,14,13,13,13,14,13,15,15,14,15,15,15};
void bossShot(Game&g,float a,float sp,float r=6){g.bullets.push_back({g.boss.x,g.boss.y,std::cos(a)*sp,std::sin(a)*sp,3.2f,r,BOSS_DMG[g.boss.id%20],true});}
void bossRadial(Game&g,int n,float sp=230,float off=0){for(int k=0;k<n;k++)bossShot(g,off+2*PI*k/n,sp);}
void bossAimed(Game&g,int n,float spread,float sp=330){const float aim=std::atan2(g.py-g.boss.y,g.px-g.boss.x);for(int k=0;k<n;k++)bossShot(g,aim+(k-(n-1)/2.0f)*spread,sp);}
void bossVolley(Game&g){const int p=g.boss.phase;bossAimed(g,p==3?9:7,.11f);bossRadial(g,p==3?24:16);}
void bossAttack(Game&g){
 Boss&b=g.boss;const int p=b.phase;int pat=BOSS_PAT[b.id%20];const float aggr=1+(p-1)*.15f;
 if(pat==19){static const int f[4]={0,15,4,6};pat=f[(int)rnd(0,3.99f)];}
 switch(pat){
  case 0:bossRadial(g,p==3?16:(p==2?12:8));b.shot=1.9f/aggr;break;
  case 1:bossAimed(g,p==3?8:(p==2?6:4),.12f);b.burstLeft=2;b.burstT=.15f;b.shot=2.6f/aggr;break;
  case 2:{b.spiral+=.7f;const int arms=p==3?5:4;for(int k=0;k<arms;k++)bossShot(g,b.spiral+2*PI*k/arms,330);b.shot=.4f/aggr;break;}
  case 3:{const int n=p==3?20:(p==2?16:12),gap=2+(int)rnd(0,n-4-.01f);const float aim=std::atan2(g.py-b.y,g.px-b.x);for(int k=0;k<n;k++){if(k>=gap&&k<gap+4)continue;bossShot(g,aim+(k-(n-1)/2.0f)*.15f,260);}b.shot=2.0f/aggr;break;}
  case 4:{for(int k=0;k<4;k++)bossShot(g,k*PI/2+b.spiral,300);bossRadial(g,(p==3?12:(p==2?8:4))+4);bossAimed(g,p==3?7:(p==2?5:3),.14f);b.shot=1.5f/aggr;break;}
  case 5:{const int n=p==3?24:(p==2?20:16);bossRadial(g,n,p==3?280:(p==2?260:240));b.shot=3.2f/aggr;break;}
  case 6:{b.spiral+=.35f;for(int k=0;k<2;k++){bossShot(g,b.spiral+k*PI,260);bossShot(g,b.spiral+k*PI+.5f,260);}b.shot=.15f/aggr;break;}
  case 7:{b.spiral-=.5f;const int arms=p==3?4:3;for(int k=0;k<arms;k++)bossShot(g,b.spiral+2*PI*k/arms+PI,280);b.shot=.15f/aggr;break;}
  case 8:{const float base=std::atan2(g.py-b.y,g.px-b.x);for(int k=0;k<4;k++)for(int j=0;j<6;j++){const float a=base+k*PI/2+.12f;g.bullets.push_back({b.x-std::cos(a)*16*j,b.y-std::sin(a)*16*j,std::cos(a)*400,std::sin(a)*400,3.2f,6,BOSS_DMG[b.id%20],true});}b.shot=2.8f/aggr;break;}
  case 9:bossRadial(g,p==3?20:(p==2?16:12));bossAimed(g,p==3?7:5,.12f);b.shot=2.4f/aggr;break;
  case 12:{const float a=rnd(0,2*PI),r=rnd(200,280);b.x=g.px+std::cos(a)*r;b.y=g.py+std::sin(a)*r;g.bursts.push_back({b.x,b.y,1,1,1,40});bossVolley(g);b.burstLeft=p==3?2:1;b.burstT=.5f;b.shot=2.5f/aggr;break;}
  case 15:{const int n=p==3?12:(p==2?9:6);bossAimed(g,n,.2f,260);bossRadial(g,p==3?16:10);b.shot=1.5f/aggr;break;}
  default:bossRadial(g,8);b.shot=2;
 }
}
void fire(Game& g){
 const int best=nearestVisible(g);
 if(best<0&&!g.boss.active)return;
 const float tx=best>=0?g.enemies[best].x:g.boss.x,ty=best>=0?g.enemies[best].y:g.boss.y;
 const float aim=std::atan2(ty-g.py,tx-g.px);
 if(g.fireCooldown>0)return;
 const float dist=std::hypot(tx-g.px,ty-g.py);
 if(!g.usingSecondary){
  if(dist>PISTOL_RANGE)return;
  const int count=1+g.multi;
  for(int i=0;i<count;i++){
   const float a=aim+(i-(count-1)/2.0f)*.12f,c=std::cos(a),s=std::sin(a);const bool crit=rnd(0,1)<g.crit;
   Bullet nb{g.px+c*18,g.py+s*18,c*PISTOL_SPEED,s*PISTOL_SPEED,PISTOL_LIFE,(crit?6:PISTOL_R)*g.bulletSize,PISTOL_DMG*g.damageMul*(crit?g.critDmg:1),false};
   nb.pierce=g.upgradeLevel[U_PIERCE];nb.hom=g.upgradeLevel[U_HOMING];
   if(const int ex=g.upgradeLevel[U_EXPLOSIVE]){nb.fx=1;nb.aoe=55+8.0f*ex;nb.aoeDmg=nb.damage*(.3f+.1f*ex);}
   g.bullets.push_back(nb);
  }
  g.fireCooldown=std::max(.2f,PISTOL_INTERVAL/g.rateMul);g.events|=EV_SHOOT;
 }else{
  const WeaponDef&w=weapons[g.secondary];
  if(dist>w.speed*w.life*.92f)return;
  for(int k=0;k<w.pellets;k++){const float a=aim+(w.pellets==1?0:(k-(w.pellets-1)*.5f)*w.spread/(w.pellets-1));
   Bullet nb{g.px,g.py,std::cos(a)*w.speed,std::sin(a)*w.speed,w.life,w.radius,w.damage,false};applyFx(nb,g.secondary);nb.pierce+=g.upgradeLevel[U_PIERCE];nb.hom=g.upgradeLevel[U_HOMING];g.bullets.push_back(nb);}
  g.fireCooldown=w.interval;g.events|=EV_SHOOT;
  if(--g.secondaryCharges<=0){g.usingSecondary=false;g.exhausted=true;}
 }
}
}

void spawnAt(Game& g,int type,float x,float y){
 if((int)g.enemies.size()>=MAX_ENEMIES)return;
 const EnemyDef&d=ENEMIES[type];const float hp=d.hp+g.wave*d.hpW;
 const float speed=std::min(d.speed+std::min(g.wave,40)*d.spW,MAX_ENEMY_SPEED);
 g.enemies.push_back({type,x,y,hp,hp,d.r,speed,d.touch,d.bullet,rnd(.6f,1.6f),rnd(0,2*PI),0,rnd(2,3.5f),rnd(2.5f,5),0,0,0});
}
void beginWave(Game& g){if(g.wave%10==0)g.events|=EV_BOSS_SPAWN;g.spawnLeft=(g.wave%10==0)?0:std::min(8+g.wave*2,80);g.spawnTimer=.2f;g.waveTotal=g.wave%10==0?1:g.spawnLeft;if(g.wave%5==0)g.hp=g.maxHp;if(g.wave%10==0){float a=rnd(0,2*PI),rad=std::max(g.viewW,g.viewH)*1.1f;float far=rad;g.boss={true,g.px+std::cos(a)*far,g.py+std::sin(a)*far,(600+g.wave*90)*1.25f,(600+g.wave*90)*1.25f,static_cast<float>(52+std::min(20,g.wave/10)),58.0f,1.5f,0,0,1,(g.wave/10-1)%20};}}

void gainXp(Game& g,float v){
 g.xp+=v*(1+.3f*g.upgradeLevel[U_XPBOOST]);
 while(g.xp>=g.xpNext){
  g.xp-=g.xpNext;
  g.xpNext=g.level<XP_LINEAR_AFTER?std::floor(g.xpNext*XP_MULT):g.xpNext+XP_LINEAR_STEP;
  g.level++;g.pendingLevels++;g.events|=EV_LEVEL;
 }
 if(g.choices.empty()&&!g.weaponPick)nextChoice(g);
}
int pendingChoice(const Game& g){return g.choices.empty()?0:(g.weaponPick?2:1);}
void choose(Game& g,int index){
 if(index<0||index>=(int)g.choices.size())return;
 const int c=g.choices[index];
 if(g.weaponPick){
  g.secondary=c;g.secondaryCharges=weapons[c].charges;g.chargeTimer=0;g.exhausted=false;g.usingSecondary=false;
  g.weaponPick=false;nextChoice(g);return;
 }
 g.upgradeLevel[c]++;
 if(UPGRADE_TEMP[c])g.tempT[c]=TEMP_BASE_DURATION+TEMP_DURATION_STEP*g.upgradeLevel[U_DURATION];
 switch(c){
  case U_RATE:g.rateMul+=.25f;break;
  case U_DAMAGE:g.damageMul=std::min(3.8f,g.damageMul+.2f);break;
  case U_SPEED:g.speedMul=std::min(2.5f,g.speedMul+.1f);break;
  case U_HP:g.maxHp=std::min(500.0f,g.maxHp+15);g.hp=std::min(g.maxHp,g.hp+15);break;
  case U_MULTI:g.multi=std::min(3,g.multi+1);break;
  case U_MAGNET:g.magnetMul=std::min(12.0f,g.magnetMul+.5f);break;
  case U_CRIT:g.crit=std::min(.75f,g.crit+.065f);break;
  case U_CRITDMG:g.critDmg=std::min(4.5f,g.critDmg+.2f);break;
  case U_GIANT:g.bulletSize*=1.35f;g.damageMul=std::min(3.8f,g.damageMul+.05f);break;
 }
 g.pendingLevels--;
 // Every fifth level also offers a secondary weapon.
 const int reached=g.level-g.pendingLevels;
 if(reached%5==0){g.weaponPick=true;offer(g);return;}
 nextChoice(g);
}
bool dash(Game& g){
 if(g.dead||g.dashCd>0||g.dashT>0)return false;
 const float m=std::hypot(g.moveX,g.moveY);
 if(m>.1f){g.dashDx=g.moveX/m;g.dashDy=g.moveY/m;}
 g.dashT=DASH_TIME;g.dashCd=DASH_COOLDOWN;g.grace=DASH_INVULN;return true;
}
void switchWeapon(Game& g){
 if(g.usingSecondary){g.usingSecondary=false;return;}
 if(g.secondary>=0&&g.secondaryCharges>0&&!g.exhausted){g.usingSecondary=true;g.fireCooldown=0;}
}

void startRun(Game& g){const float w=g.viewW,h=g.viewH;g=Game{};g.viewW=w;g.viewH=h;beginWave(g);}

void update(Game& g,float dt){
 if(pendingChoice(g)||g.dead||g.paused)return;
 dt=std::clamp(dt,0.0f,.05f);
 g.time+=dt;g.dashCd=std::max(0.0f,g.dashCd-dt);g.grace=std::max(0.0f,g.grace-dt);
 if(g.dashT>0){
  const float p=1-g.dashT/DASH_TIME,v=DASH_DIST/DASH_TIME*3*(1-p)*(1-p);
  g.px+=g.dashDx*v*dt;g.py+=g.dashDy*v*dt;g.dashT=std::max(0.0f,g.dashT-dt);
 }else{
  g.px+=g.moveX*PLAYER_SPEED*g.speedMul*dt;g.py+=g.moveY*PLAYER_SPEED*g.speedMul*dt;
 }
 if(g.secondary>=0){
  const WeaponDef&w=weapons[g.secondary];
  if(g.secondaryCharges<w.charges){
   g.chargeTimer+=dt;
   while(g.chargeTimer>=w.chargeTime&&g.secondaryCharges<w.charges){g.chargeTimer-=w.chargeTime;g.secondaryCharges++;}
  }
  if(g.secondaryCharges>=w.charges){g.chargeTimer=0;g.exhausted=false;}
 }
 for(int i=0;i<UPGRADE_COUNT;i++)if(UPGRADE_TEMP[i]&&g.upgradeLevel[i]>0){g.tempT[i]-=dt;if(g.tempT[i]<=0)g.upgradeLevel[i]=0;}
 if(g.upgradeLevel[U_REGEN]>0)g.hp=std::min(g.maxHp,g.hp+.8f*g.upgradeLevel[U_REGEN]*dt);
 g.inv=std::max(0.0f,g.inv-dt);g.hitFlash=std::max(0.0f,g.hitFlash-dt);
 g.fireCooldown=std::max(0.0f,g.fireCooldown-dt);
 g.spawnTimer-=dt;
 if(g.spawnLeft>0&&g.spawnTimer<=0&&(int)g.enemies.size()<MAX_ENEMIES){spawnEnemy(g);g.spawnLeft--;g.spawnTimer=std::max(.1f,.6f-g.wave*.008f);}
 // Companion prototype based on the original twelve-companion catalog.
 const CompanionDef& comp=companions[g.companion];g.companionAngle+=dt*1.2f;
 float cx=g.px+std::cos(g.companionAngle)*comp.orbit;
 float cy=g.py+std::sin(g.companionAngle)*comp.orbit;
 g.companionTimer-=dt;
 if(g.companionTimer<=0){
  int target=-1;float td=1e9f;
  for(int i=0;i<(int)g.enemies.size();i++){float dx=g.enemies[i].x-cx,dy=g.enemies[i].y-cy,d=dx*dx+dy*dy;if(g.enemies[i].hp>0&&d<td&&d<std::pow(comp.range,2)){td=d;target=i;}}
  if(target>=0&&comp.damage>0){float dx=g.enemies[target].x-cx,dy=g.enemies[target].y-cy,d=std::max(.001f,std::hypot(dx,dy));float v=780;g.bullets.push_back({cx,cy,dx/d*v,dy/d*v,1.5f,4,comp.damage,false});if(comp.behavior==8){for(int j=0;j<(int)g.enemies.size();j++)if(j!=target&&g.enemies[j].hp>0&&std::hypot(g.enemies[j].x-g.enemies[target].x,g.enemies[j].y-g.enemies[target].y)<180)g.enemies[j].hp-=comp.damage*.65f;}if(comp.behavior==9){for(auto&e:g.enemies)if(e.hp>0&&std::hypot(e.x-g.enemies[target].x,e.y-g.enemies[target].y)<115)e.hp-=comp.damage*.8f;}g.companionTimer=comp.interval;}
  else if(comp.behavior==3&&g.hp<g.maxHp){g.hp=std::min(g.maxHp,g.hp+4);g.companionTimer=comp.interval;}
 }

 fire(g);
 if(g.boss.active){float dx=g.px-g.boss.x,dy=g.py-g.boss.y,d=std::max(.001f,std::hypot(dx,dy)),a=std::atan2(dy,dx);g.boss.phase=g.boss.hp>g.boss.maxHp*.66f?1:(g.boss.hp>g.boss.maxHp*.33f?2:3);float speed=g.boss.speed*(1+(g.boss.phase-1)*.25f);if(d>280){g.boss.x+=std::cos(a)*speed*dt;g.boss.y+=std::sin(a)*speed*dt;}else if(d<220){g.boss.x-=std::cos(a)*speed*.6f*dt;g.boss.y-=std::sin(a)*speed*.6f*dt;}g.boss.shot-=dt;g.boss.touchCd=std::max(0.0f,g.boss.touchCd-dt);if(g.boss.shot<=0)bossAttack(g);if(g.boss.burstLeft>0){g.boss.burstT-=dt;if(g.boss.burstT<=0){g.boss.burstT=.3f;g.boss.burstLeft--;bossVolley(g);}}if(d<(g.boss.r+16)&&g.boss.touchCd<=0){damagePlayer(g,7,true);g.boss.touchCd=.6f;}}
 for(auto&e:g.enemies)if(e.hp>0)updateEnemy(g,e,dt);
 for(size_t bi=0;bi<g.bullets.size();bi++){
  Bullet b=g.bullets[bi];
  if(!b.enemy&&(b.fx==5||b.hom>0)){float bd=1e9f;int bj=-1;for(int j=0;j<(int)g.enemies.size();j++)if(g.enemies[j].hp>0){float d=std::hypot(g.enemies[j].x-b.x,g.enemies[j].y-b.y);if(d<bd){bd=d;bj=j;}}
   if(bj>=0){const float turn=b.fx==5?4.f:2.f+b.hom;float sp=std::hypot(b.vx,b.vy),ta=std::atan2(g.enemies[bj].y-b.y,g.enemies[bj].x-b.x),ca=std::atan2(b.vy,b.vx),da=std::remainder(ta-ca,2*PI),na=ca+std::max(-turn*dt,std::min(turn*dt,da));b.vx=std::cos(na)*sp;b.vy=std::sin(na)*sp;}}
  b.x+=b.vx*dt;b.y+=b.vy*dt;b.life-=dt;
  if(b.life<=0){if(!b.enemy&&b.fx==4)for(int k=0;k<6;k++){float a=k*PI/3;g.bullets.push_back({b.x,b.y,std::cos(a)*260,std::sin(a)*260,.35f,6,28,false});}
   if(!b.enemy&&b.aoe>0&&b.fx==1)explode(g,b.x,b.y,b.aoe,b.aoeDmg);g.bullets[bi]=b;continue;}
  if(b.enemy){if(std::hypot(b.x-g.px,b.y-g.py)<b.r+PLAYER_R){damagePlayer(g,b.damage,false);b.life=0;}g.bullets[bi]=b;continue;}
  if(b.fx==7&&std::fmod(b.life*100,6)<1.5f&&g.fires.size()<120)g.fires.push_back({b.x,b.y,55,1.8f,5});
  for(int j=0;j<(int)g.enemies.size();j++){Enemy&e=g.enemies[j];if(e.hp<=0||j==b.last||std::hypot(b.x-e.x,b.y-e.y)>=b.r+e.r)continue;
   e.hp-=b.damage;g.events|=EV_HIT;b.last=j;if(b.fx==2)e.frozen=2;
   if(b.fx==1&&b.aoe>0)explode(g,b.x,b.y,b.aoe,b.aoeDmg);
   if(b.fx==4){for(int k=0;k<6;k++){float a=k*PI/3;g.bullets.push_back({b.x,b.y,std::cos(a)*260,std::sin(a)*260,.35f,6,28,false});}b.life=0;break;}
   if((b.fx==3||b.fx==6)&&b.bounce>0){int nj=-1;float bd=260;for(int m=0;m<(int)g.enemies.size();m++)if(m!=j&&g.enemies[m].hp>0){float d=std::hypot(g.enemies[m].x-e.x,g.enemies[m].y-e.y);if(d<bd){bd=d;nj=m;}}
    if(nj>=0){float sp=std::max(500.f,std::hypot(b.vx,b.vy)),a=std::atan2(g.enemies[nj].y-e.y,g.enemies[nj].x-e.x);b.vx=std::cos(a)*sp;b.vy=std::sin(a)*sp;b.bounce--;if(b.fx==3)g.bursts.push_back({e.x,e.y,.5f,.8f,1,12});break;}}
   if(b.pierce>0){b.pierce--;break;}
   b.life=0;break;}
  if(b.life>0&&g.boss.active&&std::hypot(b.x-g.boss.x,b.y-g.boss.y)<b.r+g.boss.r&&b.last!=-2){g.boss.hp-=b.damage;g.events|=EV_HIT;if(b.fx==1&&b.aoe>0)explode(g,b.x,b.y,b.aoe,b.aoeDmg);if(b.pierce>0){b.pierce--;b.last=-2;}else b.life=0;}
  g.bullets[bi]=b;
 }
 for(auto&e:g.enemies)if(e.frozen>0)e.frozen-=dt;
 for(auto&f:g.fires){f.life-=dt;for(auto&e:g.enemies)if(e.hp>0&&std::hypot(e.x-f.x,e.y-f.y)<f.r)e.hp-=f.dmg*dt;}
 g.fires.erase(std::remove_if(g.fires.begin(),g.fires.end(),[](const FirePatch&f){return f.life<=0;}),g.fires.end());
 // Killed enemies drop XP orbs; the magnet pulls them in.
 for(const auto&e:g.enemies)if(e.hp<=0)g.orbs.push_back({e.x+rnd(-20,20),e.y+rnd(-20,20),ENEMY_XP[e.type]});
 if(g.boss.active&&g.boss.hp<=0)for(int i=0;i<15;i++)g.orbs.push_back({g.boss.x+rnd(-20,20),g.boss.y+rnd(-20,20),50});
 for(const auto&e:g.enemies)if(e.hp<=0){g.events|=EV_ENEMY_DIE;g.kills++;if(g.upgradeLevel[U_LIFESTEAL]>0)g.hp=std::min(g.maxHp,g.hp+g.upgradeLevel[U_LIFESTEAL]);const EnemyDef&d=ENEMIES[e.type];g.bursts.push_back({e.x,e.y,d.cr,d.cg,d.cb,e.r});}
 if(g.boss.active&&g.boss.hp<=0){g.events|=EV_BOSS_DIE;g.kills++;for(int i=0;i<6;i++)g.bursts.push_back({g.boss.x+rnd(-30,30),g.boss.y+rnd(-30,30),1,.5f,.2f,40});}
 float gained=0;const float mag=MAGNET*g.magnetMul;
 for(auto&o:g.orbs){
  const float dx=g.px-o.x,dy=g.py-o.y,d=std::hypot(dx,dy);
  if(d<PLAYER_R+9){gained+=o.value;o.value=0;g.events|=EV_XP;continue;}
  if(d<mag){const float step=(180+(mag-d)*2)*dt/d;o.x+=dx*step;o.y+=dy*step;}
 }
 g.orbs.erase(std::remove_if(g.orbs.begin(),g.orbs.end(),[](const Orb&o){return o.value<=0;}),g.orbs.end());
 std::vector<Enemy> dead;
 for(auto&e:g.enemies)if(e.hp<=0&&e.type==SPLITTER)dead.push_back(e);
 g.enemies.erase(std::remove_if(g.enemies.begin(),g.enemies.end(),[](const Enemy&e){return e.hp<=0;}),g.enemies.end());
 for(auto&e:dead)for(int n=0;n<3;n++)spawnAt(g,SWARM,e.x+rnd(-18,18),e.y+rnd(-18,18));
 g.bullets.erase(std::remove_if(g.bullets.begin(),g.bullets.end(),[](const Bullet&b){return b.life<=0;}),g.bullets.end());
 if(g.boss.active&&g.boss.hp<=0){g.boss.active=false;g.bullets.erase(std::remove_if(g.bullets.begin(),g.bullets.end(),[](const Bullet&b){return b.enemy;}),g.bullets.end());}
 if(g.hp<=0){g.dead=true;g.moveX=g.moveY=0;return;}
 if(g.spawnLeft<=0&&g.enemies.empty()&&!g.boss.active){g.wave++;beginWave(g);}
 if(gained>0)gainXp(g,gained);
}
}
