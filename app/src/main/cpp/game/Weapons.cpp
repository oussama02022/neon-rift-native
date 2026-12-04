// Game unit: player weapons, blades, weapon-hit effects. Moved verbatim from Game.cpp (A1). Built via #include at the end of Game.cpp.
#include "Game.h"
#include "GameInternal.h"

namespace neon {

void Game::updatePlayerWeapons(float dt, float aspect) {
    fireTimer_ -= dt;
    secondaryTimer_ -= dt;
    hitTimer = std::max(0.0f, hitTimer - dt);

    updateCompanion(dt);

    if (!(fireTimer_ <= 0 && !enemies.empty())) return;

    int best = -1;
    float bd = 1e9f;
    for (int i = 0; i < (int)enemies.size(); i++) {
        const float dx = enemies[i].x - playerX, dy = enemies[i].y - playerY;
        if (std::abs(dx) > aspect + .2f || std::abs(dy) > 1.2f) continue;
        const float d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = i; }
    }
    const float sp = 650 * (1.0f + rb[RB_BSPEED]) * 2.0f / height;
    auto fireAt = [&](float tx, float ty) {
        const float aim = std::atan2(ty - playerY, tx - playerX);
        const int n = 1 + multiShot();
        for (int k = 0; k < n; k++) {
            const float a = aim + ((float)k - (n - 1) * .5f) * .14f;
            const bool crit = rnd(0, 1) < critChance();
            const float dmg = base::DMG * damageMul() * (1 + base::BULLET_SIZE_DMG_BONUS * eff(UP_GIANT)) * (crit ? critMul() : 1.0f);
            bullets.push_back({playerX + std::cos(a) * .04f, playerY + std::sin(a) * .04f, std::cos(a) * sp, std::sin(a) * sp,
                               1.2f, 4 * bulletSizeMul(), dmg, false, KIND_PRIMARY, crit, upLevel[UP_PIERCE] + (int)rb[RB_PIERCE]});
        }
        emit(EvType::Shot, playerX, playerY, 0, .32f, .95f, 1.0f, KIND_PRIMARY, multiShot() > 0 ? EV_BIG : 0);
        fireTimer_ = fireInterval();
    };
    if (best >= 0) fireAt(enemies[best].x, enemies[best].y);
    else if (boss.active) fireAt(boss.x, boss.y);

    if (secondaryTimer_ <= 0 && secondaryCharges_ > 0 && (best >= 0 || boss.active)) {
        const WeaponDef& w = kWeapons[secondaryIndex_];
        const float tx = best >= 0 ? enemies[best].x : boss.x, ty = best >= 0 ? enemies[best].y : boss.y;
        const float aim = std::atan2(ty - playerY, tx - playerX);
        const bool evoNow = evolved(secondaryIndex_);
        const int count = evoNow && secondaryIndex_ == 1 ? 2 : evoNow && secondaryIndex_ == 8 ? 10 : w.pellets;  // minigun_madness 2, apocalypse 10
        static const float kEvoDmg[kWeaponCount] = {1, 1.4f, 1, 1.5f, 1, 1, 1.8f, 1, 1.5f, 1, 1, 1};   // damageMul of each evolution
        const float spreadUse = evoNow && secondaryIndex_ == 1 ? .15f : w.spread;
        for (int k = 0; k < count; k++) {
            const float a = aim + (count == 1 ? 0 : ((float)k - (count - 1) * .5f) * spreadUse / (count - 1));
            const float v = w.speed * 2.0f / height;
            const bool crit = rnd(0, 1) < critChance();
            bullets.push_back({playerX, playerY, std::cos(a) * v, std::sin(a) * v, w.life, w.radius * bulletSizeMul(),
                               w.damage * damageMul() * ((crit || (evolved(secondaryIndex_) && secondaryIndex_ == 10)) ? critMul() : 1.0f) * (evoNow ? kEvoDmg[secondaryIndex_] : 1.0f),
                               false, KIND_WEAPON + secondaryIndex_, crit,
                               upLevel[UP_PIERCE] + (secondaryIndex_ == 3 ? (evolved(3) ? 999 : 99) : secondaryIndex_ == 10 ? 3 : secondaryIndex_ == 6 ? (evolved(6) ? 20 : 3) : 0)});
        }
        emit(EvType::Shot, playerX, playerY, 0, 1, 1, 1, KIND_WEAPON + secondaryIndex_);
        secondaryCharges_--;
        secondaryTimer_ = w.interval * (evoNow && secondaryIndex_ == 1 ? .5f : 1.0f);  // minigun_madness fireRateMul 0.5
        if (secondaryCharges_ <= 0) {
            secondaryIndex_ = (secondaryIndex_ + 1) % kWeaponCount;
            secondaryCharges_ = kWeapons[secondaryIndex_].charges;
            secondaryTimer_ = kWeapons[secondaryIndex_].chargeTime;
        }
    }
}

void Game::bladePos(int i, float& x, float& y) const {
    const int n = std::max(1, bladeCount());
    const float a = bladeAngle + kPi * 2 * i / n, R = 84 * 2.0f / height;
    x = playerX + std::cos(a) * R; y = playerY + std::sin(a) * R;
}

void Game::updateBlades(float dt) {
    const int n = bladeCount();
    if (n == 0) return;
    bladeAngle += dt * 2.6f;
    const float dmg = 10 + wave * 1.2f, k = 2.0f / height;
    for (int i = 0; i < n; i++) {
        float bx, by; bladePos(i, bx, by);
        for (auto& e : enemies) {
            e.bladeT = std::max(0.0f, e.bladeT - dt);
            if (e.hp <= 0 || e.bladeT > 0) continue;
            const float rr = (e.r + 10) * k;
            if ((e.x - bx) * (e.x - bx) + (e.y - by) * (e.y - by) > rr * rr) continue;
            e.bladeT = .45f; e.hp -= dmg;
            emit(EvType::EnemyHit, e.x, e.y, e.r, .5f, .95f, 1.0f);
        }
    }
}

void Game::weaponHit(Bullet& b, float x, float y, int uid) {
    if (b.kind < KIND_WEAPON) return;
    const int w = b.kind - KIND_WEAPON;
    const float k = 2.0f / height;
    auto nearest = [&](float fx, float fy, int skipUid, float maxPx) {
        int best = -1; float bd = maxPx * k * maxPx * k;
        for (int i = 0; i < (int)enemies.size(); i++) {
            if (enemies[i].hp <= 0 || enemies[i].uid == skipUid) continue;
            const float dx = enemies[i].x - fx, dy = enemies[i].y - fy, dd = dx * dx + dy * dy;
            if (dd < bd) { bd = dd; best = i; }
        }
        return best;
    };
    const bool evo = evolved(w);
    if (evo) {  // evolutions (config.js WEAPON_EVOLUTIONS + bullet.js): exact numbers; weapons listed here skip their base on-hit effect
        switch (w) {
            case 0: explode(x, y, 90, 45); spawnFirePatch(x, y, 50, 2.0f, 8); return;                               // meteor_shot (leaveFire + explodeOnHit)
            case 2: spawnFirePatch(x, y, 90, 3.5f, 15); for (auto& e : enemies) if (e.uid == uid) e.burn = 3.5f; return;  // inferno_breath
            case 4:                                                                                                   // absolute_zero: always freezes, AoE r150
                for (auto& e : enemies) if (e.hp > 0 && std::hypot(e.x - x, e.y - y) < (150 + e.r) * k) { e.frozen = std::max(e.frozen, 3.0f); e.slow = std::max(e.slow, 3.0f); }
                return;
            case 5: explode(x, y, 260, 220); shocks.push_back({x, y, .6f, 40}); return;                               // supernova
            case 8: explode(x, y, 150, 80); return;                                                                   // apocalypse (homing not modelled)
            case 9: spawnBlackHole(x, y, 220, 400, 3.0f, 20); return;                                                 // black_hole
            case 10: for (auto& e : enemies) if (e.uid == uid && e.hp < e.maxHp * .3f) e.hp = 0; break;              // headhunter: execute <30%
            case 11: explode(x, y, 600, 800); shocks.push_back({x, y, .5f, 80}); spawnBlackHole(x, y, 500, 800, 5.0f, 100); return;  // singularity
            default: break;
        }
    }
    switch (w) {
        case 2: for (auto& e : enemies) if (e.uid == uid) e.burn = evo ? 3.5f : 2.0f; break;                 // flame: ignite
        case 4: for (auto& e : enemies) if (e.uid == uid) e.slow = evo ? 3.5f : 2.5f; break;                 // cryo: freeze-slow
        case 5: explode(x, y, 70, b.damage * .8f); break;                                       // rocket
        case 6: {                                                                               // disc: bounce to the next enemy
            const int n = nearest(x, y, uid, 300);
            if (n >= 0) {
                const float sp = std::hypot(b.vx, b.vy), a = std::atan2(enemies[n].y - y, enemies[n].x - x);
                b.vx = std::cos(a) * sp; b.vy = std::sin(a) * sp; b.life = std::max(b.life, .8f);
            }
            break;
        }
        case 7: {                                                                               // chain lightning to 2 more targets
            int from = uid, cx = 0; float fx = x, fy = y;
            for (int hop = 0; hop < (evo ? 5 : 2); hop++) {
                const int n = nearest(fx, fy, from, 150);
                if (n < 0) break;
                enemies[n].hp -= b.damage * .6f; from = enemies[n].uid; fx = enemies[n].x; fy = enemies[n].y; cx++;
                emit(EvType::EnemyHit, fx, fy, 8, .5f, .8f, 1.0f);
            }
            (void)cx;
            break;
        }
        case 9:                                                                                 // grenade: blast + cluster bomblets
            explode(x, y, 90, b.damage);
            for (int i = 0; i < 3; i++) {
                const float a = rnd(0, 2 * kPi), r = rnd(30, 70) * k;
                explode(x + std::cos(a) * r, y + std::sin(a) * r, 55, b.damage * .4f);
            }
            break;
        case 11: explode(x, y, 130, b.damage * .6f); break;                                     // rift blast
        default: break;
    }
}

}  // namespace neon
