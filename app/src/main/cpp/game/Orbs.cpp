// Game unit: XP orbs and pickups. Moved verbatim from Game.cpp (A1). Built via #include at the end of Game.cpp.
#include "Game.h"
#include "GameInternal.h"

namespace neon {

namespace {
constexpr float kPkWeight[kPickupKinds] = {3, 3, 2, 2, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2};
constexpr int kPkTempUp[kPickupKinds] = {-1, -1, -1, -1, -1, -1, -1, -1, UP_PIERCE, UP_LIFESTEAL, UP_EXPLOSIVE, UP_HOMING, UP_REGEN, UP_XPBOOST};
}  // namespace

void Game::maybeDrop(const Enemy& e) {
    sinceDrop++;
    float chance = .04f + sinceDrop * .0012f;  // pity timer, as in the original
    if (e.type == ELITE) chance = .28f;
    else if (e.xDrop) chance = 1;
    else if (e.type == TANK || e.type == HIVE) chance = std::max(chance, .14f);
    chance *= 1.0f + metaEff(M_DROPLUCK);  // extras.js: metaGetDropLuck
    chance = std::min(1.0f, chance * (1.0f + .25f * upLevel[UP_SCAVENGER]));
    if (rnd(0, 1) >= chance) return;
    spawnPickup(e.x, e.y, -1);
}

// _spawnPickup: kind < 0 = weighted random
void Game::spawnPickup(float x, float y, int kind) {
    if (kind < 0) {
        const float hpR = playerHp / std::max(1.0f, playerMaxHp);
        float w[kPickupKinds], total = 0;
        for (int i = 0; i < kPickupKinds; i++) {
            w[i] = kPkWeight[i];
            if (i == PK_HEAL) w[i] = hpR < .4f ? w[i] * 3 : (hpR > .9f ? 0 : w[i]);
            total += w[i];
        }
        float n = rnd(0, total);
        kind = PK_SHIELD;
        for (int i = 0; i < kPickupKinds; i++) { n -= w[i]; if (n <= 0) { kind = i; break; } }
    }
    if (pickups.size() >= 5) pickups.erase(pickups.begin());
    pickups.push_back({kind, x, y, 14.0f, rnd(0, 6)});
    sinceDrop = 0;
}

void Game::applyPickup(int kind) {
    const float k = 2.0f / height;
    emit(EvType::OrbPickup, playerX, playerY, 20, 1, 1, 1, kind, EV_POWERUP);
    if (kPkTempUp[kind] >= 0) {  // temp upgrade: +1 level (up to max), timer reset to 10 s
        const int id = kPkTempUp[kind];
        upLevel[id] = std::min(kUpgrades[id].maxLevel, upLevel[id] + 1);
        tempTimer[id] = 10.0f;
        return;
    }
    switch (kind) {
        case PK_OVERDRIVE: tOverdrive = 10; break;
        case PK_SHIELD: tShield = 10; break;
        case PK_MAGNET: tMagnet = 10; break;
        case PK_HEAL: playerHp = std::min(playerMaxHp, playerHp + playerMaxHp * .3f); emit(EvType::Heal, playerX, playerY, 24, .3f, 1, .7f); break;
        case PK_NOVA: explode(playerX, playerY, 330, 140.0f + wave * 7.0f);
            for (auto& b : bullets) if (b.enemy && std::hypot(b.x - playerX, b.y - playerY) < 330 * k) b.life = 0;
            break;
        case PK_FREEZE:
            for (auto& e : enemies) e.frozen = 4.0f;
            if (boss.active) boss.frozen = 1.5f;
            emit(EvType::Explosion, playerX, playerY, 420, .6f, .9f, 1);
            break;
        case PK_BOLT: {
            const float dmg = 90.0f + wave * 6.0f;
            std::vector<int> idx;
            for (int i = 0; i < (int)enemies.size(); i++) if (enemies[i].hp > 0) idx.push_back(i);
            std::sort(idx.begin(), idx.end(), [&](int a, int b) {
                return std::hypot(enemies[a].x - playerX, enemies[a].y - playerY) < std::hypot(enemies[b].x - playerX, enemies[b].y - playerY); });
            for (int i = 0; i < (int)idx.size() && i < 7; i++) {
                enemies[idx[i]].hp -= dmg;
                emit(EvType::EnemyHit, enemies[idx[i]].x, enemies[idx[i]].y, 10, 1, .95f, .4f);
            }
            break;
        }
        case PK_COINS: shards += (1.0f + wave * .1f) * metaShardMul(); break;
        default: break;
    }
}

void Game::updatePickups(float dt) {
    tOverdrive = std::max(0.0f, tOverdrive - dt); tShield = std::max(0.0f, tShield - dt); tMagnet = std::max(0.0f, tMagnet - dt);
    const float k = 2.0f / height;
    for (size_t i = pickups.size(); i-- > 0;) {
        Pickup& c = pickups[i];
        c.life -= dt; c.t += dt;
        const float dx = playerX - c.x, dy = playerY - c.y, d = std::hypot(dx, dy);
        if (d < 130 * k && d > .001f) { const float sp = 220 * k * dt; c.x += dx / d * std::min(sp, d); c.y += dy / d * std::min(sp, d); }
        if (d < 26 * k) { applyPickup(c.kind); pickups.erase(pickups.begin() + i); continue; }
        if (c.life <= 0) pickups.erase(pickups.begin() + i);
    }
}

void Game::dropOrbs(const Enemy& e) {
    if (orbs.size() >= 600) return;
    float v = (e.val >= 0 ? e.val : kEnemyDefs[e.type].val) * evVal * (1.0f + metaEff(M_LOOTXP));  // enemy.js: lootXp
    int kind = 0;
    if (metaEff(M_LOOTRARE) > 0 && rnd(0, 1) < metaEff(M_LOOTRARE)) { v *= 5; kind = 1; }          // lootRare: x5 orb
    orbs.push_back({e.x + rnd(-20, 20) * 2.0f / height, e.y + rnd(-20, 20) * 2.0f / height, v, kind});
    if (metaEff(M_LOOTHEAL) > 0 && rnd(0, 1) < metaEff(M_LOOTHEAL))                                 // lootHeal: heart orb
        orbs.push_back({e.x + rnd(-20, 20) * 2.0f / height, e.y + rnd(-20, 20) * 2.0f / height, 0, 2});
}

void Game::updateOrbs(float dt) {
    orbMergeTimer_ -= dt;
    if (orbMergeTimer_ <= 0) {  // merge crowded orbs to keep counts low (ORB_MERGE_* in orb.js)
        orbMergeTimer_ = .5f;
        const int n = (int)orbs.size();
        if (n >= 20) {
            const float rad = 48.0f * 2.0f / height;
            std::vector<char> dead(n, 0);
            for (int i = 0; i < n && i < 300; i++) {
                if (dead[i]) continue;
                for (int j = i + 1; j < n && j < 300; j++)
                    if (!dead[j] && orbs[i].kind != 2 && orbs[i].kind == orbs[j].kind && std::hypot(orbs[i].x - orbs[j].x, orbs[i].y - orbs[j].y) < rad) {
                        orbs[i].v += orbs[j].v;
                        dead[j] = 1;
                    }
            }
            size_t w = 0;
            for (int i = 0; i < n; i++) if (!dead[i]) orbs[w++] = orbs[i];
            orbs.resize(w);
        }
    }
    if (tMagnet > 0 && dt > 0) {  // extras.js magnet pickup: every orb flies straight to the player at up to 760 px/s (no overshoot: min(d/dt, 760))
        const float k = 2.0f / height;
        for (Orb& o : orbs) {
            const float dx = playerX - o.x, dy = playerY - o.y;
            float d = std::hypot(dx, dy); if (d == 0) d = 1;
            const float sp = std::min(d / dt, 760.0f * k);
            o.x += dx / d * sp * dt; o.y += dy / d * sp * dt;
        }
    }
    const float mag = magnetRadius() * 2.0f / height, pickup = (16 + 9) * 2.0f / height;
    for (int i = (int)orbs.size() - 1; i >= 0; i--) {
        Orb& o = orbs[i];
        float d = std::hypot(playerX - o.x, playerY - o.y);
        if (d < mag) {
            const float a = std::atan2(playerY - o.y, playerX - o.x);
            const float sp = (180.0f + (mag - d) * height) * 2.0f / height;
            o.x += std::cos(a) * sp * dt;
            o.y += std::sin(a) * sp * dt;
            d = std::hypot(playerX - o.x, playerY - o.y);
        }
        if (d < pickup) {
            emit(EvType::OrbPickup, o.x, o.y, 6, .32f, .95f, 1.0f);
            if (o.kind == 2) playerHp = std::min(playerMaxHp, playerHp + std::max(4.0f, playerMaxHp * .06f));  // heart orb: 6% max HP
            else gainXp(o.v);
            orbs.erase(orbs.begin() + i);
            if (levelUpPending) break;
        }
    }
}

}  // namespace neon
