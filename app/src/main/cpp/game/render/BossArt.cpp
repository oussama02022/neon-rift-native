// Designed boss art: per-boss animation + per-boss bullet look (docs/BOSS_REDESIGN_PLAN.md).
// Everything here is Renderer members, VISUAL ONLY (never mutates Game, never touches the RNG), so the simulation stays deterministic.
// To add a boss: put its cells in assets/sprites (tools/make_boss_sprites.py), add its id to bossArtHas(), add a `case` in drawBossArt()
// and (optionally) a `case` in drawBossBullet().  Bullet look id = endless boss id + 1 (Bullet::bStyle, set in Bosses.cpp).
#include <algorithm>
#include <cmath>

#include "../Renderer.h"

namespace neon {

namespace {
inline Col CC(float r, float g, float b, float a) { return {r, g, b, a}; }
inline float pulse01(float t, float f, float ph = 0) { return .5f + .5f * std::sin(t * f + ph); }
}  // namespace

bool Renderer::bossArtHas(int id) { return id == 0 || id == 1; }

// Per frame: decay the fire/recoil envelopes and kick them when the boss has just spawned bullets (fresh bullets still have ~full life).
void Renderer::bossArtTick(const Game& g, const Fx& fx) {
    float dt = fx.time - baT_;
    baT_ = fx.time;
    if (!(dt > 0) || dt > .1f) dt = .016f;
    baFire_ = std::max(0.0f, baFire_ - dt * 7.0f);
    for (float& k : baKick_) k = std::max(0.0f, k - dt * 9.0f);
    const int want = (g.boss.id % 20) + 1;
    bool fresh = false;
    for (const Bullet& b : g.bullets)
        if (b.bStyle == want && b.life > 3.38f) { fresh = true; break; }
    // hit flash (hp dropped), phase-change wave (phase rose), lean into the horizontal movement, ring wind-up spin
    if (baHp_ >= 0 && g.boss.hp < baHp_ - .01f) baHit_ = 1.0f;
    baHp_ = g.boss.hp;
    baHit_ = std::max(0.0f, baHit_ - dt * 7.0f);
    if (g.boss.phase > baPhase_ && baPhase_ > 0) baPhaseT_ = 1.0f;
    baPhase_ = g.boss.phase;
    baPhaseT_ = std::max(0.0f, baPhaseT_ - dt * 1.3f);
    const float vel = (g.boss.x - baBX_) * (vh_ * .5f) / dt;  // screen px/s
    baBX_ = g.boss.x;
    baLean_ += (std::clamp(vel * .0007f, -.1f, .1f) - baLean_) * std::min(1.0f, dt * 5.0f);
    if (g.boss.telegraph > 0) baSpinX_ += dt * 5.0f;
    if (fresh) {
        baFire_ = 1.0f;
        baSide_ ^= 1;  // alternate the arms of two-armed bosses
        baKick_[baSide_] = 1.0f;
    }
}

// body + animated detached layer of a designed boss. (jx, jy) = centre incl. entrance/telegraph shake, r = boss radius, H = half of the
// sprite quad. The source frame (1254 px) is 97% of the cell, so `u` = half of that frame in screen px.
void Renderer::drawBossArt(const Game& g, const Fx& fx, float jx, float jy, float r, float entScale, int phase, Rgb accent, float flashA) {
    const int id = g.boss.id % 20;
    const float t = fx.time, ph = id * 1.7f;
    const float H = r * 1.55f * entScale, u = .97f * H;
    const float tele = g.boss.telegraph > 0 ? pulse01(t, 30.0f) : 0.0f;
    const float pu = pulse01(t, 2.2f + phase * 1.1f, ph);
    const float hot = phase >= 3 ? 1.0f + .45f * std::max(0.0f, std::sin(t * 23)) : (phase >= 2 ? 1.3f : 1.0f);  // cracks glow harder per phase
    const Col white = CC(1, 1, 1, flashA);
    const Rgb warm{1.0f, .62f, .3f};
    float bodyAng = 0, bodyH = H;  // set by the case; the shared hit flash / phase wave use them
    switch (id) {
        case 0: {  // Rift Warden: 8-cannon fortress, a ring of 8 emitter pods turns above it, magma core in the middle
            const float sway = std::sin(t * .9f + ph) * .03f + baLean_, br = 1 + .012f * std::sin(t * 1.7f);
            bodyAng = sway; bodyH = H * br;
            sprite(15, jx, jy, H * br, white, sway);
            quad(jx, jy, H * br, H * br, sway, 5.0f + 15, CC(1, .5f, .6f, (.07f + .07f * pu) * hot), true);  // emissive parts breathe
            glow(jx, jy, u * .42f * (1 + .12f * pu), CC(accent.r, accent.g, accent.b, (.13f + .13f * pu) * hot));  // magma core
            glow(jx, jy, u * .16f, CC(1, .8f, .85f, .2f + .2f * pu));
            const float ringK = .8f, spin = bossSpin_ + baSpinX_;  // smaller than the hull: the pods turn over the armour, the 8 cannon tips stay visible
            sprite(55, jx, jy, H * br * ringK, white, spin);
            const float pr = .713f * ringK * u;
            for (int k = 0; k < 8; k++) {  // pod lenses
                const float a = -kPi / 2 + spin + k * kPi / 4, lx = jx + std::cos(a) * pr, ly = jy + std::sin(a) * pr;
                const float lp = pulse01(t, 3.0f, k * .8f) * .5f + baFire_ * .9f + tele * .6f;
                glow(lx, ly, u * (.11f + .1f * baFire_), CC(1, .35f, .48f, std::min(1.0f, .2f + .45f * lp)));
                disc(lx, ly, u * .025f * (1 + baFire_), CC(1, .92f, .94f, .8f), true);
            }
            {  // energy arcs: a flickering tether between neighbouring pods, forked bolts from the core to the pods on a shot / wind-up
                const float chg = std::min(1.0f, baFire_ + tele * .8f);
                for (int k = 0; k < 8; k++) {
                    const float a0 = -kPi / 2 + spin + k * kPi / 4, a1 = a0 + kPi / 4;
                    const float x0 = jx + std::cos(a0) * pr, y0 = jy + std::sin(a0) * pr, x1 = jx + std::cos(a1) * pr, y1 = jy + std::sin(a1) * pr;
                    const float fl = .4f + .6f * std::fabs(std::sin(t * 13 + k * 2.1f));
                    line(x0, y0, x1, y1, 1.6f + 2.0f * chg, CC(1, .4f, .55f, (.18f + .5f * chg) * fl), true);
                    if (chg > .05f) {
                        const float mx = (x0 + jx) * .5f + std::sin(t * 40 + k * 5) * u * .05f, my = (y0 + jy) * .5f + std::cos(t * 37 + k * 3) * u * .05f;
                        line(jx, jy, mx, my, 1.5f + chg, CC(1, .85f, .9f, chg * .8f * fl), true);
                        line(mx, my, x0, y0, 1.5f + chg, CC(1, .85f, .9f, chg * .8f * fl), true);
                    }
                }
            }
            for (int k = 0; k < 8; k++) {  // cannon muzzles: charge while telegraphing, flash on the shot
                const float a = -kPi / 2 + k * kPi / 4 + sway, mx = jx + std::cos(a) * .86f * u, my = jy + std::sin(a) * .86f * u;
                const float cg = tele * .6f + baFire_;
                if (cg > .02f) { glow(mx, my, u * (.12f + .2f * baFire_), CC(1, .3f, .4f, std::min(1.0f, cg))); disc(mx, my, u * .04f * cg, CC(1, 1, 1, cg), true); }
            }
            break;
        }
        case 1: {  // Crimson Tyrant: bulk gunship, two gatling arms that kick back alternately, eye + chest core
            const float sway = std::sin(t * .9f + ph) * .035f + baLean_, br = 1 + .014f * std::sin(t * 1.3f), ca = std::cos(sway), sa = std::sin(sway);
            bodyAng = sway; bodyH = H * br;
            auto at = [&](float lx, float ly, float& ox, float& oy) { ox = jx + (lx * ca - ly * sa) * u; oy = jy + (lx * sa + ly * ca) * u; };
            float cx0_ = 0, cy0_ = 0;
            if (g.boss.chargeActive) {  // charge attack: speed streaks trailing behind (the boss faces down, so behind = up) and a hot glow in front
                for (int k = -3; k <= 3; k++) {
                    const float lx = k * .17f, fl = .5f + .5f * std::sin(t * 50 + k * 3);
                    float sx, sy, ex, ey; at(lx, -.7f, sx, sy); at(lx, -.7f - (.55f + .25f * fl), ex, ey);
                    line(sx, sy, ex, ey, 2.5f, CC(1, .35f, .25f, .55f * fl), true);
                }
                at(0, .75f, cx0_, cy0_); glow(cx0_, cy0_, u * .45f, CC(1, .3f, .2f, .5f));
            }
            sprite(16, jx, jy, H * br, white, sway);
            quad(jx, jy, H * br, H * br, sway, 5.0f + 16, CC(1, .45f, .4f, (.03f + .04f * pu) * hot), true);
            float cx, cy;
            at(0, -.09f, cx, cy); glow(cx, cy, u * .2f * (1 + .15f * pu), CC(1, .25f, .2f, (.14f + .14f * pu) * hot)); disc(cx, cy, u * .035f, CC(1, .9f, .9f, .8f), true);  // chest core
            at(0, -.43f, cx, cy); glow(cx, cy, u * .1f, CC(1, .2f, .2f, (.25f + .25f * pu) * hot));                                                                   // visor eye
            for (int side = 0; side < 2; side++) {
                const float sg = side ? 1.0f : -1.0f, kick = baKick_[side];
                float ax, ay;
                at(sg * .716f, .116f - kick * .05f, ax, ay);
                const float jit = kick * std::sin(t * 90 + side) * .012f;
                quad(ax, ay, -sg * .381f * u, .381f * u, sway + jit, 5.0f + 56, white, false);  // left arm cell, mirrored for the right arm
                quad(ax, ay, -sg * .381f * u, .381f * u, sway + jit, 5.0f + 56, CC(1, .4f, .35f, (.05f + .06f * pu) * hot), true);
                float mx, my;
                at(sg * .724f, .329f - kick * .05f, mx, my);
                const float cg = tele * .5f + kick;  // barrel glow while charging / firing
                if (tele > .05f && kick <= .05f) {  // spin-up: the barrels start turning during the wind-up
                    for (int k = 0; k < 8; k++) {
                        const float ba = t * (14 + 30 * tele) + k * kPi / 4;
                        disc(mx + std::cos(ba) * u * .075f, my + std::sin(ba) * u * .075f, u * .012f, CC(1, .7f, .5f, .55f * tele), true);
                    }
                }
                glow(mx, my, u * (.11f + .17f * kick), CC(1, .35f, .2f, std::min(1.0f, .12f + cg * .9f)));
                if (kick > .05f) {  // muzzle flash: bright core, forward rays, a ring of spinning barrel glints
                    disc(mx, my, u * .055f * kick, CC(1, .95f, .8f, kick), true);
                    for (int k = -2; k <= 2; k++) {
                        const float ra = kPi / 2 + sway + k * .22f;
                        line(mx, my, mx + std::cos(ra) * u * (.16f + .22f * kick) * (k == 0 ? 1.4f : 1.0f), my + std::sin(ra) * u * (.16f + .22f * kick) * (k == 0 ? 1.4f : 1.0f), 2.0f + kick * 2, CC(warm.r, warm.g, warm.b, kick * .85f), true);
                    }
                    for (int k = 0; k < 8; k++) {
                        const float ba = t * 34 + k * kPi / 4;
                        disc(mx + std::cos(ba) * u * .075f, my + std::sin(ba) * u * .075f, u * .014f, CC(1, .8f, .55f, kick * .8f), true);
                    }
                }
            }
            break;
        }
        default: break;
    }
    baWasActive_ = true; baLastId_ = id; baLastX_ = jx; baLastY_ = jy; baLastH_ = bodyH; baLastAng_ = bodyAng; baLastCol_ = accent;
    baLastRing_ = bossSpin_ + baSpinX_; baLastFrac_ = g.boss.maxHp > 0 ? g.boss.hp / g.boss.maxHp : 1.0f;
    const int cell = 15 + id;
    if (baHit_ > .02f) quad(jx, jy, bodyH, bodyH, bodyAng, 5.0f + cell, CC(1, 1, 1, .4f * baHit_), true);  // white hit flash on the body
    if (baPhaseT_ > .01f) {  // phase change: a shockwave leaving the boss + a flash on the hull
        const float p = 1.0f - baPhaseT_;
        ringShape(jx, jy, u * (.6f + 2.4f * p), CC(accent.r, accent.g, accent.b, .9f * baPhaseT_));
        ringShape(jx, jy, u * (.4f + 1.6f * p), CC(1, 1, 1, .6f * baPhaseT_));
        glow(jx, jy, u * (1.0f + .8f * baPhaseT_), CC(1, 1, 1, .25f * baPhaseT_));
        quad(jx, jy, bodyH, bodyH, bodyAng, 5.0f + cell, CC(1, .9f, .9f, .5f * baPhaseT_), true);
    }
}

// When a designed boss dies (it was almost dead on its last drawn frame): the detached parts fly off spinning and fade, the hull
// lingers as a white-hot ghost that swells and dissolves. Called every frame, drawn under the normal boss pass.
void Renderer::bossArtDeathStep(const Game& g, const Fx& fx) {
    const float t = fx.time;
    float dt = t - baDeathT_;
    baDeathT_ = t;
    if (!(dt > 0) || dt > .1f) dt = .016f;
    if (baWasActive_ && !g.boss.active) {
        baWasActive_ = false;
        if (baLastFrac_ < .3f) {
            const float H = baLastH_, u = .97f * H;
            baGhost_ = 1.0f;
            if (baLastId_ == 0) baDebris_.push_back({baLastX_, baLastY_, 0, 0, baLastRing_, 5.0f, .8f * 1.0f, 1.1f, 1.3f, 1.3f, H, 1.0f, 55});
            if (baLastId_ == 1)
                for (int side = 0; side < 2; side++) {
                    const float sg = side ? 1.0f : -1.0f, ca = std::cos(baLastAng_), sa = std::sin(baLastAng_);
                    const float lx = sg * .716f * u, ly = .116f * u;
                    baDebris_.push_back({baLastX_ + lx * ca - ly * sa, baLastY_ + lx * sa + ly * ca, sg * 210.0f, 50.0f, baLastAng_, sg * 2.6f, .381f * .97f, .1f, 1.3f, 1.3f, H, -sg, 56});
                }
        }
    }
    if (baGhost_ > 0) {
        baGhost_ = std::max(0.0f, baGhost_ - dt * 2.2f);
        const float p = 1.0f - baGhost_, H = baLastH_ * (1 + .3f * p);
        quad(baLastX_, baLastY_, H, H, baLastAng_, 5.0f + 15 + baLastId_, CC(1, 1, 1, baGhost_), false);
        quad(baLastX_, baLastY_, H, H, baLastAng_, 5.0f + 15 + baLastId_, CC(1, .85f, .8f, .8f * baGhost_), true);
        glow(baLastX_, baLastY_, baLastH_ * (1.2f + p), CC(baLastCol_.r, baLastCol_.g, baLastCol_.b, .5f * baGhost_));
    }
    for (size_t i = 0; i < baDebris_.size();) {
        BossDebris& d = baDebris_[i];
        d.life -= dt;
        if (d.life <= 0) { baDebris_[i] = baDebris_.back(); baDebris_.pop_back(); continue; }
        d.x += d.vx * dt; d.y += d.vy * dt; d.ang += d.vang * dt; d.sc += d.vsc * dt;
        const float a = std::min(1.0f, d.life / d.life0 * 1.6f), hh = d.cell == 55 ? d.H * d.sc : d.H * d.sc / .97f * .97f;
        quad(d.x, d.y, hh * d.mir, hh, d.ang, 5.0f + d.cell, CC(1, 1, 1, a), false);
        quad(d.x, d.y, hh * d.mir, hh, d.ang, 5.0f + d.cell, CC(1, .6f, .5f, .5f * a), true);
        glow(d.x, d.y, hh * .6f, CC(baLastCol_.r, baLastCol_.g, baLastCol_.b, .35f * a));
        i++;
    }
}

// One look per boss for its bullets instead of the shared red dot. Returns false when the style has no custom look.
bool Renderer::drawBossBullet(const Game& g, const Fx& fx, const Bullet& b, float px, float py) {
    const float t = fx.time, halfH = vh_ * .5f, ang = std::atan2(-b.vy, b.vx), ca = std::cos(ang), sa = std::sin(ang);
    const float ph = b.x * 31 + b.y * 17, spd = std::hypot(b.vx, b.vy) * halfH;
    (void)g;
    switch (b.bStyle) {
        case 1: {  // Rift Warden: a spinning rift shard (rose diamond) leaving fading shards behind
            const float R = b.r;
            const float pts[8] = {2.0f, 0, 0, .8f, -1.3f, 0, 0, -.8f};
            quad(px - ca * R * 3.2f, py - sa * R * 3.2f, R * 3.2f, R * .75f, ang, 3, CC(1, .3f, .45f, .5f), true);  // soft rose streak behind the shard
            glow(px, py, R * 3.6f, CC(1, .3f, .45f, .5f));
            fillPoly(px, py, pts, 4, R * 1.35f, ang, CC(.25f, .02f, .08f, 1));        // dark rim
            fillPoly(px, py, pts, 4, R * 1.1f, ang, CC(1, .3f, .45f, 1));             // body
            fillPoly(px, py, pts, 4, R * .5f, ang + std::sin(t * 9 + ph) * .3f, CC(1, .92f, .95f, .95f), true);  // hot core
            return true;
        }
        case 2: {  // Crimson Tyrant: a gatling tracer, a long hot streak
            const float L = std::max(b.r * 7.0f, spd * .05f);
            quad(px - ca * L * .5f, py - sa * L * .5f, L * .5f, b.r * 1.15f, ang, 3, CC(1, .5f, .15f, .9f), true);
            quad(px - ca * L * .36f, py - sa * L * .36f, L * .36f, b.r * .45f, ang, 3, CC(1, .95f, .8f, .95f), true);
            glow(px, py, b.r * 3.0f, CC(1, .3f, .12f, .5f));
            disc(px, py, b.r * .6f, CC(1, .95f, .85f, .95f), true);
            return true;
        }
        // ---- the other 18 endless bosses: bullet look only (their bodies are still the generated art, see the plan) ----
        case 3: {  // Void Sentinel: a hole in space, dark middle with a bright violet rim, pulling light inward
            const float R = b.r, pu = pulse01(t, 6, ph);
            glow(px, py, R * 3.4f, CC(.6f, .4f, 1, .38f));
            disc(px, py, R * 1.45f, CC(.6f, .4f, 1, .95f));
            disc(px, py, R * 1.12f, CC(.02f, 0, .08f, 1));
            ringShape(px, py, R * (1.9f - .5f * pu), CC(.75f, .6f, 1, .35f * (1 - pu)));
            return true;
        }
        case 4: {  // Plasma Behemoth: a fat wobbling blob of plasma
            const float R = b.r;
            glow(px, py, R * 3.8f, CC(1, .62f, .26f, .45f));
            for (int k = 0; k < 3; k++) disc(px + std::cos(t * 7 + k * 2.1f + ph) * R * .35f, py + std::sin(t * 6 + k * 2.1f + ph) * R * .35f, R * (1.25f - k * .12f), CC(1, .55f + k * .12f, .15f, .8f), true);
            disc(px, py, R * .6f, CC(1, .95f, .7f, .95f), true);
            return true;
        }
        case 5: {  // Shadow Monarch: a dark four-point dagger cross with a lilac edge
            const float R = b.r, a = t * 4 + ph;
            const float pts[16] = {2.3f, 0, .5f, .5f, 0, 2.3f, -.5f, .5f, -2.3f, 0, -.5f, -.5f, 0, -2.3f, .5f, -.5f};
            glow(px, py, R * 3.2f, CC(.65f, .42f, 1, .35f));
            fillPoly(px, py, pts, 8, R * 1.05f, a, CC(.66f, .42f, 1, 1));
            fillPoly(px, py, pts, 8, R * .8f, a, CC(.1f, .02f, .2f, 1));
            return true;
        }
        case 6: {  // Storm Breaker: a short jagged lightning bolt
            const float R = b.r, L = R * 4.2f;
            float x0 = px - ca * L * .5f, y0 = py - sa * L * .5f;
            glow(px, py, R * 3.2f, CC(.32f, .97f, 1, .4f));
            for (int k = 1; k <= 4; k++) {
                const float f = k / 4.0f, j = (k == 4 ? 0 : std::sin(t * 50 + ph + k * 7) * R * .9f);
                const float x1 = px - ca * L * (.5f - f) - sa * j, y1 = py - sa * L * (.5f - f) + ca * j;
                line(x0, y0, x1, y1, R * .9f, CC(.4f, 1, 1, .9f), true);
                line(x0, y0, x1, y1, R * .35f, CC(1, 1, 1, 1), true);
                x0 = x1; y0 = y1;
            }
            return true;
        }
        case 7: {  // Inferno Lord: fireball with a flickering flame tail
            const float R = b.r, fl = .75f + .25f * std::sin(t * 40 + ph);
            quad(px - ca * R * 3.0f, py - sa * R * 3.0f, R * 3.0f * fl, R * 1.3f, ang, 3, CC(1, .28f, .05f, .8f), true);
            quad(px - ca * R * 1.8f, py - sa * R * 1.8f, R * 1.9f * fl, R * .8f, ang, 3, CC(1, .75f, .2f, .9f), true);
            glow(px, py, R * 3.4f, CC(1, .2f, .05f, .5f));
            disc(px, py, R * 1.15f, CC(1, .45f, .1f, 1), true);
            disc(px, py, R * .6f, CC(1, .95f, .6f, 1), true);
            return true;
        }
        case 8: {  // Frost Reaper: a spinning six-armed ice crystal
            const float R = b.r, a = t * 3 + ph;
            glow(px, py, R * 3.0f, CC(.63f, .85f, 1, .4f));
            for (int k = 0; k < 3; k++) {
                const float aa = a + k * kPi / 3, dx = std::cos(aa) * R * 2.0f, dy = std::sin(aa) * R * 2.0f;
                line(px - dx, py - dy, px + dx, py + dy, R * .55f, CC(.7f, .9f, 1, .95f), true);
            }
            disc(px, py, R * .8f, CC(1, 1, 1, .95f), true);
            return true;
        }
        case 9: {  // Thunder Colossus: a crackling spark ball
            const float R = b.r;
            glow(px, py, R * 3.4f, CC(1, .9f, .43f, .45f));
            for (int k = 0; k < 5; k++) {
                const float aa = t * 30 + k * 1.26f + ph * (k + 1), l = R * (1.4f + .9f * std::fabs(std::sin(t * 20 + k * 3)));
                line(px, py, px + std::cos(aa) * l, py + std::sin(aa) * l, R * .3f, CC(1, 1, .6f, .85f), true);
            }
            disc(px, py, R * 1.0f, CC(1, .92f, .4f, 1), true);
            disc(px, py, R * .5f, CC(1, 1, 1, 1), true);
            return true;
        }
        case 10: {  // Abyssal Hydra: a glob of green acid that drips behind it
            const float R = b.r;
            for (int k = 3; k >= 1; k--) disc(px - ca * R * k * 1.3f, py - sa * R * k * 1.3f + k * R * .2f, R * (.9f - k * .17f), CC(.3f, 1, .7f, .55f - k * .1f), true);
            glow(px, py, R * 3.0f, CC(.3f, 1, .72f, .4f));
            disc(px, py, R * 1.35f, CC(.02f, .3f, .2f, 1));
            disc(px, py, R * 1.1f, CC(.3f, 1, .7f, 1));
            disc(px - R * .3f, py - R * .3f, R * .35f, CC(.9f, 1, .95f, .9f), true);
            return true;
        }
        case 11: {  // Crystal Emperor: a faceted crystal shard that flashes
            const float R = b.r, a = ang, fl = pulse01(t, 9, ph);
            const float pts[12] = {2.2f, 0, 1.0f, .9f, -1.0f, .9f, -2.2f, 0, -1.0f, -.9f, 1.0f, -.9f};
            glow(px, py, R * 3.2f, CC(.78f, .49f, 1, .4f));
            fillPoly(px, py, pts, 6, R * 1.1f, a, CC(.4f, .15f, .6f, 1));
            fillPoly(px, py, pts, 6, R * .8f, a, CC(.8f, .55f, 1, 1));
            fillPoly(px, py, pts, 6, R * .38f, a, CC(1, 1, 1, .4f + .5f * fl), true);
            return true;
        }
        case 12: {  // Magma Titan: a tumbling molten rock with an ember trail
            const float R = b.r, a = t * 5 + ph;
            for (int k = 1; k <= 3; k++) disc(px - ca * R * k * 1.5f, py - sa * R * k * 1.5f, R * (.5f - k * .1f), CC(1, .5f, .1f, .6f - k * .15f), true);
            float pts[14];
            for (int k = 0; k < 7; k++) { const float rr = 1.1f + .5f * std::fabs(std::sin(ph + k * 2.3f)); pts[k * 2] = std::cos(k * 0.8976f) * rr; pts[k * 2 + 1] = std::sin(k * 0.8976f) * rr; }
            glow(px, py, R * 3.0f, CC(1, .36f, .2f, .4f));
            fillPoly(px, py, pts, 7, R * 1.45f, a, CC(1, .4f, .1f, 1), true);
            fillPoly(px, py, pts, 7, R * 1.1f, a, CC(.18f, .08f, .06f, 1));
            return true;
        }
        case 13: {  // Spectral Nexus: a pale wisp with a wavy, fading tail
            const float R = b.r;
            for (int k = 4; k >= 1; k--) disc(px - ca * R * k * 1.2f - sa * std::sin(t * 8 + k) * R * .6f, py - sa * R * k * 1.2f + ca * std::sin(t * 8 + k) * R * .6f, R * (1.0f - k * .17f), CC(.88f, .88f, 1, .35f - k * .06f), true);
            glow(px, py, R * 3.0f, CC(.88f, .88f, 1, .4f));
            disc(px, py, R * 1.1f, CC(.92f, .92f, 1, .85f), true);
            disc(px, py, R * .5f, CC(1, 1, 1, 1), true);
            return true;
        }
        case 14: {  // Obsidian Warden: a spinning shard of black glass with a cold rim light
            const float R = b.r, a = t * 6 + ph;
            const float pts[6] = {2.0f, 0, -1.3f, 1.4f, -1.0f, -1.5f};
            glow(px, py, R * 2.6f, CC(.48f, .48f, .6f, .3f));
            fillPoly(px, py, pts, 3, R * 1.1f, a, CC(.62f, .64f, .8f, 1));
            fillPoly(px, py, pts, 3, R * .85f, a, CC(.04f, .04f, .07f, 1));
            return true;
        }
        case 15: {  // Nova Prime: a small twinkling four-point star
            const float R = b.r, tw = .7f + .3f * std::sin(t * 25 + ph);
            const float pts[16] = {2.0f, 0, .4f, .4f, 0, 2.0f, -.4f, .4f, -2.0f, 0, -.4f, -.4f, 0, -2.0f, .4f, -.4f};
            glow(px, py, R * 3.0f, CC(1, 0, 1, .45f * tw));
            fillPoly(px, py, pts, 8, R * 1.2f * tw, t * 2, CC(1, .3f, 1, .95f), true);
            fillPoly(px, py, pts, 8, R * .6f, t * 2 + .4f, CC(1, 1, 1, 1), true);
            return true;
        }
        case 16: {  // Quantum Devourer: a teal orb with three orbiting electrons
            const float R = b.r;
            glow(px, py, R * 3.2f, CC(0, 1, .67f, .4f));
            disc(px, py, R * 1.1f, CC(.05f, .8f, .55f, 1));
            disc(px, py, R * .6f, CC(.8f, 1, .95f, 1), true);
            for (int k = 0; k < 3; k++) { const float aa = t * 9 + k * 2.094f + ph; disc(px + std::cos(aa) * R * 2.0f, py + std::sin(aa) * R * 2.0f, R * .38f, CC(.6f, 1, .9f, .95f), true); }
            return true;
        }
        case 17: {  // Chrono Sovereign: a small clock face, a bright ring with turning hands
            const float R = b.r;
            glow(px, py, R * 3.0f, CC(.4f, .8f, 1, .35f));
            disc(px, py, R * 1.4f, CC(.4f, .8f, 1, 1));
            disc(px, py, R * 1.15f, CC(.04f, .1f, .2f, 1));
            line(px, py, px + std::cos(t * 12 + ph) * R * 1.0f, py + std::sin(t * 12 + ph) * R * 1.0f, R * .28f, CC(.8f, .95f, 1, 1), true);
            line(px, py, px + std::cos(t * 2 + ph) * R * .7f, py + std::sin(t * 2 + ph) * R * .7f, R * .28f, CC(.8f, .95f, 1, 1), true);
            return true;
        }
        case 18: {  // Eclipse Archon: a pink crescent blade (a curved row of discs)
            const float R = b.r;
            glow(px, py, R * 3.2f, CC(1, .2f, .6f, .4f));
            for (int k = -4; k <= 4; k++) {  // arc of solid discs, thicker in the middle, tips thin: reads as a crescent facing its travel direction
                const float aa = ang + k * .3f, rr = R * (.95f - std::fabs(k) * .17f);
                disc(px + std::cos(aa) * R * 1.9f - ca * R * 1.5f, py + std::sin(aa) * R * 1.9f - sa * R * 1.5f, rr, CC(1, .25f + std::fabs(k) * .08f, .62f, 1));
            }
            for (int k = -2; k <= 2; k++) {
                const float aa = ang + k * .3f;
                disc(px + std::cos(aa) * R * 1.9f - ca * R * 1.5f, py + std::sin(aa) * R * 1.9f - sa * R * 1.5f, R * (.4f - std::fabs(k) * .1f), CC(1, .9f, .95f, .9f), true);
            }
            return true;
        }
        case 19: {  // Omega Collapsar: a singularity, black core inside a red ring with dust spiralling in
            const float R = b.r;
            glow(px, py, R * 3.4f, CC(1, 0, .4f, .4f));
            for (int k = 0; k < 4; k++) { const float f = std::fmod(t * 1.6f + k * .25f + ph, 1.0f), aa = t * 8 + k * 1.57f; disc(px + std::cos(aa) * R * (2.4f - 1.6f * f), py + std::sin(aa) * R * (2.4f - 1.6f * f), R * .3f, CC(1, .3f, .5f, f), true); }
            disc(px, py, R * 1.35f, CC(1, .1f, .4f, 1));
            disc(px, py, R * 1.0f, CC(0, 0, 0, 1));
            return true;
        }
        case 20: {  // The Rift Itself: a prism shard cycling through every colour
            const float R = b.r, h = std::fmod(t * .8f + ph * .1f, 1.0f) * 6.0f;
            auto ch = [&](float o) { return std::clamp(std::fabs(std::fmod(h + o, 6.0f) - 3.0f) - 1.0f, 0.0f, 1.0f); };
            const Col pc = CC(ch(0), ch(4), ch(2), 1);
            const float pts[8] = {2.2f, 0, 0, .9f, -1.4f, 0, 0, -.9f};
            glow(px, py, R * 3.4f, CC(pc.r, pc.g, pc.b, .5f));
            fillPoly(px, py, pts, 4, R * 1.2f, t * 5 + ph, pc, true);
            fillPoly(px, py, pts, 4, R * .55f, t * 5 + ph, CC(1, 1, 1, .95f), true);
            return true;
        }
        default: return false;
    }
}

}  // namespace neon
