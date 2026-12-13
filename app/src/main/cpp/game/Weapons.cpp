// Game unit: player weapons, blades, weapon-hit effects. Moved verbatim from Game.cpp (A1). Built via #include at the end of Game.cpp.
#include "Game.h"
#include "GameInternal.h"

namespace neon {

bool Game::nearestVisibleTarget(float aspect, float& tx, float& ty) const {
    const float aimMargin = (float)std::min(10, metaLvl[M_RANGE]) * 10.0f * 2.0f / height;  // metaGetAimMarginPx: min(10, lvl) * 10 px
    const float hw = aspect + aimMargin, hh = 1.0f + aimMargin;
    float bd = 1e9f;
    bool found = false;
    auto consider = [&](float x, float y, float r) {
        const float dx = x - playerX, dy = y - playerY;
        const float rw = r * 2.0f / height;  // radii are kept in px (as in the original), positions in world units
        if (std::abs(dx) > hw + rw || std::abs(dy) > hh + rw) return;  // not on screen (the original also counts the enemy's radius)
        const float d = dx * dx + dy * dy;
        if (d < bd) { bd = d; tx = x; ty = y; found = true; }
    };
    for (const Enemy& e : enemies) if (e.hp > 0) consider(e.x, e.y, e.r);
    // the original keeps the boss inside state.enemies, so it competes as the nearest target
    if (boss.active) consider(boss.x, boss.y, boss.r);
    return found;
}

void Game::updatePlayerWeapons(float dt, float aspect) {
    fireTimer_ -= dt;
    if (rocketLockT_ > 0) { rocketLockT_ -= dt; if (rocketLockT_ < 0) rocketLockT_ = 0; }  // 0 = lock finished (-1 = idle), else the lock never ended
    tickWeaponCharge(dt);
    hitTimer = std::max(0.0f, hitTimer - dt);

    if (companionOn) updateCompanion(dt);

    if (!(fireTimer_ <= 0 && (!enemies.empty() || boss.active))) { if (fireTimer_ <= 0) rocketLockT_ = -1; return; }

    float tx = 0, ty = 0;
    if (!nearestVisibleTarget(aspect, tx, ty)) return;
    const float sp = 650 * (1.0f + rb[RB_BSPEED] + metaEff(M_BULLETSPEED)) * 2.0f / height;
    auto fireAt = [&](float tx, float ty) {
        const float aim = std::atan2(ty - playerY, tx - playerX);
        lastAim_ = aim;
        const int n = 1 + multiShot();
        for (int k = 0; k < n; k++) {
            const float a = aim + ((float)k - (n - 1) * .5f) * .14f;
            const bool crit = rnd(0, 1) < critChance();
            const float dmg = base::DMG * damageMul() * (1 + base::BULLET_SIZE_DMG_BONUS * eff(UP_GIANT)) * (crit ? critMul() : 1.0f);
            bullets.push_back({playerX + std::cos(a) * .04f, playerY + std::sin(a) * .04f, std::cos(a) * sp, std::sin(a) * sp,
                               1.2f * (1.0f + metaEff(M_RANGE)), 4 * bulletSizeMul(), dmg, false, KIND_PRIMARY, crit, upLevel[UP_PIERCE] + (int)rb[RB_PIERCE]});
        }
        emit(EvType::Shot, playerX, playerY, 0, .32f, .95f, 1.0f, KIND_PRIMARY, multiShot() > 0 ? EV_BIG : 0);
        fireTimer_ = fireInterval();
    };
    if (!(secondaryCurrent_ && secondaryIndex_ >= 0 && secondaryCharges_ > 0)) {  // pistol (or an empty secondary)
        if (secondaryCurrent_) { secondaryCurrent_ = false; exhausted_ = true; playCue(CUE_WEAPON_OUT); }
        fireAt(tx, ty);
        return;
    }
    if (secondaryIndex_ == 5) {  // owner: the rocket first locks on (reticle + charge-up), then launches in a corkscrew
        if (rocketLockT_ < 0) rocketLockT_ = .45f;
        rocketLockX_ = tx; rocketLockY_ = ty;
        if (rocketLockT_ > 0) return;
        rocketLockT_ = -1;
    } else rocketLockT_ = -1;
    if (fireMode != 0 && !manualFireHeld) return;  // player.js: a secondary weapon fires only while the Fire button is held in manual / hybrid
    {  // only one weapon fires at a time: the secondary replaces the pistol while it has charges
        const WeaponDef& w = kWeapons[secondaryIndex_];
        const float aim = std::atan2(ty - playerY, tx - playerX);
        lastAim_ = aim;
        const bool evoNow = evolved(secondaryIndex_);
        const int count = evoNow && secondaryIndex_ == 1 ? 2 : evoNow && secondaryIndex_ == 8 ? 10 : w.pellets;  // minigun_madness 2, apocalypse 10
        static const float kEvoDmg[kWeaponCount] = {1, 1.4f, 1, 1.5f, 1, 1, 1.8f, 1, 1.5f, 1, 1, 1};   // damageMul of each evolution
        const float spreadUse = evoNow && secondaryIndex_ == 1 ? .15f : w.spread;
        const size_t fresh = bullets.size();
        for (int k = 0; k < count; k++) {
            const float a = aim + (count == 1 ? 0 : ((float)k - (count - 1) * .5f) * spreadUse / (count - 1));
            const float v = w.speed * (1.0f + rb[RB_BSPEED] + metaEff(M_BULLETSPEED)) * 2.0f / height;
            const bool crit = rnd(0, 1) < critChance();
            bullets.push_back({playerX, playerY, std::cos(a) * v, std::sin(a) * v, w.life * (1.0f + metaEff(M_RANGE)), w.radius * bulletSizeMul(),
                               w.damage * damageMul() * ((crit || (evolved(secondaryIndex_) && secondaryIndex_ == 10)) ? critMul() : 1.0f) * (evoNow ? kEvoDmg[secondaryIndex_] : 1.0f) * weaponDamageUp(secondaryIndex_),
                               false, KIND_WEAPON + secondaryIndex_, crit,
                               upLevel[UP_PIERCE] + (secondaryIndex_ == 3 ? (evolved(3) ? 999 : 99) : secondaryIndex_ == 10 ? 3 : secondaryIndex_ == 6 ? (evolved(6) ? 20 : 3) : 0)});
        }
        if (secondaryIndex_ == 6 || (secondaryIndex_ == 3 && evoNow))  // disc (8 bounces, 260 px; evolved 20, 400) / infinity_beam (2, 300)
            for (size_t bi = bullets.size() - count; bi < bullets.size(); bi++) {
                Bullet& bb = bullets[bi];
                bb.pierce = 999; bb.bounceCount = 0;
                bb.bounce = secondaryIndex_ == 3 ? 2 : evoNow ? 20 : 8;
                bb.bounceRange = (secondaryIndex_ == 3 ? 300 : evoNow ? 400 : 260) * (1 + .12f * weaponUp[6][1] * (secondaryIndex_ == 6));  // disc_seek upgrade
            }
        if (secondaryIndex_ == 5) {
            // owner: the rocket is a real guided missile: it keeps the target under the reticle (-2 = the boss) until that target dies
            int lu = -1; float bd = 1e9f;
            for (const auto& e : enemies) { const float d = std::hypot(e.x - tx, e.y - ty); if (e.hp > 0 && d < bd) { bd = d; lu = e.uid; } }
            if (boss.active && std::hypot(boss.x - tx, boss.y - ty) < bd) lu = -2;
            for (size_t bi = fresh; bi < bullets.size(); bi++) { bullets[bi].spiral = 5.0f; bullets[bi].lockUid = lu; }
        }
        weaponUpgradesPostFire(fresh, aim);
        emit(EvType::Shot, playerX, playerY, 0, 1, 1, 1, KIND_WEAPON + secondaryIndex_);
        secondaryCharges_--;
        fireTimer_ = w.interval * (evoNow && secondaryIndex_ == 1 ? .5f : 1.0f);  // minigun_madness fireRateMul 0.5
        if (secondaryCharges_ <= 0) { secondaryCurrent_ = false; exhausted_ = true; playCue(CUE_WEAPON_OUT); }  // weapon_out: back to the pistol until it recharges
    }
}

// player.js _playerWeaponTickCharge: one charge per chargeTime (railgun_capacitor / sniper_reload speed it up; story mode +50%).
void Game::tickWeaponCharge(float dt) {
    if (secondaryIndex_ < 0) return;
    if (secondaryCharges_ >= maxCharges(secondaryIndex_)) { chargeTimer_ = 0; if (exhausted_) playCue(CUE_WEAPON_CHARGE); exhausted_ = false; return; }
    const float bonus = 1 + .20f * (secondaryIndex_ == 3 || secondaryIndex_ == 10 ? weaponUp[secondaryIndex_][2] : 0);
    const float interval = kWeapons[secondaryIndex_].chargeTime / (bonus * (storyLevel > 0 ? 1.5f : 1.0f));
    chargeTimer_ += dt;
    while (chargeTimer_ >= interval && secondaryCharges_ < maxCharges(secondaryIndex_)) { chargeTimer_ -= interval; secondaryCharges_++; playCue(CUE_WEAPON_CHARGE); }
    if (secondaryCharges_ >= maxCharges(secondaryIndex_)) { chargeTimer_ = 0; if (exhausted_) playCue(CUE_WEAPON_CHARGE); exhausted_ = false; }
}

bool Game::switchWeapon() {
    if (secondaryCurrent_) { secondaryCurrent_ = false; fireTimer_ = 0; return true; }
    if (secondaryIndex_ < 0 || secondaryCharges_ <= 0) return false;
    secondaryCurrent_ = true; fireTimer_ = 0;
    return true;
}

// weaponSelect.js openWeaponSelect: 3 distinct weapons drawn by WEAPON_OFFER_WEIGHT (the current secondary is excluded unless fewer than 3 remain).
void Game::openWeaponOffer() {
    static const float kOfferWeight[kWeaponCount] = {14, 14, 12, 3, 12, 7, 11, 8, 8, 8, 3, 2};  // shotgun smg flame railgun cryo rocket disc chain swarm grenade sniper rift
    int bag[kWeaponCount], n = 0;
    for (int i = 0; i < kWeaponCount; i++) if (i != secondaryIndex_) bag[n++] = i;
    if (n < 3 && secondaryIndex_ >= 0) bag[n++] = secondaryIndex_;
    weaponChoiceCount = 0;
    while (weaponChoiceCount < 3 && n > 0) {
        float tot = 0;
        for (int i = 0; i < n; i++) tot += kOfferWeight[bag[i]];
        float r = rnd(0, tot); int pick = 0;
        for (int i = 0; i < n; i++) { r -= kOfferWeight[bag[i]]; if (r <= 0) { pick = i; break; } }
        weaponChoices[weaponChoiceCount++] = bag[pick];
        bag[pick] = bag[--n];
    }
    weaponPending = weaponChoiceCount > 0;
}

void Game::pickWeapon(int slot) {
    if (!weaponPending) return;
    if (slot < 0 || slot >= weaponChoiceCount) {  // skip / keep
        if (secondaryIndex_ >= 0) weaponForcePick_ = true;
    } else if (weaponChoices[slot] != secondaryIndex_) {
        weaponForcePick_ = false;
        equipWeapon(weaponChoices[slot]);
    }
    weaponPending = false; weaponChoiceCount = 0;
    if (pendingLevels_ > 0 && !levelUpPending) openLevelUp();
}

void Game::weaponUpgradesPostFire(size_t start, float aim) {
    const int w = secondaryIndex_;
    const int* up = weaponUp[w];
    const size_t count = bullets.size() - start;
    if (!count) return;
    auto rotate = [](Bullet& b, float d) {
        const float sp = std::hypot(b.vx, b.vy), a = std::atan2(b.vy, b.vx) + d;
        b.vx = std::cos(a) * sp; b.vy = std::sin(a) * sp;
    };
    auto extra = [&](int i, float spread) { Bullet c = bullets[start + i % count]; rotate(c, rnd(-spread, spread)); bullets.push_back(c); };
    if (w == 0) {  // shotgun: pellets, choke, slug
        const float k = 1 - .12f * up[1];
        for (size_t i = start; i < start + count; i++) {
            if (up[1]) rotate(bullets[i], std::remainder(std::atan2(bullets[i].vy, bullets[i].vx) - aim, 2 * kPi) * (k - 1));
            bullets[i].pierce += weaponUpStep(kWeaponUpSteps, up[2]);
        }
        for (int i = 0; i < weaponUpStep(kWeaponUpPellets, up[0]); i++) extra(i, kWeapons[0].spread * k * .5f);
    } else if (w == 1) {  // smg: crit, twin barrel
        if (up[0])
            for (size_t i = start; i < start + count; i++)
                if (!bullets[i].crit && rnd(0, 1) < .08f * up[0]) { bullets[i].crit = true; bullets[i].damage *= critMul(); }
        if (up[1] && rnd(0, 1) < .12f * up[1]) extra(0, .10f);
    } else if (w == 3) {  // railgun_ricochet: infinity beam (pierce 999, range 320) + bounces [1,2,2,3,3]
        if (up[1])
            for (size_t i = start; i < start + count; i++) {
                Bullet& b = bullets[i];
                const bool fresh = b.bounce == 0;
                b.bounce += weaponUpStep(kWeaponUpPellets, up[1]);
                if (fresh) { b.pierce = 999; b.bounceRange = 320; b.bounceCount = 0; b.bounceHit.clear(); }
            }
    } else if (w == 4) {  // cryo_shards
        for (size_t i = start; i < start + count; i++) bullets[i].pierce += weaponUpStep(kWeaponUpSteps, up[2]);
    } else if (w == 6) {  // disc_bounces
        for (size_t i = start; i < start + count; i++) bullets[i].pierce += 2 * up[0];
    } else if (w == 8) {  // swarm_missiles
        for (int i = 0; i < up[0]; i++) extra(i, kWeapons[8].spread);
    } else if (w == 10) {  // sniper_pierce
        for (size_t i = start; i < start + count; i++) bullets[i].pierce += up[1];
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
    if (b.bounce > 0) {  // infinityBeam (bullet.js): bounce to the nearest enemy not yet hit, else the bullet ends
        b.bounceHit.push_back(uid);
        int nxt = -1; float bd = b.bounceRange;
        if (b.bounceCount < b.bounce)
            for (int i = 0; i < (int)enemies.size(); i++) {
                if (enemies[i].hp <= 0 || std::find(b.bounceHit.begin(), b.bounceHit.end(), enemies[i].uid) != b.bounceHit.end()) continue;
                const float d = std::hypot(enemies[i].x - x, enemies[i].y - y) / k;
                if (d < bd) { bd = d; nxt = i; }
            }
        if (nxt >= 0) {
            const float sp = std::hypot(b.vx, b.vy), a = std::atan2(enemies[nxt].y - y, enemies[nxt].x - x);
            b.x = x; b.y = y; b.vx = std::cos(a) * sp; b.vy = std::sin(a) * sp;
            b.life = std::max(b.life, .5f); b.bounceCount++; b.pierce = std::max(b.pierce, 1);
        } else b.pierce = 0;  // no target left / bounces used up: consumed
        return;
    }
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
            case 11: playCue(CUE_NUKE_FIRE); explode(x, y, 600, 800); shocks.push_back({x, y, .5f, 80}); spawnBlackHole(x, y, 500, 800, 5.0f, 100); return;  // singularity
            default: break;
        }
    }
    switch (w) {
        case 2:                                                                                              // flame: ignite + leaveFire patch (weapon fireRadius 55 / fireDuration 1.8 / fireDamage 5)
            for (auto& e : enemies) if (e.uid == uid) e.burn = evo ? 3.5f : 2.0f;
            spawnFirePatch(x, y, 55 * (1 + .12f * weaponUp[2][1]), 1.8f * (1 + .20f * weaponUp[2][0]), 5 * (1 + .20f * weaponUp[2][2]));  // flame_wide / napalm / scorch
            break;                 // flame: ignite
        case 4:                                                                                              // cryo: slow + freeze chance (bullet.js freezeOnHit)
            for (auto& e : enemies) if (e.uid == uid) {
                e.slow = (evo ? 3.5f : 2.5f) + .3f * weaponUp[4][1];
                if (rnd(0, 1) < std::min(1.0f, .5f + .10f * weaponUp[4][0])) e.frozen = std::max(e.frozen, 1.5f + .3f * weaponUp[4][1]);  // cryo_chance / cryo_duration
            }
            break;                 // cryo: freeze-slow
        case 5: explode(x, y, 70 * (1 + .10f * weaponUp[5][0]), b.damage * .8f * (1 + .15f * weaponUp[5][1])); break;  // rocket (blast, warhead)
        case 7: {                                                                               // chain lightning to 2 more targets
            int from = uid, cx = 0; float fx = x, fy = y;
            for (int hop = 0; hop < (evo ? 8 : 2) + weaponUp[7][0]; hop++) {  // chain_jumps
                const int n = nearest(fx, fy, from, (evo ? 320 : 150) * (1 + .10f * weaponUp[7][1]));  // chain_range
                if (n < 0) break;
                enemies[n].hp -= b.damage * .6f; from = enemies[n].uid; fx = enemies[n].x; fy = enemies[n].y; cx++;
                emit(EvType::EnemyHit, fx, fy, 8, .5f, .8f, 1.0f);
            }
            (void)cx;
            break;
        }
        case 9:                                                                                 // grenade: blast + cluster bomblets
            explode(x, y, 90, b.damage);
            for (int i = 0; i < 3 + weaponUp[9][0]; i++) {  // grenade_bomblets
                const float a = rnd(0, 2 * kPi), r = rnd(30, 70) * k;
                explode(x + std::cos(a) * r, y + std::sin(a) * r, 55 * (1 + .10f * weaponUp[9][2]), b.damage * .4f * (1 + .15f * weaponUp[9][1]));
            }
            break;
        case 8: explode(x, y, 75 * (1 + .10f * weaponUp[8][2]), 20 * (1 + .12f * weaponUp[8][2])); break;  // swarm: explodeOnHit 75/20 (swarm_warhead)
        case 11: {  // rift (bullet.js isRift): blast 300/150 + delayed shockwave 80 @0.5s + black hole 250/400/2s/30; rift_horizon/collapse/singularity
            const int ho = weaponUp[11][0], co = weaponUp[11][1], si = weaponUp[11][2];
            explode(x, y, 300 * (1 + .10f * co), 150 * (1 + .12f * co));
            shocks.push_back({x, y, .5f, 80 * (1 + .20f * si)});
            spawnBlackHole(x, y, 250 * (1 + .10f * ho), 400, 2.0f + .3f * ho, 30 * (1 + .20f * si));
            break;
        }
        default: break;
    }
}

}  // namespace neon
