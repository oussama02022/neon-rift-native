// Game unit: companion behaviour. Moved verbatim from Game.cpp (A1). Built via #include at the end of Game.cpp.
#include "Game.h"
#include "GameInternal.h"

namespace neon {

void Game::updateCompanion(float dt) {
    const CompanionDef& comp = kCompanions[companionIndex];
    companionAngle += dt * 1.2f;
    if (compMaxHp != comp.hp) { compMaxHp = compHp = comp.hp; compDeadT = 0; }  // (re)equipped: full health
    const float k0 = 2.0f / height;
    if (compDeadT > 0) {  // companionDie -> _compUpdateRespawns: absent for 20 s, returns at full health
        if ((compDeadT -= dt) <= 0) {
            compDeadT = 0; compHp = compMaxHp; compSinceHit = 0; compSpawnT = .8f;
            emit(EvType::Cue, compX, compY, 0, 1, 1, 1, CUE_COMP_SND, CS_COMP_RETURN);  // companionSfx comp_return
            compPlaced = false; moveCompanion(0);
            emit(EvType::Teleport, compX, compY, 16, comp.cr, comp.cg, comp.cb);
        }
        return;
    }
    compHitFlash = std::max(0.0f, compHitFlash - dt); compTouchCd = std::max(0.0f, compTouchCd - dt);
    if ((compSinceHit += dt) > 3 && compHp < compMaxHp) compHp = std::min(compMaxHp, compHp + compMaxHp * .02f * dt);
    {  // companionCheckContact
        moveCompanion(dt);
        const float px = compX, py = compY;
        if (compTouchCd <= 0)
            for (const Enemy& e : enemies) {
                if (e.hp <= 0) continue;
                const float rr = (e.r + 14) * k0;
                if ((px - e.x) * (px - e.x) + (py - e.y) * (py - e.y) < rr * rr) {
                    compHp -= kEnemyDefs[e.type].touch; compHitFlash = .3f; compTouchCd = .8f; compSinceHit = 0;
                    emit(EvType::Cue, px, py, 0, 1, 1, 1, CUE_COMP_HIT);  // companion_hit (companionSfx comp_hurt)
                    if (compHp <= 0) {
                        compHp = 0; compDeadT = 20; compFireAnim = 0;
                        emit(EvType::Explosion, px, py, 30, 1.0f, .30f, .43f, 0, EV_SILENT); emit(EvType::Cue, px, py, 0, 1, 1, 1, CUE_COMP_DOWN);  // companion_down
                        return;
                    }
                    break;
                }
            }
    }
    const float cx = compX, cy = compY;
    updateCompanionSkill(dt, cx, cy);
    compFireAnim = std::max(0.0f, compFireAnim - dt);
    {   // trail sampling (TRAIL lengths per companion; none for pixie/firefly/aegis/tesla)
        static const int kTrailN[12] = {0, 10, 0, 8, 0, 10, 8, 9, 8, 9, 0, 14};
        const float kk = 2.0f / height;
        const float mx = compX, my = compY;
        compSpeed = dt > 0 ? std::hypot(mx - compPrevX, my - compPrevY) / kk / dt : 0;
        compPrevX = mx; compPrevY = my;
        const int n = kTrailN[companionIndex];
        compTrailT -= dt;
        if (compTrailT <= 0) {
            compTrailT = .03f;
            if (n > 0 && compSpeed > 40 && compDeadT <= 0) { compTrail.push_back({mx, my}); if ((int)compTrail.size() > n) compTrail.erase(compTrail.begin()); }
            else if (!compTrail.empty()) compTrail.erase(compTrail.begin());
        }
    }
    compSpawnT = std::max(0.0f, compSpawnT - dt);
    for (size_t i = skFx.size(); i-- > 0;) {  // companionSkills.js tick: expire + move/drag pieces
        SkFx& f = skFx[i];
        f.t -= dt;
        if (f.t <= 0) { skFx.erase(skFx.begin() + (long)i); continue; }
        if (f.k == 'p') { f.x += f.vx * dt; f.y += f.vy * dt; const float dr = std::max(0.0f, 1 - f.drag * dt); f.vx *= dr; f.vy *= dr; f.rot += f.vr * dt; }
    }
    companionTimer_ -= dt;
    if (companionTimer_ > 0) return;
    if (comp.behavior == 4) {  // companions.js _compShield: delete the enemy bullet nearest to the player inside radius 130 px (mines excluded), then cool down fireRate (0.4 s)
        const float R = 130.0f * 2 / height;
        int best = -1; float bd = R * R;
        for (int i = (int)bullets.size() - 1; i >= 0; i--) {
            const Bullet& b = bullets[i];
            if (!b.enemy || b.mine) continue;
            const float dx = b.x - playerX, dy = b.y - playerY, d = dx * dx + dy * dy;
            if (d < bd) { bd = d; best = i; }
        }
        if (best < 0) { companionTimer_ = .05f; return; }
        const Bullet b = bullets[best];
        emit(EvType::Explosion, b.x, b.y, 6, comp.cr, comp.cg, comp.cb, 0, EV_SILENT);
        bullets.erase(bullets.begin() + best);
        if (synergyActive() && (synCombos >> SC_IRONWALL & 1) && !b.shell && std::hypot(b.vx, b.vy) > 1e-4f) {  // iron wall (docs/SYNERGY_PLAN.md): the blocked bolt flies back as a player bolt
            Bullet r{};
            r.x = b.x; r.y = b.y; r.vx = -b.vx; r.vy = -b.vy; r.life = 1.2f; r.r = std::max(3.0f, b.r); r.damage = std::max(8.0f, b.damage * 1.5f);
            r.enemy = false; r.kind = KIND_COMPANION; r.pierce = 0; r.lastUid = -1;
            bullets.push_back(r);
            emit(EvType::Explosion, b.x, b.y, 14, .43f, .9f, .75f, 0, EV_SILENT);
        }
        emit(EvType::Cue, cx, cy, 0, 1, 1, 1, CUE_COMP_SND, CS_AEGIS_BLOCK);
        companionTimer_ = comp.interval; compFireAnim = .25f;
        return;
    }

    int target = -1;
    float td = 1e9f;
    const float range = comp.range * 2 / height;
    for (int i = 0; i < (int)enemies.size(); i++) {
        const float dx = enemies[i].x - cx, dy = enemies[i].y - cy, d = dx * dx + dy * dy;
        if (enemies[i].hp > 0 && d < td && d < range * range) { td = d; target = i; }
    }
    if (target >= 0 && comp.damage > 0) {
        const Enemy& t = enemies[target];
        const float dx = t.x - cx, dy = t.y - cy, d = std::max(.001f, std::hypot(dx, dy));
        const float v = 780 * 2 / height;
        static const float kAtkCharge[kCompanionCount] = {0, 2, 1, 0, 0, 2, 4, 12, 6.5f, 2, 5, 15};
        compCharge_ = std::min(100.0f, compCharge_ + kAtkCharge[companionIndex]);          // companionAttack hook
        if (comp.behavior == 5 && compFren_ > 0) playerHp = std::min(playerMaxHp, playerHp + .6f * 2);  // bat frenzy lifesteal
        bullets.push_back({cx, cy, dx / d * v, dy / d * v, 1.5f, 4, comp.damage * (compRage_ > 0 ? 1.6f : 1.0f), false, KIND_COMPANION});
        if (comp.behavior == 8) {  // tesla: chain to nearby enemies
            for (int j = 0; j < (int)enemies.size(); j++)
                if (j != target && enemies[j].hp > 0 &&
                    std::hypot(enemies[j].x - t.x, enemies[j].y - t.y) < 180 * 2 / height)
                    enemies[j].hp -= comp.damage * .65f;
        }
        if (comp.behavior == 9) {  // phoenix (companions.js 'meteor'): no bolt; a strike 0.65 s later on the densest cluster, explode r120 + fire patch r85 / 3 s / 10
            bullets.pop_back();
            const float R2 = (120 * .9f * 2 / height) * (120 * .9f * 2 / height), rg2 = range * range;
            int best = -1, bestN = -1; float bestD = 1e18f;
            for (int i = 0; i < (int)enemies.size(); i++) {  // _compBestCluster
                if (enemies[i].hp <= 0) continue;
                const float ex = enemies[i].x - cx, ey = enemies[i].y - cy, dc = ex * ex + ey * ey;
                if (dc > rg2) continue;
                int n = 0;
                for (const Enemy& o : enemies) { const float ox = o.x - enemies[i].x, oy = o.y - enemies[i].y; if (o.hp > 0 && ox * ox + oy * oy < R2) n++; }
                if (n > bestN || (n == bestN && dc < bestD)) { bestN = n; bestD = dc; best = i; }
            }
            const Enemy& tg = enemies[best >= 0 ? best : target];
            CompStrike st{tg.x, tg.y, .65f, 120, comp.damage * (compRage_ > 0 ? 1.6f : 1.0f)};
            st.fireR = 85; st.fireDur = 3; st.fireDmg = 10;
            compStrikes_.push_back(st);
        }
        switch (comp.behavior) {
            case 2: bullets.back().pierce = 1; if (rnd(0, 1) < .30f) bullets.back().burnD = 6; break;  // firefly: piercing bolt, 30% burn 6/tick (config burnChance/burnDamage)
            case 5: playerHp = std::min(playerMaxHp, playerHp + (comp.hp >= 100 ? 1.5f : .8f)); break;  // bat/wolf: bite heals
            case 6: for (auto& e : enemies)                                              // frost: chill nearby enemies
                        if (e.hp > 0 && std::hypot(e.x - t.x, e.y - t.y) < 130 * 2 / height) e.slow = 2.5f;
                    emit(EvType::Explosion, t.x, t.y, 30, .6f, .9f, 1.0f); break;
            case 7: {  // mortar: slow shell (420 px/s, life min(1.6, d/420+.03)) that blasts on the first enemy or when it arrives (r 95)
                Bullet& sh = bullets.back();
                const float sp = 420.0f * 2 / height, dpx = std::max(30.0f, d * height / 2);
                sh.vx = dx / d * sp; sh.vy = dy / d * sp; sh.r = 6; sh.damage = 4; sh.life = std::min(1.6f, dpx / 420.0f + .03f);
                sh.exR = 95; sh.exDmg = comp.damage * (compRage_ > 0 ? 1.6f : 1.0f);
                break;
            }
            default: break;
        }
        if (companionIndex == 2 || companionIndex == 9) {  // companions.js burner (450 px/s, homing .4) / sniper (800 px/s, life 2, homing .6, 30% crit x2)
            Bullet& cb = bullets.back();
            const float sp = (companionIndex == 2 ? 450.0f : 800.0f) * 2 / height;
            cb.vx = dx / d * sp; cb.vy = dy / d * sp; cb.pHoming = companionIndex == 2 ? .4f : .6f;
            if (companionIndex == 9) { cb.life = 2.0f; if (rnd(0, 1) < .30f) { cb.crit = true; cb.damage *= 2; } }
        }
        {   // companions.js: each attack plays its own sound (pixie / aegis have none here)
            static const int kAtkSnd[kCompanionCount] = {-1, CS_DRONE_SHOT, CS_FIREFLY_SHOT, -1, -1, CS_BAT_SWOOP, CS_WOLF_BITE, CS_FROST_NOVA, CS_MORTAR_FIRE, CS_OWL_SHOT, CS_TESLA_ZAP, CS_PHOENIX_CALL};
            if (kAtkSnd[companionIndex] >= 0) emit(EvType::Cue, cx, cy, 0, 1, 1, 1, CUE_COMP_SND, kAtkSnd[companionIndex]);
        }
        {   // muzzle burst at the companion's nose in its own colour (no RNG: replays stay identical); heavier for mortar / tesla / bat
            static const int kHex[kCompanionCount] = {0x7dffb0, 0x52f7ff, 0xffd166, 0xff5c9a, 0x4d9fff, 0xff4d6d, 0xa0d8ff, 0x9be7ff, 0xff9f43, 0xc77dff, 0xffe66d, 0xff6a2b};
            if (companionIndex != 4) {
                const float mx = cx + dx / d * 16 * 2 / height, my = cy + dy / d * 16 * 2 / height;
                skFlash(mx, my, 20, .12f, kHex[companionIndex]);
                skRing(mx, my, 4, companionIndex == 8 || companionIndex == 10 ? 46 : 30, .18f, kHex[companionIndex], 2);
            }
        }
        companionTimer_ = comp.interval; compFireAnim = .2f;
        if ((compOc_ > 0 || compFren_ > 0) && companionTimer_ > comp.interval * .3f) companionTimer_ = comp.interval * .3f;
    } else if (comp.behavior == 3 && playerHp < playerMaxHp) {  // medic
        playerHp = std::min(playerMaxHp, playerHp + 4);
        emit(EvType::Cue, cx, cy, 0, 1, 1, 1, CUE_COMP_SND, CS_MEDIC_HEAL);
        companionTimer_ = comp.interval; compFireAnim = .2f;
    }
}

// companions.js _compMove (+ _compPickGoal): wander inside a ring around the player, leash, dodge enemy bullets, keep away from enemies,
// retreat at low health, kite/strafe for ranged companions, emergency dash. px quantities are converted with k (world units per px).
void Game::moveCompanion(float dt) {
    auto crnd = [&]() { compRng_ = compRng_ * 1664525u + 1013904223u; return (float)(compRng_ >> 8) / 16777216.0f; };  // own stream: roaming must not shift the gameplay RNG
    const CompanionDef& comp = kCompanions[companionIndex];
    const float k = 2.0f / height, R = comp.orbit * k, rMax = R * 1.7f;
    if (!compPlaced) {
        compPlaced = true; compGt = -1; compVx = compVy = 0;
        const float a = crnd() * 6.2831853f;
        compX = playerX + std::cos(a) * R; compY = playerY + std::sin(a) * R;
    }
    const float maxSp = std::max(170.0f, base::SPEED * speedMul() * 1.2f) * k;
    const bool melee = comp.behavior == 5;
    // current target: nearest living enemy inside the weapon range
    const Enemy* tg = nullptr; float tdd = comp.range * k; tdd *= tdd;
    for (const Enemy& e : enemies) { const float dx = e.x - compX, dy = e.y - compY, dd = dx * dx + dy * dy; if (e.hp > 0 && dd <= tdd) { tdd = dd; tg = &e; } }
    // owner: each companion keeps its own station instead of roaming at random around the player. The stance is an anchor relative
    // to where the ship is heading (smoothed), with a slow drift so it never looks pinned; shooters then kite/strafe on top (below).
    float gx, gy;
    {
        static const float kDist[12] = {.9f, .85f, 1.0f, .55f, .7f, .9f, .9f, .9f, 1.35f, 1.0f, .8f, 1.2f};
        static const float kSide[12] = {.9f, -.8f, .6f, -.4f, 0.0f, 1.0f, -.9f, .7f, -.6f, -1.0f, .8f, .5f};  // radians off "behind the ship"
        float bx = touchActive ? -moveDx : -compFx, by = touchActive ? -moveDy : -compFy;
        const float bl = std::max(1e-6f, std::hypot(bx, by)); bx /= bl; by /= bl;
        const float fk = 1 - std::exp(-1.6f * dt);
        compFx += (bx - compFx) * fk; compFy += (by - compFy) * fk;
        compDrift += dt;
        const int ci = companionIndex;
        float ang = std::atan2(compFy, compFx) + kSide[ci] + .28f * std::sin(compDrift * .7f + ci * 1.7f);
        float rr = R * kDist[ci] * (1 + .12f * std::sin(compDrift * .9f + ci));
        if (comp.behavior == 4) {  // aegis stands between the ship and the nearest threat (enemy bullet first, then enemy)
            float tx = 0, ty = 0, bd2 = 1e12f; bool found = false;
            for (const Bullet& b : bullets) { if (!b.enemy || b.mine) continue; const float d2 = (b.x - playerX) * (b.x - playerX) + (b.y - playerY) * (b.y - playerY); if (d2 < bd2 && d2 < 300 * 300 * k * k) { bd2 = d2; tx = b.x; ty = b.y; found = true; } }
            if (!found) for (const Enemy& e : enemies) { if (e.hp <= 0) continue; const float d2 = (e.x - playerX) * (e.x - playerX) + (e.y - playerY) * (e.y - playerY); if (d2 < bd2 && d2 < 450 * 450 * k * k) { bd2 = d2; tx = e.x; ty = e.y; found = true; } }
            if (found) { ang = std::atan2(ty - playerY, tx - playerX); rr = R * .75f; }
        }
        rr = std::max(rr, 64.0f * k);  // owner: a companion never stands under the ship: at least 64 px from its centre
        gx = playerX + std::cos(ang) * rr; gy = playerY + std::sin(ang) * rr;
    }
    if (melee && tg && std::hypot(tg->x - playerX, tg->y - playerY) < R * 3.2f) {
        const float stand = std::max(comp.range * .7f * k, (tg->r + 26) * k), ang = std::atan2(compY - tg->y, compX - tg->x);
        gx = tg->x + std::cos(ang) * stand; gy = tg->y + std::sin(ang) * stand;
    }
    {  // leash
        const float dpx = gx - playerX, dpy = gy - playerY, dp = std::hypot(dpx, dpy), leash = rMax * 1.5f;
        if (dp > leash) { gx = playerX + dpx / dp * leash; gy = playerY + dpy / dp * leash; }
    }
    float dx = gx - compX, dy = gy - compY, d = std::hypot(dx, dy), dvx = 0, dvy = 0;
    if (d > 4 * k) { const float s = std::min(1.0f, d / (70 * k)) * maxSp; dvx = dx / d * s; dvy = dy / d * s; }
    const float cpx = compX - playerX, cpy = compY - playerY, cp = std::hypot(cpx, cpy);
    if (cp > rMax * 2.2f) { dvx = -cpx / cp * maxSp * 1.6f; dvy = -cpy / cp * maxSp * 1.6f; }
    int n = 0;
    for (int i = (int)bullets.size() - 1; i >= 0 && n < 8; i--) {  // dodge enemy bullets
        const Bullet& b = bullets[i];
        if (!b.enemy || b.mine) continue;
        const float rx = compX - b.x, ry = compY - b.y;
        if (rx * rx + ry * ry > 22500 * k * k) continue;
        const float vv = b.vx * b.vx + b.vy * b.vy;
        if (vv < k * k) continue;
        const float tt = (rx * b.vx + ry * b.vy) / vv;
        if (tt < 0 || tt > .7f) continue;
        const float qx = rx - b.vx * tt, qy = ry - b.vy * tt, dq = std::hypot(qx, qy), safe = (34 + b.r) * k;
        if (dq > safe) continue;
        n++;
        float nx, ny;
        if (dq < .001f * k) { nx = -b.vy; ny = b.vx; const float l = std::hypot(nx, ny); if (l > 0) { nx /= l; ny /= l; } }
        else { nx = qx / dq; ny = qy / dq; }
        const float w = (1 - tt / .7f) * 1.8f + .4f;
        dvx += nx * maxSp * w; dvy += ny * maxSp * w;
    }
    for (const Enemy& e : enemies) {  // keep away from nearby enemies
        if (e.hp <= 0) continue;
        const float rx = compX - e.x, ry = compY - e.y, lim = (e.r + (melee ? 38 : 70)) * k, d2 = rx * rx + ry * ry;
        if (d2 > lim * lim || d2 < .01f * k * k) continue;
        const float dd = std::sqrt(d2), w = (1 - dd / lim) * 1.4f;
        dvx += rx / dd * maxSp * w; dvy += ry / dd * maxSp * w;
    }
    compPan = std::max(0.0f, compPan - dt);
    const float hpR = compHp / std::max(1.0f, compMaxHp);
    if (hpR < .35f) {  // retreat behind the player, away from the nearest enemy
        const Enemy* ne = nullptr; float nd = 1e12f;
        for (const Enemy& e : enemies) { if (e.hp <= 0) continue; const float d2 = (e.x - compX) * (e.x - compX) + (e.y - compY) * (e.y - compY); if (d2 < nd) { nd = d2; ne = &e; } }
        if (ne && nd < 360000 * k * k) {
            const float ax = compX - ne->x, ay = compY - ne->y, al = std::max(1e-6f, std::hypot(ax, ay));
            const float bx = playerX - compX, by = playerY - compY, bl = std::max(1e-6f, std::hypot(bx, by));
            dvx = dvx * .3f + (ax / al * .7f + bx / bl * .5f) * maxSp * 1.3f;
            dvy = dvy * .3f + (ay / al * .7f + by / bl * .5f) * maxSp * 1.3f;
        }
    }
    if (!melee && tg && comp.range > 0) {  // kite at 65% of the range and strafe
        const float tx = compX - tg->x, ty = compY - tg->y, td = std::max(1e-6f, std::hypot(tx, ty)), ideal = comp.range * .65f * k, kx = tx / td, ky = ty / td;
        if (td < ideal) { dvx += kx * maxSp * (1 - td / ideal) * 1.2f; dvy += ky * maxSp * (1 - td / ideal) * 1.2f; }
        if ((compStrafeT -= dt) <= 0) { compStrafeDir = crnd() < .5f ? -1.0f : 1.0f; compStrafeT = .7f + crnd() * 1.3f; }
        dvx += -ky * compStrafeDir * maxSp * .45f; dvy += kx * compStrafeDir * maxSp * .45f;
    }
    if (compDashCd > 0) compDashCd -= dt;
    if (compDashCd <= 0) {  // emergency dash when a bullet is very close
        int n2 = 0;
        for (int i = (int)bullets.size() - 1; i >= 0 && n2 < 10; i--) {
            const Bullet& b = bullets[i];
            if (!b.enemy || b.mine) continue;
            const float rx = compX - b.x, ry = compY - b.y;
            if (rx * rx + ry * ry > 3600 * k * k) continue;
            n2++;
            const float vl = std::max(1e-9f, std::hypot(b.vx, b.vy)), sgn = (rx * -b.vy + ry * b.vx) >= 0 ? 1.0f : -1.0f;
            compVx += (-b.vy / vl) * sgn * maxSp * 1.6f; compVy += (b.vx / vl) * sgn * maxSp * 1.6f;
            compDashCd = 1.1f; compPan = .25f;
            break;
        }
    }
    const float dm = std::hypot(dvx, dvy), cap = maxSp * 1.8f;
    if (dm > cap) { dvx = dvx / dm * cap; dvy = dvy / dm * cap; }
    const float sm = 1 - std::exp(-7 * dt);
    compVx += (dvx - compVx) * sm; compVy += (dvy - compVy) * sm;
    compX += compVx * dt; compY += compVy * dt;
    {  // owner: and it is pushed out gently if the dodging / chasing brought it back over the ship (it used to hide beneath it)
        const float sx = compX - playerX, sy = compY - playerY, sd = std::hypot(sx, sy), minD = 68.0f * k;
        if (sd < minD) {
            const float ux = sd > 1e-6f ? sx / sd : std::cos(compDrift), uy = sd > 1e-6f ? sy / sd : std::sin(compDrift), f = std::min(1.0f, dt * 30.0f);
            compX += ux * (minD - sd) * f; compY += uy * (minD - sd) * f;
        }
    }
}

int Game::compClear(float x, float y, float rPx) {
    const float R = rPx * 2 / height; int n = 0;
    for (size_t i = bullets.size(); i-- > 0;) {
        const Bullet& b = bullets[i];
        if (!b.enemy || b.mine) continue;
        if ((b.x - x) * (b.x - x) + (b.y - y) * (b.y - y) < R * R) { bullets.erase(bullets.begin() + i); n++; }
    }
    return n;
}

// Ported from js/systems/companionSkills.js (gameplay only; its particle/ring effects belong to Fx). Pixel quantities are
// converted with k = 2/height like the rest of the core. Differences forced by the native bullet model: no per-bullet
// burn/homing flags (firefly embers and owl arrows fly straight, owl aims exactly at its targets).
void Game::updateCompanionSkill(float dt, float cx, float cy) {
    const float k = 2.0f / height;
    const int ci = companionIndex;
    const CompanionDef& comp = kCompanions[ci];
    static const float kPassive[kCompanionCount] = {3.6f, .8f, .5f, 3.0f, 4.0f, .5f, .5f, .5f, .5f, .5f, .5f, .5f};
    const float baseDmg = comp.damage > 0 ? comp.damage : 10;

    // --- timers (tickTimers)
    if (compRage_ > 0) compRage_ -= dt;
    if (compOc_ > 0) compOc_ -= dt;
    if (compFren_ > 0) compFren_ -= dt;
    if (compRegen_ > 0) { compRegen_ -= dt; playerHp = std::min(playerMaxHp, playerHp + playerMaxHp * .03f * dt); }
    if (compDome_ > 0) { compDome_ -= dt; compClear(playerX, playerY, 200); }
    if (compSurge_ > 0) {
        compSurge_ -= dt;
        const float st = 900 * dt * k;
        for (auto& o : orbs) {
            const float dx = playerX - o.x, dy = playerY - o.y, d = std::hypot(dx, dy);
            if (d < 800 * k && d > 12 * k) { o.x += dx / d * st; o.y += dy / d * st; }
        }
    }
    for (size_t i = compStrikes_.size(); i-- > 0;) {  // mortar shells
        compStrikes_[i].t -= dt;
        if (compStrikes_[i].t <= 0) { const CompStrike s = compStrikes_[i]; compStrikes_.erase(compStrikes_.begin() + i); explode(s.x, s.y, s.r, s.dmg); spawnFirePatch(s.x, s.y, s.fireR, s.fireDur, s.fireDmg); }
    }

    // --- charge
    if (compSkCd_ > 0) compSkCd_ -= dt;
    if (compCharge_ < 100 && !enemies.empty()) compCharge_ = std::min(100.0f, compCharge_ + kPassive[ci] * dt);
    if (compCharge_ < 100 || compSkCd_ > 0) return;

    auto near = [&](float x, float y, float rPx) {  // enemiesIn(): indices of living enemies whose edge is within rPx
        std::vector<int> out;
        for (int i = 0; i < (int)enemies.size(); i++) {
            if (enemies[i].hp <= 0) continue;
            const float rr = (rPx + enemies[i].r) * k, dx = enemies[i].x - x, dy = enemies[i].y - y;
            if (dx * dx + dy * dy <= rr * rr) out.push_back(i);
        }
        return out;
    };
    auto bossIn = [&](float x, float y, float rPx) {
        if (!boss.active || boss.hp <= 0) return false;
        const float rr = (rPx + boss.r) * k, dx = boss.x - x, dy = boss.y - y;
        return dx * dx + dy * dy <= rr * rr;
    };
    auto bulletsNear = [&](float x, float y, float rPx) {
        int n = 0; const float R = rPx * k;
        for (const auto& b : bullets) if (b.enemy && !b.mine && (b.x - x) * (b.x - x) + (b.y - y) * (b.y - y) < R * R) n++;
        return n;
    };
    const float hpFrac = playerHp / playerMaxHp;
    bool ready = false;
    switch (ci) {
        case 0: ready = orbs.size() >= 4; break;
        case 1: case 2: ready = near(cx, cy, ci == 1 ? 360 : 320).size() >= 2; break;
        case 3: ready = hpFrac < .6f; break;
        case 4: ready = bulletsNear(playerX, playerY, 320) >= 4 || near(playerX, playerY, 150).size() >= 2; break;
        case 5: ready = near(cx, cy, 230).size() >= 1; break;
        case 6: ready = near(cx, cy, 260).size() >= 3 || bossIn(cx, cy, 300); break;
        case 7: ready = near(cx, cy, 520).size() >= 4 || bossIn(cx, cy, 520); break;
        case 8: ready = near(cx, cy, 520).size() >= 3; break;
        case 9: ready = near(cx, cy, 650).size() >= 2; break;
        case 10: ready = near(cx, cy, 320).size() >= 2; break;
        case 11: ready = near(cx, cy, 320).size() >= 3 || hpFrac < .35f; break;
    }
    if (!ready) return;

    compCharge_ = 0; compUses_++; compSkCd_ = 3; compFireAnim = .3f;
    const float pw = 1 + .08f * std::min(5, compUses_ - 1);
    auto shot = [&](float a, float speedPx, float dmg, float rPx, float life, bool crit) {
        Bullet b{cx + std::cos(a) * 14 * k, cy + std::sin(a) * 14 * k, std::cos(a) * speedPx * k, std::sin(a) * speedPx * k, life, rPx, dmg, false, KIND_COMPANION};
        b.crit = crit; bullets.push_back(b);
    };
    switch (ci) {
        case 0:  // pixie: pull every orb to the player, +6% HP
            for (auto& o : orbs) { o.x = playerX + rnd(-14, 14) * k; o.y = playerY + rnd(-14, 14) * k; }
            compSurge_ = 4 * pw; playerHp = std::min(playerMaxHp, playerHp + playerMaxHp * .06f * pw);
            break;
        case 1: for (int i = 0; i < 14; i++) shot(i / 14.0f * 2 * kPi, 560, baseDmg * pw, 4, 1.1f, false); compOc_ = 3.2f * pw; break;
        case 2: for (int i = 0; i < 10; i++) shot(i / 10.0f * 2 * kPi, 380, baseDmg * pw * 1.5f, 5, 2.2f, false); break;
        case 3: playerHp = std::min(playerMaxHp, playerHp + playerMaxHp * .35f * pw); compRegen_ = 4; compClear(playerX, playerY, 280); break;
        case 4: compDome_ = 4 * pw; compClear(playerX, playerY, 210); break;
        case 5: compFren_ = 5 * pw; break;
        case 6: {
            for (int i : near(cx, cy, 260)) {
                Enemy& e = enemies[i]; const float dx = e.x - cx, dy = e.y - cy, d = std::max(.0001f, std::hypot(dx, dy));
                e.x += dx / d * 110 * k; e.y += dy / d * 110 * k; e.hp -= baseDmg * pw * 1.8f;
            }
            compRage_ = 6 * pw;
            break;
        }
        case 7:
            for (int i : near(cx, cy, 520)) { enemies[i].hp -= baseDmg * pw * 1.8f; enemies[i].frozen = std::max(enemies[i].frozen, 3 * pw); }
            if (bossIn(cx, cy, 520)) boss.hp -= baseDmg * pw * 3.0f;
            break;
        case 8: {
            auto list = near(cx, cy, 520);
            for (int i = 0; i < 7 && !list.empty(); i++) {
                const Enemy& e = enemies[list[(size_t)rnd(0, (float)list.size() - .001f)]];
                const float t = .55f + i * .22f;
                compStrikes_.push_back({e.x + rnd(-40, 40) * k, e.y + rnd(-40, 40) * k, t, 95, baseDmg * pw * 1.2f});
            }
            break;
        }
        case 9: {
            auto list = near(cx, cy, 650);
            std::sort(list.begin(), list.end(), [&](int a, int b) { return std::hypot(enemies[a].x - cx, enemies[a].y - cy) < std::hypot(enemies[b].x - cx, enemies[b].y - cy); });
            if (list.size() > 8) list.resize(8);
            for (int i : list) shot(std::atan2(enemies[i].y - cy, enemies[i].x - cx), 900, baseDmg * pw * 2.4f, 4, 2.5f, true);
            break;
        }
        case 10:
            for (int ch = 0; ch < 2; ch++) {
                auto list = near(cx, cy, 360);
                if (list.empty()) continue;
                int cur = list[0];
                if (ch == 0) { float bd = 1e9f; for (int i : list) { const float d = std::hypot(enemies[i].x - cx, enemies[i].y - cy); if (d < bd) { bd = d; cur = i; } } }
                else cur = list[(size_t)rnd(0, (float)list.size() - .001f)];
                std::vector<int> hit; float d = baseDmg * pw * 2.2f;
                std::vector<std::pair<float, float>> bpts{{cx, cy}};
                for (int j = 0; j < 9 && cur >= 0; j++) {
                    enemies[cur].hp -= d; hit.push_back(cur); d *= .92f; bpts.push_back({enemies[cur].x, enemies[cur].y});
                    int nxt = -1; float bd = 1e9f;  // nearest not yet hit within 220px of the current target
                    for (int i : near(enemies[cur].x, enemies[cur].y, 220)) {
                        if (std::find(hit.begin(), hit.end(), i) != hit.end()) continue;
                        const float dd = std::hypot(enemies[i].x - enemies[cur].x, enemies[i].y - enemies[cur].y);
                        if (dd < bd) { bd = dd; nxt = i; }
                    }
                    cur = nxt;
                }
                skBolt(bpts, .5f, 0xffe66d);
            }
            break;
        case 11:
            for (int i : near(cx, cy, 280)) enemies[i].hp -= baseDmg * pw * 3.0f;
            if (bossIn(cx, cy, 280)) boss.hp -= baseDmg * pw * 3.0f;
            spawnFirePatch(cx, cy, 200, 4, 10 * 1.5f);  // fireDamage 10 (config default) x1.5
            playerHp = std::min(playerMaxHp, playerHp + playerMaxHp * .2f * pw);
            break;
    }
    companionSkillFx(ci, cx, cy);
    emit(EvType::Cue, cx, cy, 0, 1, 1, 1, CUE_COMP_SND, CS_SKILL0 + ci);  // companionSfx skill_<id>
    emit(EvType::Explosion, cx, cy, 40, comp.cr, comp.cg, comp.cb);
}

// ---- companionSkills.js FX layer ---------------------------------------------------------------------------------
namespace {
void hexRgb(int hex, float& r, float& g, float& b) { r = ((hex >> 16) & 255) / 255.0f; g = ((hex >> 8) & 255) / 255.0f; b = (hex & 255) / 255.0f; }
}  // namespace
void Game::skRing(float x, float y, float r0, float r1, float t, int hex, float w) {
    if (skFx.size() >= 220) return;
    SkFx f; f.k = 'r'; f.x = x; f.y = y; f.r0 = r0; f.r1 = r1; f.t = f.max = t; f.w = w; hexRgb(hex, f.cr, f.cg, f.cb); skFx.push_back(f);
}
void Game::skFlash(float x, float y, float r, float t, int hex) {
    if (skFx.size() >= 220) return;
    SkFx f; f.k = 'f'; f.x = x; f.y = y; f.s = r; f.t = f.max = t; hexRgb(hex, f.cr, f.cg, f.cb); skFx.push_back(f);
}
void Game::skBolt(const std::vector<std::pair<float, float>>& pts, float t, int hex) {
    if (skFx.size() >= 220) return;
    SkFx f; f.k = 'b'; f.pts = pts; f.t = f.max = t; hexRgb(hex, f.cr, f.cg, f.cb); skFx.push_back(f);
}
void Game::skPieces(float x, float y, int n, int kind, float sp, float life, float s, int hex, float drag, float up) {
    const float k = 2.0f / height;
    for (int i = 0; i < n && skFx.size() < 220; i++) {
        SkFx f; f.k = 'p'; f.kind = kind;
        const float a = rnd(0, 2 * kPi), v = rnd(sp * .35f, sp);
        f.x = x; f.y = y; f.vx = std::cos(a) * v * k; f.vy = (std::sin(a) * v + up) * k;
        f.rot = rnd(0, 2 * kPi); f.vr = rnd(-6, 6); f.s = s * rnd(.7f, 1.3f); f.t = life * rnd(.7f, 1.15f); f.max = life; f.drag = drag;
        hexRgb(hex, f.cr, f.cg, f.cb); skFx.push_back(f);
    }
}
// piece kinds: 0 shard 1 dot 2 spark 3 plus 4 feather 5 bat 6 hex 7 circ
void Game::companionSkillFx(int ci, float cx, float cy) {
    const float px = playerX, py = playerY;
    switch (ci) {
        case 0: skRing(px, py, 20, 360, .7f, 0x7dffb0, 3); skRing(px, py, 10, 240, .5f, 0xffffff, 2); skPieces(px, py, 24, 2, 200, .9f, 3, 0xbaffd8); break;
        case 1: skRing(cx, cy, 8, 90, .4f, 0x52f7ff, 3); skFlash(cx, cy, 40, .25f, 0x52f7ff); break;
        case 2: skRing(cx, cy, 6, 80, .45f, 0xffd166, 3); skPieces(cx, cy, 18, 2, 150, .8f, 3, 0xffd166); break;
        case 3: skRing(px, py, 20, 300, .7f, 0xff5c9a, 4); skRing(px, py, 10, 200, .5f, 0xffffff, 2); skPieces(px, py, 10, 3, 90, 1.2f, 7, 0xff9ac0, 1, -50); break;
        case 4: skRing(px, py, 30, 210, .5f, 0x4d9fff, 4); skFlash(px, py, 210, .35f, 0x4d9fff); break;
        case 5: skRing(cx, cy, 8, 100, .45f, 0xff3344, 3); skPieces(cx, cy, 10, 5, 160, .9f, 6, 0xb05cff); break;
        case 6: skRing(cx, cy, 10, 260, .6f, 0xa0d8ff, 5); skRing(cx, cy, 10, 180, .45f, 0xffffff, 3); skPieces(cx, cy, 16, 1, 220, .7f, 3, 0xcfe6ff); break;
        case 7: skRing(cx, cy, 10, 520, .8f, 0x9be7ff, 6); skRing(cx, cy, 10, 360, .6f, 0xffffff, 3); skFlash(cx, cy, 180, .35f, 0x9be7ff); skPieces(cx, cy, 26, 0, 380, .9f, 12, 0xdff6ff); break;
        case 8: skRing(cx, cy, 6, 70, .4f, 0xff9f43, 3); break;
        case 9: skRing(cx, cy, 6, 70, .4f, 0xc77dff, 3); skPieces(cx, cy, 12, 4, 140, .9f, 9, 0xe9d4ff); break;
        case 10: skRing(cx, cy, 6, 110, .4f, 0xffe66d, 3); skFlash(cx, cy, 50, .25f, 0xffffff); break;
        case 11: skRing(cx, cy, 10, 280, .8f, 0xff6a2b, 7); skRing(cx, cy, 10, 200, .6f, 0xffd25a, 4); skFlash(cx, cy, 220, .5f, 0xff8a2a); skPieces(cx, cy, 30, 1, 300, 1.1f, 3.5f, 0xffd25a, 1.5f); break;
        default: break;
    }
}

}  // namespace neon
