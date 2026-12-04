// Part C: js/entities/enemyAI.js — tactical layer. Ported literally; positions are converted to pixels (x / k),
// times use ai.now (ms of game time instead of performance.now()). See EnemyAI.h for the state.
// Not ported (UI only): the "what the boss reads" label under the boss bar and the toasts (the state is public: ai.style,
// ai.brain.confusedUntil), burst particles. ghostBehind is dead code in JS for normal enemies (_postTeleportCd exists only on bosses).
#include "Game.h"
#include "GameInternal.h"

namespace neon {

namespace {
constexpr float kTauA = 2 * 3.14159265358979f;
constexpr float kPiA = 3.14159265358979f;
// AI.cfg
constexpr float kMaxAdapt = 0.65f, kLeadCap = 0.5f, kMercyFactor = 0.35f;
constexpr double kMercyMs = 2500, kSideCdMs = 5200, kConfuseMs = 1000, kZoneCdMs = 9000;
constexpr int kMaxZoneMines = 10;
constexpr int kZone = 100;  // pseudo pattern: ring of mines

float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
float wrapA(float a) { while (a > kPiA) a -= kTauA; while (a < -kPiA) a += kTauA; return a; }

enum Kind { K_OTHER, K_MELEE, K_DASHER };
bool isMelee(int bt) {
    switch (bt) { case CHASER: case SPEEDER: case SWARM: case TANK: case ELITE: case BERSERKER: case SPLITTER: case BOMBER: return true; default: return false; }
}
bool isToken(int bt) {
    switch (bt) { case CHASER: case TANK: case ELITE: case BERSERKER: case SPLITTER: return true; default: return false; }
}
bool isRangedLead(int bt) { return bt == SHOOTER || bt == SNIPER || bt == ORBITER; }  // + story 'ranged'; the sorcerer ('homing_shooter') is excluded where used
bool isDodger(int bt) {
    switch (bt) { case SHOOTER: case SNIPER: case ORBITER: case LANCER: case HEALER: case MINELAYER: return true; default: return false; }
}

constexpr float kCell = 56;
int cellKey(int cx, int cy) { return (cx + 512) * 1024 + (cy + 512); }

// boss brain tables
bool isRapid(int p) { return p == P_SPIRAL || p == P_PINWHEEL || p == P_TWIN_SPIRAL || p == P_SPIRAL_IN; }
bool isAimed(int p) { return p == P_AIMED3 || p == P_AIMED5 || p == P_SHOTGUN || p == P_WALL || p == P_CROSS || p == P_BURST_RAPID; }
struct Danger { int pat; float v; };
// same order as the JS object (iteration order matters for the weighted pick)
constexpr Danger kDanger[] = {
    {P_CROSS, 0.02f}, {P_RADIAL, 0.033f}, {P_SHOCKWAVE, 0.093f}, {P_SPIRAL_IN, 0.103f}, {P_SPIRAL, 0.117f}, {P_PINWHEEL, 0.127f},
    {P_RING, 0.143f}, {P_RADIAL12, 0.093f}, {P_SHOTGUN, 0.157f}, {P_TWIN_SPIRAL, 0.203f}, {P_AIMED3, 0.27f}, {P_LASER_LINES, 0.28f},
    {P_HOMING, 0.54f}, {P_AIMED5, 0.70f}, {P_WALL, 0.83f}, {P_BURST_RAPID, 1.08f}};
constexpr float kDangerDefault = 0.15f;
float dangerOf(int pat) { for (const Danger& d : kDanger) if (d.pat == pat) return d.v; return kDangerDefault; }
const std::vector<int>& countersOf(AiStyle st) {
    static const std::vector<int> none, still{P_RING, P_SHOCKWAVE, P_RADIAL12, kZone}, hugger{P_SHOCKWAVE, P_RADIAL12, P_RING, P_PINWHEEL},
        circler{P_AIMED5, P_WALL, P_CROSS, P_HOMING, P_LASER_LINES}, kiter{P_HOMING, P_WALL, P_AIMED5, P_SPIRAL_IN},
        zigzag{P_SHOTGUN, P_WALL, P_RING, P_PINWHEEL};
    switch (st) { case AiStyle::Still: return still; case AiStyle::Hugger: return hugger; case AiStyle::Circler: return circler;
                  case AiStyle::Kiter: return kiter; case AiStyle::Zigzag: return zigzag; default: return none; }
}
bool has(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }
}  // namespace

// ------------------------------------------------------------------ 1) player reader
void Game::aiTick(float dt) {
    AiState& R = ai;
    const float k = 2.0f / height, inv = 1.0f / k;
    if (!boss.active) R.brain.valid = false;
    if (!R.enabled || dt <= 0) return;
    R.now += dt * 1000.0;

    // contact/bullet hits since the last tick (hp after the refunds done by update())
    if (R.havePos && playerHp < R.hp0 - 1e-6f) {
        R.mercyUntil = R.now + kMercyMs;  // mercy: adaptation weakens after every hit
        const bool touch = R.touchHit;
        if (boss.active && boss.hp > 0 && R.brain.valid && !touch) {
            R.brain.hits++;
            boss.shot = std::max(boss.shot, 0.8f);  // breathing room after a hit
        }
    }
    R.touchHit = false;
    R.hp0 = playerHp;

    const float pxv = playerX * inv, pyv = playerY * inv;
    float vx = 0, vy = 0;
    if (R.havePos) { vx = (pxv - R.lastX) / dt; vy = (pyv - R.lastY) / dt; }
    R.lastX = pxv; R.lastY = pyv; R.havePos = true;

    R.hEff = R.h * (R.now < R.mercyUntil ? kMercyFactor : 1.0f);
    const float sk = 1 - std::exp(-8 * dt);  // smoothed velocity of the last ~0.3 s
    R.vx += (vx - R.vx) * sk;
    R.vy += (vy - R.vy) * sk;

    R.acc += dt;
    if (R.acc >= 0.1f) {
        const float step = R.acc;
        R.acc = 0;
        // threatFor: the boss, else the nearest living enemy within 700 px
        bool th = false;
        float tx = 0, ty = 0;
        if (boss.active && boss.hp > 0) { th = true; tx = boss.x * inv; ty = boss.y * inv; }
        else {
            float bd = 700.0f * 700.0f;
            for (const Enemy& e : enemies) {
                if (e.hp <= 0) continue;
                const float dx = e.x * inv - pxv, dy = e.y * inv - pyv, d2 = dx * dx + dy * dy;
                if (d2 < bd) { bd = d2; th = true; tx = e.x * inv; ty = e.y * inv; }
            }
        }
        R.buf.push_back({pxv, pyv, vx, vy, th, tx, ty});
        if (R.buf.size() > 40) R.buf.erase(R.buf.begin());

        // analyze(step)
        const size_t n = R.buf.size();
        if (n >= 8) {
            const float maxSp = std::max(120.0f, base::SPEED * speedMul());
            float sp = 0, dsum = 0, wsum = 0, wabs = 0, rev = 0, lat = 0;
            int dcnt = 0;
            for (size_t i = 0; i < n; i++) {
                const AiSample& s = R.buf[i];
                const float m = std::hypot(s.vx, s.vy);
                sp += m;
                if (s.th) {
                    const float bx = s.x - s.tx, by = s.y - s.ty, b2 = bx * bx + by * by;
                    dsum += std::sqrt(b2); dcnt++;
                    if (b2 > 400 && m > 20) {
                        const float w = (bx * s.vy - by * s.vx) / b2;  // angular speed around the threat
                        wsum += w; wabs += std::fabs(w);
                    }
                }
                if (i > 0) {
                    const AiSample& q = R.buf[i - 1];
                    const float m1 = std::hypot(q.vx, q.vy);
                    if (m1 > 0.35f * maxSp && m > 0.35f * maxSp) {
                        const float dot = (q.vx * s.vx + q.vy * s.vy) / (m1 * m);
                        if (dot < -0.2f) {
                            rev++;
                            if (s.th) lat += ((s.x - s.tx) * s.vy - (s.y - s.ty) * s.vx) > 0 ? 1 : -1;
                        }
                    }
                }
            }
            const float T = n * 0.1f;
            R.speedNorm = sp / n / maxSp;
            R.avgDist = dcnt ? dsum / dcnt : 9999;
            R.omega = wsum / n;
            R.zig = rev / T;
            if (rev > 0) R.bias = R.bias * 0.7f + clampf(lat / rev, -1, 1) * 0.3f;
            const float consist = wabs > 0 ? std::fabs(wsum) / wabs : 0;

            AiStyle st = AiStyle::Mixed;
            if (R.speedNorm < 0.16f) st = AiStyle::Still;
            else if (R.avgDist < 170 && R.speedNorm < 0.9f) st = AiStyle::Hugger;
            else if (std::fabs(R.omega) > 0.45f && consist > 0.65f) st = AiStyle::Circler;
            else if (R.zig > 0.9f) st = AiStyle::Zigzag;
            else if (R.avgDist > 400 && R.speedNorm > 0.45f) st = AiStyle::Kiter;

            // stabilise: the style only changes after 3 consecutive readings
            if (st == R.style) { R.pendingN = 0; R.since += step; }
            else if (st == R.pending) {
                if (++R.pendingN >= 3) {
                    const AiStyle prev = R.style;
                    const float prevH = R.h;
                    R.style = st; R.since = 0; R.pendingN = 0;
                    // onStyleChange: breaking a habit the boss had committed to confuses it
                    AiBrain& br = R.brain;
                    if (boss.active && boss.hp > 0 && br.valid && prev != AiStyle::Mixed && prevH >= 0.6f && R.now > br.confCd) {
                        br.confusedUntil = R.now + kConfuseMs;
                        br.confCd = R.now + 6000;
                        br.committed = -1;
                        boss.shot = std::max(boss.shot, (float)(kConfuseMs / 1000 + 0.1));
                    }
                }
            } else { R.pending = st; R.pendingN = 1; }
            R.h = R.style == AiStyle::Mixed ? 0 : clampf((R.since - 0.8f) / 3.5f, 0, 1);
        }
    }
}

// ------------------------------------------------------------------ 2) melee director + per-enemy wrapper
void Game::aiDirector() {
    AiState& D = ai;
    D.grid.clear();
    if (!D.enabled) return;
    const float k = 2.0f / height, inv = 1.0f / k, ppx = playerX * inv, ppy = playerY * inv;
    std::vector<Enemy*> list;
    for (Enemy& e : enemies) {
        const int bt = behaviorOf(e.type);
        if (e.hp <= 0 || e.guard || e.noAi) continue;
        if (!(isMelee(bt) || bt == DASHER)) continue;
        if (!e.ai.init) {
            e.ai.init = true;
            D.nextFlank = -D.nextFlank;
            e.ai.flank = rnd(0, 1) < 0.25f ? 0 : D.nextFlank;
            e.ai.token = true;
            e.ai.orb = rnd(0, 1) < 0.5f ? 1 : -1;
            e.ai.dodgeCd = 0.5f + rnd(0, 1) * 2;
        }
        const int cx = (int)std::floor(e.x * inv / kCell), cy = (int)std::floor(e.y * inv / kCell);
        D.grid[cellKey(cx, cy)].push_back(&e);
        if (isToken(bt)) { const float dx = e.x * inv - ppx, dy = e.y * inv - ppy; e.ai.d2 = dx * dx + dy * dy; list.push_back(&e); }
    }
    // attack tokens: only the nearest ones press, the rest lurk and circle; more of them when the player stands still
    D.K = (float)std::min(14, 6 + (int)std::floor(wave / 8.0f)) + (D.style == AiStyle::Still ? 3 : 0);
    std::stable_sort(list.begin(), list.end(), [](const Enemy* a, const Enemy* b) { return a->ai.d2 < b->ai.d2; });
    for (size_t i = 0; i < list.size(); i++) list[i]->ai.token = (float)i < D.K;
}

namespace {
struct Threat { bool any = false; float vx = 0, vy = 0; };
}

// player bullets that will pass through (x, y, r) within `horizon` seconds (all px)
static Threat playerBulletThreat(const std::vector<Bullet>& bl, float ex, float ey, float er, float inv, float horizon) {
    Threat out;
    for (const Bullet& b : bl) {
        if (b.enemy) continue;
        const float bx = b.x * inv, by = b.y * inv, bvx = b.vx * inv, bvy = b.vy * inv;
        const float rx = ex - bx, ry = ey - by;
        if (rx > 260 || rx < -260 || ry > 260 || ry < -260) continue;
        const float v2 = bvx * bvx + bvy * bvy;
        if (v2 < 100) continue;
        const float t = (rx * bvx + ry * bvy) / v2;
        if (t < 0 || t > horizon) continue;
        const float cx = rx - bvx * t, cy = ry - bvy * t;
        const float R2 = er + (b.r > 0 ? b.r : 4) + 6;
        if (cx * cx + cy * cy < R2 * R2) { out.any = true; out.vx = bvx; out.vy = bvy; return out; }
    }
    return out;
}

Game::AiEnemyCtx Game::aiEnemyPre(Enemy& e, float dt) {
    AiEnemyCtx c;
    if (!ai.enabled || !(dt > 0) || e.hp <= 0 || e.guard || e.noAi || e.ptCd > 0) return c;
    c.on = true;
    c.kind = behaviorOf(e.type);
    if (!e.ai.init) {
        e.ai.init = true;
        ai.nextFlank = -ai.nextFlank;
        e.ai.flank = rnd(0, 1) < 0.25f ? 0 : ai.nextFlank;
        e.ai.token = true;
        e.ai.orb = rnd(0, 1) < 0.5f ? 1 : -1;
        e.ai.dodgeCd = 0.5f + rnd(0, 1) * 2;
    }
    const float inv = height / 2.0f;
    c.x0 = e.x * inv; c.y0 = e.y * inv; c.n0 = bullets.size();
    // fire coordination: no two ranged volleys at the same time (readable rhythm)
    if (isRangedLead(c.kind) && e.type != SORCERER && e.shot - dt <= 0) {
        const double gap = ai.now - ai.lastRangedFire;
        if (gap < 450) e.shot = dt + (float)((450 - gap) / 1000);
    }
    return c;
}

void Game::aiEnemyPost(Enemy& e, const AiEnemyCtx& c, float dt) {
    if (!c.on || e.hp <= 0) return;
    AiState& R = ai;
    const float k = 2.0f / height, inv = 1.0f / k;
    const int kind = c.kind;
    const float ppx = playerX * inv, ppy = playerY * inv;

    if (bullets.size() > c.n0) {
        if (isRangedLead(kind) && e.type != SORCERER) {  // leadShots: partial (50%) predictive aim
            if (R.speedNorm >= 0.25f) {
                for (size_t i = c.n0; i < bullets.size(); i++) {
                    Bullet& b = bullets[i];
                    if (!b.enemy || b.mine || b.homing > 0 || b.seek) continue;
                    const float bvx = b.vx * inv, bvy = b.vy * inv, sp = std::hypot(bvx, bvy);
                    if (sp < 50 || sp > 600) continue;
                    const float d = std::hypot(ppx - b.x * inv, ppy - b.y * inv);
                    const float T = clampf(d / sp, 0.05f, 1.2f) * 0.5f;
                    const float ang = std::atan2(ppy + R.vy * T - b.y * inv, ppx + R.vx * T - b.x * inv);
                    b.vx = std::cos(ang) * sp * k; b.vy = std::sin(ang) * sp * k;
                }
            }
            R.lastRangedFire = R.now;
        }
        if (kind == MINELAYER) {  // closes your escape path instead of mining under its own feet
            for (size_t i = c.n0; i < bullets.size(); i++) {
                Bullet& b = bullets[i];
                if (!b.mine || !b.enemy) continue;
                const float sp = std::hypot(R.vx, R.vy);
                const float ang = sp > 40 ? std::atan2(R.vy, R.vx) : std::atan2(ppy - e.y * inv, ppx - e.x * inv) + kPiA;
                const float r = 130 + rnd(0, 1) * 70;
                b.x = (ppx + std::cos(ang) * r) * k; b.y = (ppy + std::sin(ang) * r) * k;
            }
        } else if (kind == LANCER) R.lastRangedFire = R.now;
    }

    if (isMelee(kind) || kind == DASHER) {
        // ---- steerMelee: flanking + predictive aim + anti-crowding (all in px)
        AiEnemy& a = e.ai;
        float ex = e.x * inv, ey = e.y * inv;
        const float x0 = c.x0, y0 = c.y0;
        const float dx = ppx - x0, dy = ppy - y0, d = std::hypot(dx, dy);
        if (d < 1) return;
        const float ux = dx / d, uy = dy / d;
        if (kind == DASHER) {  // locks the dash direction on the predicted spot (dodgeable)
            if (e.state == 1 && !a.lockOn) {
                const float T = clampf(d / std::max(e.speed * 3, 60.0f), 0.1f, 0.6f) * 0.7f;
                const float tx = ppx + R.vx * T, ty = ppy + R.vy * T, l = std::hypot(tx - ex, ty - ey);
                const float ll = l == 0 ? 1 : l;
                a.lockOn = true; a.lockX = (tx - ex) / ll; a.lockY = (ty - ey) / ll;
            } else if (e.state == 0) a.lockOn = false;
        }
        const float mx = ex - x0, my = ey - y0, mm = std::hypot(mx, my);
        if (mm < 1e-4f) return;
        float dirx = mx / mm, diry = my / mm, mag = 1;
        if (kind == DASHER && e.state == 2 && a.lockOn) {
            if (d <= e.r + 16 + 2) return;  // moment of contact: the original recoil
            dirx = a.lockX; diry = a.lockY;
        } else {
            if ((mx * ux + my * uy) / mm < 0.55f) return;  // not approaching (retreat / recoil)
            if (d < 130) return;                           // close: straight chase
            const float f = clampf((d - 130) / 260, 0, 1);
            if (!a.token && d < 430 && d > 170) {
                // lurk: circle at ~230 px waiting for a turn
                const float tx = -uy * a.orb, ty = ux * a.orb;
                const float err = clampf((d - 230) / 120, -1, 1);
                dirx = tx * 0.8f + ux * err * 0.9f; diry = ty * 0.8f + uy * err * 0.9f;
                const float l = std::hypot(dirx, diry);
                const float ll = l == 0 ? 1 : l;
                dirx /= ll; diry /= ll; mag = 0.55f;
            } else {
                const float spd = mm / dt;
                const float T = clampf(d / std::max(spd, 60.0f), 0, 1) * 0.65f * f;
                float wx = ppx + R.vx * T - x0, wy = ppy + R.vy * T - y0;
                float wl = std::hypot(wx, wy);
                if (wl == 0) wl = 1;
                wx /= wl; wy /= wl;
                if (a.flank) {
                    const float kk = a.flank * 0.9f * f, nx = wx - wy * kk, ny = wy + wx * kk;
                    wl = std::hypot(nx, ny);
                    if (wl == 0) wl = 1;
                    wx = nx / wl; wy = ny / wl;
                }
                dirx = wx; diry = wy;
            }
        }
        ex = x0 + dirx * mm * mag;
        ey = y0 + diry * mm * mag;

        // anti-crowding (soft collisions between enemies)
        float px = 0, py = 0;
        const int cx = (int)std::floor(ex / kCell), cy = (int)std::floor(ey / kCell);
        for (int ox = -1; ox <= 1; ox++)
            for (int oy = -1; oy <= 1; oy++) {
                auto it = ai.grid.find(cellKey(cx + ox, cy + oy));
                if (it == ai.grid.end()) continue;
                for (const Enemy* o : it->second) {
                    if (o == &e || o->hp <= 0) continue;
                    const float sx = ex - o->x * inv, sy = ey - o->y * inv, sd = std::hypot(sx, sy), R2 = (e.r + o->r) * 0.9f;
                    if (sd > 0.01f && sd < R2) { const float w = (R2 - sd) / sd; px += sx * w; py += sy * w; }
                }
            }
        if (px != 0 || py != 0) {
            const float pl = std::hypot(px, py), cap = mm * 0.7f;
            const float kk = std::min(pl * 0.35f, cap) / pl;
            ex += px * kk; ey += py * kk;
        }
        e.x = ex * k; e.y = ey * k;
    } else if (isDodger(kind)) {
        // ---- enemyDodge: shooters sidestep player bullets
        AiEnemy& a = e.ai;
        if (a.dodgeT > 0) {
            a.dodgeT -= dt;
            const float sp = e.speed * 2.2f * dt;  // px
            e.x += a.sx * sp * k; e.y += a.sy * sp * k;
            return;
        }
        a.dodgeCd -= dt;
        if (a.dodgeCd > 0) return;
        const Threat thr = playerBulletThreat(bullets, e.x * inv, e.y * inv, e.r, inv, 0.45f);
        if (!thr.any) { a.dodgeCd = 0.12f; return; }
        a.dodgeCd = 2.4f + rnd(0, 1) * 1.2f;
        if (rnd(0, 1) > 0.6f) return;  // not every dodge succeeds
        float l = std::hypot(thr.vx, thr.vy);
        if (l == 0) l = 1;
        const float s = rnd(0, 1) < 0.5f ? 1.0f : -1.0f;
        a.sx = -thr.vy / l * s; a.sy = thr.vx / l * s; a.dodgeT = 0.22f;
    }
}

// ------------------------------------------------------------------ 3) boss brain
Game::AiBossCtx Game::aiBossPre(float dt) {
    AiBossCtx c;
    AiState& R = ai;
    if (!R.enabled || !(dt > 0) || boss.hp <= 0) return c;
    c.on = true;
    AiBrain& b = R.brain;
    if (!b.valid) {
        b = AiBrain();
        b.valid = true;
        b.base = b.cur = boss.pat;
        b.sideCd = R.now + 3000;
        b.zoneCd = R.now + 6000;
    }
    const float inv = height / 2.0f;
    c.x0 = boss.x * inv; c.y0 = boss.y * inv; c.n0 = bullets.size();
    const double t = R.now;
    const bool ready = boss.postTeleport <= 0 && !(boss.entrance > 0) && !boss.chargeActive;
    const bool telegraphing = boss.telegraph > 0;
    // a new move is decided before the next attack starts
    if (ready && !telegraphing && t >= b.moveUntil && (boss.shot - dt <= 0) && t >= b.confusedUntil) {
        // evaluateMove: what hit is favoured, what missed fades
        if (b.cur != kZone) {
            const float cur = b.L[b.cur] > 0 ? b.L[b.cur] : 1.0f;
            b.L[b.cur] = b.hits > 0 ? std::min(2.0f, cur * 1.2f) : std::max(0.55f, cur * 0.88f);
            b.hits = 0;
        }
        // chooseMove
        const AiStyle st = R.style;
        const float alpha = kMaxAdapt * R.hEff;
        const std::vector<int>& counters = countersOf(st);
        const float baseD = dangerOf(b.base), lo = baseD * 0.55f, hi = baseD * 1.25f + 0.04f;
        struct Cand { int pat; float w; };
        std::vector<Cand> cand;
        auto add = [&](int pat, float w) { if (w > 0) cand.push_back({pat, w * (pat < 24 && b.L[pat] > 0 ? b.L[pat] : 1.0f)}); };
        add(b.base, 2.4f);
        for (const Danger& d : kDanger) {
            if (d.pat == b.base) continue;
            if (d.v > hi || d.v < lo) continue;  // only moves within the danger range of the boss's own attack
            add(d.pat, 0.5f + (has(counters, d.pat) ? 5 * alpha : 0.0f));
        }
        if (has(counters, kZone) && alpha > 0.2f && t > b.zoneCd) cand.push_back({kZone, 6 * alpha});
        // never repeat more than twice; the base keeps at least ~30%
        const int last = b.hist.size() >= 1 ? b.hist[b.hist.size() - 1] : -1, last2 = b.hist.size() >= 2 ? b.hist[b.hist.size() - 2] : -1;
        std::vector<Cand> list;
        for (const Cand& cd : cand) if (!(cd.pat == last && cd.pat == last2)) list.push_back(cd);
        if (list.empty()) list = cand;
        float sum = 0, baseW = 0, others = 0;
        for (const Cand& cd : list) { sum += cd.w; if (cd.pat == b.base) baseW = cd.w; else others += cd.w; }
        if (baseW > 0 && baseW / sum < 0.3f) {
            const float need = 0.43f * others;
            for (Cand& cd : list) if (cd.pat == b.base) cd.w = need;
            sum = others + need;
        }
        float r = rnd(0, 1) * sum;
        int pick = list[0].pat;
        for (const Cand& cd : list) { r -= cd.w; if (r <= 0) { pick = cd.pat; break; } }
        b.hist.push_back(pick);
        if (b.hist.size() > 4) b.hist.erase(b.hist.begin());
        b.committed = (has(counters, pick) && alpha > 0.15f) ? (int)st : -1;

        b.cur = pick;
        b.moveUntil = t + (isRapid(pick) ? 2400.0 : 3200.0 + rnd(0, 1) * 2000.0);
        if (pick == kZone) {
            // zoneMines: temporary ring of mines around the player with two gaps
            int mines = 0;
            for (const Bullet& bl : bullets) if (bl.mine && bl.aiMine) mines++;
            if (mines <= kMaxZoneMines - 6) {
                const float k = 2.0f / height;
                const int N = 8, gapA = (int)std::floor(rnd(0, 1) * N), gapB = (gapA + 3 + (int)std::floor(rnd(0, 1) * 2)) % N;
                const float base0 = rnd(0, 1) * kTauA;
                for (int q = 0; q < N; q++) {
                    if (q == gapA || q == gapB) continue;
                    const float ang = base0 + q * kTauA / N;
                    Bullet m{playerX + std::cos(ang) * 150 * k, playerY + std::sin(ang) * 150 * k, 0, 0, 6.0f, 12, boss.bulletDmg, true, KIND_MINE};
                    m.mine = true; m.arm = 1.1f; m.aiMine = true;
                    bullets.push_back(m);
                }
                b.zoneCd = (float)(t + kZoneCdMs);
            }
            b.cur = b.base;
            boss.pat = b.base;
            b.moveUntil = t + 1500;
            boss.shot = std::max(boss.shot, 1.8f);
        } else boss.pat = pick;
    }
    b.cur = boss.pat;
    return c;
}

void Game::aiBossPost(const AiBossCtx& c, float dt) {
    if (!c.on || boss.hp <= 0) return;
    AiState& R = ai;
    AiBrain& b = R.brain;
    const float k = 2.0f / height, inv = 1.0f / k;
    const float ppx = playerX * inv, ppy = playerY * inv;

    // retargetBossShots: aim at the spot predicted from the player's style
    if (bullets.size() > c.n0 && isAimed(boss.pat)) {
        std::vector<size_t> idx;
        for (size_t i = c.n0; i < bullets.size(); i++) { const Bullet& q = bullets[i]; if (q.enemy && !q.mine && !(q.homing > 0) && !q.seek) idx.push_back(i); }
        if (!idx.empty()) {
            float sx = 0, sy = 0;
            for (size_t i : idx) { const float an = std::atan2(bullets[i].vy, bullets[i].vx); sx += std::cos(an); sy += std::sin(an); }
            const float center = std::atan2(sy, sx);
            const float spd = std::hypot(bullets[idx[0]].vx, bullets[idx[0]].vy) * inv;
            const float mercy = R.now < R.mercyUntil ? kMercyFactor : 1.0f;
            const float strength = (0.35f + 0.65f * R.hEff) * mercy;
            // desiredAim
            const float ebx = boss.x * inv, eby = boss.y * inv;
            const float rx = ppx - ebx, ry = ppy - eby, d = std::hypot(rx, ry) == 0 ? 1.0f : std::hypot(rx, ry);
            const float T = clampf(d / std::max(spd, 120.0f), 0.05f, 1.1f);
            float tx = ppx, ty = ppy;
            if (R.style == AiStyle::Circler && R.hEff > 0.1f) {
                const float th = R.omega * T, cc = std::cos(th), ss = std::sin(th);
                tx = ebx + rx * cc - ry * ss; ty = eby + rx * ss + ry * cc;
            } else if (R.style == AiStyle::Zigzag && R.hEff > 0.1f) {
                tx = ppx + (-ry / d) * R.bias * 70; ty = ppy + (rx / d) * R.bias * 70;  // covers the side you prefer to dodge to
            } else if (R.style == AiStyle::Still || R.style == AiStyle::Hugger) {
                // direct
            } else if (R.speedNorm > 0.3f) {
                tx = ppx + R.vx * T * 0.9f; ty = ppy + R.vy * T * 0.9f;
            }
            const float want = std::atan2(ty - eby, tx - ebx);
            const float delta = clampf(wrapA(want - center), -kLeadCap, kLeadCap) * strength;
            if (std::fabs(delta) >= 0.005f) {
                const float cc = std::cos(delta), ss = std::sin(delta);
                for (size_t i : idx) { Bullet& q = bullets[i]; const float vx = q.vx, vy = q.vy; q.vx = vx * cc - vy * ss; q.vy = vx * ss + vy * cc; }
            }
        }
    }

    // steerBoss: matches your circling, backs off from a hugger, closes on a kiter
    if (!(boss.entrance > 0) && !boss.chargeActive && !(boss.telegraph > 0) && R.hEff >= 0.2f) {
        const float dx = ppx - boss.x * inv, dy = ppy - boss.y * inv, dd = std::hypot(dx, dy), d = dd == 0 ? 1.0f : dd;
        const float ux = dx / d, uy = dy / d, budget = boss.speed * 0.55f * dt * R.hEff;
        float ox = 0, oy = 0;
        switch (R.style) {
            case AiStyle::Hugger: ox = -ux * budget; oy = -uy * budget; break;
            case AiStyle::Kiter: if (d > 300) { ox = ux * budget; oy = uy * budget; } break;
            case AiStyle::Circler: {
                const float qx = boss.x * inv - ppx, qy = boss.y * inv - ppy, ql0 = std::hypot(qx, qy), ql = ql0 == 0 ? 1.0f : ql0, s = R.omega >= 0 ? 1.0f : -1.0f;
                ox = (-qy / ql) * s * budget; oy = (qx / ql) * s * budget; break;
            }
            default: break;
        }
        boss.x += ox * k; boss.y += oy * k;
    }

    // bossSidestep: dodges player bullets (long cooldown + a small attack delay as the price)
    const double t = R.now;
    if (t < b.sideUntil) {
        const float kk = boss.speed * 2.4f * dt;
        boss.x += b.sx * kk * k; boss.y += b.sy * kk * k;
    } else if (!(t < b.sideCd || boss.telegraph > 0 || boss.chargeActive || boss.entrance > 0)) {
        b.scanAcc += dt;
        if (b.scanAcc >= 0.12f) {
            b.scanAcc = 0;
            const Threat thr = playerBulletThreat(bullets, boss.x * inv, boss.y * inv, boss.r, inv, 0.5f);
            if (thr.any) {
                b.sideCd = t + kSideCdMs;
                if (!(rnd(0, 1) < 0.3f)) {
                    float l = std::hypot(thr.vx, thr.vy);
                    if (l == 0) l = 1;
                    const float s = rnd(0, 1) < 0.5f ? 1.0f : -1.0f;
                    b.sx = -thr.vy / l * s; b.sy = thr.vx / l * s; b.sideUntil = t + 260;
                    boss.shot = std::max(boss.shot, 0.3f);
                }
            }
        }
    }
}

// wrapGuards: the guards turn into a shield facing you, rotating slower than you can circle (going around = the answer)
void Game::aiGuard(Enemy& g, float dt) {
    if (!ai.enabled || g.hp <= 0 || !g.orbitActive || !boss.active || boss.hp <= 0) return;
    const float want = std::atan2(playerY - boss.y, playerX - boss.x) + (g.guardIndex - 1) * 0.55f;
    const float diff = wrapA(want - g.orbitAngle), maxStep = 0.9f * dt;
    g.orbitAngle += clampf(diff, -maxStep, maxStep) - g.orbitSpeed * dt;  // cancels the original rotation and replaces it
}

}  // namespace neon
