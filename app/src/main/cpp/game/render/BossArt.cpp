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

bool Renderer::bossArtHas(int id) { return id >= 0 && id <= 7; }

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
    baBlink_ = std::max(0.0f, baBlink_ - dt * 2.6f);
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
        case 2: {  // Void Sentinel: obelisk tower, a violet eye in a split diamond, four shards orbit it and link up with energy when it fires
            const float sway = std::sin(t * .8f + ph) * .025f + baLean_, br = 1 + .012f * std::sin(t * 1.5f);
            bodyAng = sway; bodyH = H * br;
            const float ca = std::cos(sway), sa = std::sin(sway), chg = std::min(1.0f, baFire_ + tele * .8f);
            auto at = [&](float lx, float ly, float& ox, float& oy) { ox = jx + (lx * ca - ly * sa) * u; oy = jy + (lx * sa + ly * ca) * u; };
            sprite(17, jx, jy, H * br, white, sway);
            quad(jx, jy, H * br, H * br, sway, 5.0f + 17, CC(.7f, .45f, 1, (.06f + .06f * pu) * hot), true);  // glowing seams breathe
            float ex, ey; at(0, -.25f, ex, ey);
            glow(ex, ey, u * .2f * (1 + .15f * pu + .5f * chg), CC(.62f, .35f, 1, std::min(1.0f, (.25f + .25f * pu) * hot + .4f * chg)));  // the eye
            disc(ex, ey, u * (.03f + .03f * chg), CC(.95f, .85f, 1, .8f), true);
            const float ringK = .85f, spin = bossSpin_ * .8f + baSpinX_, pr = .606f * ringK * u;  // shards turn over the hull; the bottom cannon stays visible
            sprite(57, jx, jy, H * br * ringK, white, spin);
            float sx[4], sy[4];
            for (int k = 0; k < 4; k++) {
                const float a = -kPi / 2 + spin + k * kPi / 2; sx[k] = jx + std::cos(a) * pr; sy[k] = jy + std::sin(a) * pr;
                glow(sx[k], sy[k], u * (.1f + .09f * baFire_), CC(.65f, .38f, 1, std::min(1.0f, .18f + .35f * pulse01(t, 3.0f, k * 1.6f) + baFire_ * .6f + tele * .4f)));
            }
            for (int k = 0; k < 4; k++) {  // energy square between the shards, brighter when charging; arcs from the eye to each shard on a shot
                const int k2 = (k + 1) & 3;
                const float fl = .45f + .55f * std::fabs(std::sin(t * 12 + k * 2.3f));
                line(sx[k], sy[k], sx[k2], sy[k2], 1.5f + 2.0f * chg, CC(.7f, .45f, 1, (.12f + .5f * chg) * fl), true);
                if (chg > .05f) line(ex, ey, sx[k], sy[k], 1.5f + 1.5f * chg, CC(.9f, .8f, 1, chg * .7f * fl), true);
            }
            float mx, my; at(0, .93f, mx, my);  // bottom cannon
            if (chg > .02f) { glow(mx, my, u * (.1f + .15f * baFire_), CC(.7f, .4f, 1, std::min(1.0f, chg))); disc(mx, my, u * .04f * chg, CC(1, 1, 1, chg), true); }
            break;
        }
        case 3: {  // Plasma Behemoth: wide barge, two boiling plasma tanks that vent steam, a long emitter strip that charges before the wall
            const float sway = std::sin(t * .6f + ph) * .018f + baLean_ * .6f, br = 1 + .014f * std::sin(t * 1.1f);
            bodyAng = sway; bodyH = H * br;
            const float ca = std::cos(sway), sa = std::sin(sway), chg = std::min(1.0f, baFire_ + tele * .9f);
            auto at = [&](float lx, float ly, float& ox, float& oy) { ox = jx + (lx * ca - ly * sa) * u; oy = jy + (lx * sa + ly * ca) * u; };
            sprite(18, jx, jy, H * br, white, sway);
            quad(jx, jy, H * br, H * br, sway, 5.0f + 18, CC(1, .6f, .2f, (.05f + .06f * pu) * hot), true);
            for (int side = 0; side < 2; side++) {
                const float sg = side ? 1.0f : -1.0f;
                float tx, ty; at(sg * .56f, 0.0f, tx, ty);  // plasma tank: slow boil + fast flicker
                const float boil = pulse01(t, 2.5f + phase * .8f, side * 1.7f) * .6f + .4f * std::fabs(std::sin(t * 9 + side * 3));
                glow(tx, ty, u * (.2f + .05f * boil), CC(1, .55f, .12f, std::min(1.0f, (.14f + .2f * boil) * hot + .2f * chg)));
                for (int k = 0; k < 5; k++) {  // vent steam drifting up (away from the player)
                    const float p = std::fmod(t * .55f + k * .2f + side * .1f, 1.0f);
                    float vx, vy; at(sg * (.56f + (k % 2 ? .06f : -.06f) * p), -.55f - p * .4f, vx, vy);
                    disc(vx, vy, u * (.02f + .05f * p), CC(1, .78f, .55f, (1 - p) * .28f * (.6f + .4f * hot)), true);
                }
                float jx2, jy2; at(sg * .93f, .1f, jx2, jy2);  // side thruster
                glow(jx2, jy2, u * .06f, CC(1, .6f, .2f, .35f + .2f * pu));
            }
            {  // emitter strip: glows along its length, floods and fires a flash on the shot
                for (int k = -3; k <= 3; k++) {
                    float sx, sy; at(k * .16f, .475f, sx, sy);
                    glow(sx, sy, u * (.07f + .1f * chg), CC(1, .6f, .15f, std::min(1.0f, .12f + .15f * pulse01(t, 3.0f, k * .5f) + chg * .7f)));
                }
                if (baFire_ > .05f) {
                    float ax, ay, bx, by; at(-.52f, .52f, ax, ay); at(.52f, .52f, bx, by);
                    line(ax, ay, bx, by, 2 + 3 * baFire_, CC(1, .8f, .5f, .75f * baFire_), true);
                    float fx, fy; at(0, .62f, fx, fy); glow(fx, fy, u * (.25f + .3f * baFire_), CC(1, .55f, .15f, .6f * baFire_));
                }
            }
            break;
        }
        case 4: {  // Shadow Monarch: obsidian crowned hull, two blade wings that flap (hard on a wind-up), blink afterimage when it teleports
            if (baWasActive_ && baLastId_ == 4 && std::hypot(jx - baLastX_, jy - baLastY_) > vh_ * .2f) {  // jumped: teleport
                baBlink_ = 1.0f; baGhostX_ = baLastX_; baGhostY_ = baLastY_;
            }
            const float sway = std::sin(t * .9f + ph) * .03f + baLean_, br = 1 + .012f * std::sin(t * 1.4f);
            bodyAng = sway; bodyH = H * br;
            const float ca = std::cos(sway), sa = std::sin(sway), chg = std::min(1.0f, baFire_ + tele * .8f);
            auto at = [&](float lx, float ly, float& ox, float& oy) { ox = jx + (lx * ca - ly * sa) * u; oy = jy + (lx * sa + ly * ca) * u; };
            if (baBlink_ > .02f) {  // afterimage at the spot it left: the hull and wings fade out violet
                const float b = baBlink_;
                sprite(19, baGhostX_, baGhostY_, H, CC(.8f, .55f, 1, .55f * b), sway);
                glow(baGhostX_, baGhostY_, u * (.9f + .4f * (1 - b)), CC(.6f, .35f, 1, .35f * b));
                ringShape(jx, jy, u * (.3f + 1.6f * (1 - b)), CC(.7f, .45f, 1, .8f * b));  // and a ripple where it arrives
            }
            const float flap = std::sin(t * (2.4f + 5.0f * chg)) * (.1f + .12f * chg) + .08f * baBlink_;
            const float wsc = .7f, hs = wsc * 420.0f / 627.0f * u;  // wing cell half-size (840 px source, 627 px = u)
            for (int side = 0; side < 2; side++) {
                const float sg = side ? 1.0f : -1.0f, ang = -sg * flap;
                float rx, ry; at(sg * .38f, -.12f, rx, ry);  // shoulder on the hull
                const float ox = sg * 331 * wsc / 627 * u, oy = 285 * wsc / 627 * u;  // wing-cell centre relative to its shoulder
                const float cs = std::cos(sway + ang), sn = std::sin(sway + ang);
                const float wx = rx + ox * cs - oy * sn, wy = ry + ox * sn + oy * cs;
                quad(wx, wy, -sg * hs, hs, sway + ang, 5.0f + 59, CC(1, 1, 1, flashA * (1 - .4f * baBlink_)), false);
                quad(wx, wy, -sg * hs, hs, sway + ang, 5.0f + 59, CC(.7f, .4f, 1, (.05f + .07f * pu + .12f * chg) * hot), true);
            }
            sprite(19, jx, jy, H * br, white, sway);
            quad(jx, jy, H * br, H * br, sway, 5.0f + 19, CC(.7f, .4f, 1, (.05f + .06f * pu) * hot), true);
            float cx, cy; at(0, -.115f, cx, cy);
            glow(cx, cy, u * .16f * (1 + .15f * pu + .4f * chg), CC(.7f, .35f, 1, std::min(1.0f, (.22f + .22f * pu) * hot + .3f * chg)));
            disc(cx, cy, u * .028f, CC(1, .9f, 1, .8f), true);
            break;
        }
        case 5: {  // Storm Breaker: three turbines spin in the deck housings (own speed and direction, faster per phase / on a wind-up), lightning leaps from the core
            const float chg0 = std::min(1.0f, baFire_ + tele * .8f);
            const float sway = std::sin(t * 1.1f + ph) * .02f + baLean_ + tele * std::sin(t * 55.0f) * .012f + .01f * baFire_ * std::sin(t * 30.0f);
            const float br = 1 + .01f * std::sin(t * 1.7f) + .045f * baFire_ - .03f * tele + .006f * std::sin(t * 2.9f) * (phase - 1);  // recoil pop on a shot, tightens while charging
            bodyAng = sway; bodyH = H * br;
            const float chg = chg0, sp = 1.0f + .6f * (phase - 1) + 2.4f * chg;
            const float ca = std::cos(sway), sa = std::sin(sway);
            auto at = [&](float lx, float ly, float& ox, float& oy) { ox = jx + (lx * ca - ly * sa) * u * br; oy = jy + (lx * sa + ly * ca) * u * br; };
            sprite(20, jx, jy, H * br, white, sway);
            const float hx[3] = {0.0f, -.506f, .499f}, hy[3] = {-.418f, .037f, .037f}, hs = .205f * u * br;
            for (int k = 0; k < 3; k++) {
                float x, y; at(hx[k], hy[k], x, y);
                const float dir = k == 0 ? 1.0f : (k == 1 ? -1.0f : 1.0f), ang = t * sp * dir * (1.3f + .35f * k) + k * 1.1f;
                quad(x, y, hs, hs, ang, 5.0f + 60, white, false);
                glow(x, y, hs * (1.2f + .3f * chg), CC(.4f, .95f, 1, (.10f + .10f * pu + .25f * chg) * hot));
            }
            float cx, cy; at(0, .10f, cx, cy);
            auto hash = [](float x) { const float v = std::sin(x * 12.9898f) * 43758.5453f; return v - std::floor(v); };
            const int nb2 = 1 + phase + (chg > .3f ? 2 : 0), slot = (int)(t * 9);  // new bolts about nine times a second
            for (int b = 0; b < nb2; b++) {
                const float a = hash(slot * 7.1f + b * 3.3f) * 2 * kPi, len = u * (.45f + .4f * hash(slot * 1.7f + b));
                float x = cx, y = cy;
                for (int sgm = 1; sgm <= 6; sgm++) {
                    const float f = sgm / 6.0f, jit = (hash(slot * 5.3f + b * 9.1f + sgm) - .5f) * .35f;
                    const float nx = cx + std::cos(a + jit) * len * f, ny = cy + std::sin(a + jit) * len * f;
                    line(x, y, nx, ny, 2.4f - f * 1.2f, CC(.8f, 1, 1, (.85f - .4f * f) * (.55f + .45f * chg)), true);
                    x = nx; y = ny;
                }
            }
            glow(cx, cy, u * (.17f + .04f * pu + .12f * chg), CC(.5f, 1, 1, std::min(1.0f, (.3f + .2f * pu) * hot + .3f * chg)));
            break;
        }
        case 6: {  // Inferno Lord: the lava seams pulse, embers rise off the horns, the furnace heaves and sends out heat rings
            const float chg = std::min(1.0f, baFire_ + tele * .8f);
            const float sway = std::sin(t * .8f + ph) * .025f + baLean_ + tele * std::sin(t * 41.0f) * .014f;
            const float br = 1 + .014f * std::sin(t * 2.1f) + .018f * std::sin(t * (4.0f + 2 * phase)) * (.3f + chg) + .06f * baFire_ - .03f * tele;  // furnace heaves faster each phase, swells on a shot
            bodyAng = sway; bodyH = H * br;
            const float ca = std::cos(sway), sa = std::sin(sway);
            auto at = [&](float lx, float ly, float& ox, float& oy) { ox = jx + (lx * ca - ly * sa) * u * br; oy = jy + (lx * sa + ly * ca) * u * br; };
            sprite(21, jx, jy, H * br, white, sway);
            quad(jx, jy, H * br, H * br, sway, 5.0f + 21, CC(1, .55f, .2f, (.05f + .10f * pu + .12f * chg) * hot), true);  // seams breathe
            float fx, fy; at(0, -.03f, fx, fy);
            const float heave = 1 + .07f * std::sin(t * (3.0f + phase)) + .25f * chg;
            glow(fx, fy, u * .26f * heave, CC(1, .7f, .25f, std::min(1.0f, (.22f + .12f * pu) * hot + .3f * chg)));
            for (int k = 0; k < 2; k++) { const float f = std::fmod(t * .5f + k * .5f, 1.0f); ringShape(fx, fy, u * (.25f + .55f * f), CC(1, .6f, .2f, .22f * (1 - f) * hot)); }
            for (int side = 0; side < 2; side++)  // embers lift off the two horns
                for (int m = 0; m < 5; m++) {
                    const float sg = side ? 1.0f : -1.0f, f = std::fmod(t * (.45f + .1f * phase) + m * .2f + side * .1f, 1.0f);
                    float ex, ey; at(sg * (.42f - .05f * m * .3f) + sg * .05f * std::sin(t * 3 + m * 2), -.8f - .22f * f, ex, ey);
                    disc(ex, ey, u * .018f * (1 - f), CC(1, .6f + .3f * f, .2f, .85f * (1 - f) * hot), true);
                }
            break;
        }
        case 7: {  // Frost Reaper: a ring of six ice blades turns behind the hull (faster on a wind-up), frost mist drifts off, the crystal core pulses
            const float chg = std::min(1.0f, baFire_ + tele * .8f), br = 1 + .012f * std::sin(t * 1.5f);
            const float sway = std::sin(t * .7f + ph) * .03f + std::sin(t * 1.9f + 1.0f) * .012f + baLean_, spin = t * (.35f + .25f * (phase - 1)) + baSpinX_ * .35f;
            bodyAng = sway; bodyH = H * br;
            const float rs = H * br * (.9f + .035f * std::sin(t * 2.0f) + .09f * chg);  // the ring breathes and flares on a wind-up
            {  // faint counter-rotating echo of the ring
                const float rs2 = rs * .72f;
                quad(jx, jy, rs2, rs2, -spin * 1.6f, 5.0f + 62, CC(.55f, .8f, 1, (.10f + .12f * chg) * hot), true);
            }
            quad(jx, jy, rs, rs, spin, 5.0f + 62, CC(1, 1, 1, flashA * .95f), false);  // blade ring, behind the hull
            quad(jx, jy, rs, rs, spin, 5.0f + 62, CC(.6f, .85f, 1, (.06f + .08f * pu + .1f * chg) * hot), true);
            sprite(22, jx, jy, H * br, white, sway);
            for (int m = 0; m < 9; m++) {  // mist
                const float f = std::fmod(t * .22f + m * .111f, 1.0f), a = m * 2.4f + t * .1f, r = u * (.4f + .7f * f);
                glow(jx + std::cos(a) * r, jy + std::sin(a) * r, u * (.12f + .1f * f), CC(.75f, .92f, 1, .14f * (1 - f)));
            }
            glow(jx, jy, u * (.2f + .05f * pu + .12f * chg), CC(.8f, .95f, 1, std::min(1.0f, (.25f + .2f * pu) * hot + .3f * chg)));
            break;
        }
        default: break;
    }
    {  // attack readability: a warning drawn from the boss's own pattern during the 0.35 s wind-up, and a shockwave when the volley leaves
        const float k = g.boss.telegraph > 0 ? std::clamp(1.0f - g.boss.telegraph / .35f, 0.0f, 1.0f) : 0.0f;
        float plx, ply; toPx(g, g.playerX, g.playerY, plx, ply);
        const Col ac = CC(accent.r, accent.g, accent.b, 1);
        auto dashed = [&](float x0, float y0, float x1, float y1, float w, Col c) {
            const float len = std::hypot(x1 - x0, y1 - y0), seg = u * .14f;
            for (float d = 0; d < len; d += seg * 2) { const float e = std::min(len, d + seg); line(x0 + (x1 - x0) * d / len, y0 + (y1 - y0) * d / len, x0 + (x1 - x0) * e / len, y0 + (y1 - y0) * e / len, w, c, true); }
        };
        if (k > 0) {
            const float spin = bossSpin_ + baSpinX_;
            switch (id) {
                case 0:  // 16 rays + a spiral ring: where the radial burst will go
                    for (int i = 0; i < 16; i++) {
                        const float a = spin + i * kPi / 8, r0 = u * 1.0f, r1 = u * (1.0f + .9f * k);
                        line(jx + std::cos(a) * r0, jy + std::sin(a) * r0, jx + std::cos(a) * r1, jy + std::sin(a) * r1, 2.0f, CC(1, .3f, .45f, .5f * k), true);
                    }
                    break;
                case 1:  // lock-on: a dashed line to the player and a closing reticle
                    dashed(jx, jy + u * .5f, plx, ply, 2.0f, CC(1, .3f, .2f, .55f * k));
                    ringShape(plx, ply, u * (.55f - .3f * k), CC(1, .35f, .25f, .85f * k));
                    for (int i = 0; i < 4; i++) { const float a = i * kPi / 2 + k * 2; line(plx + std::cos(a) * u * .08f, ply + std::sin(a) * u * .08f, plx + std::cos(a) * u * .2f, ply + std::sin(a) * u * .2f, 2.0f, CC(1, .5f, .4f, .8f * k), true); }
                    break;
                case 2:  // four spiral arms: the pinwheel's path
                    for (int arm = 0; arm < 4; arm++)
                        for (int i = 0; i < 12; i++) {
                            const float f = i / 11.0f, r = u * (.9f + .9f * f * k), a = spin + arm * kPi / 2 + f * 1.6f;
                            disc(jx + std::cos(a) * r, jy + std::sin(a) * r, u * .028f, CC(.75f, .55f, 1, (1 - f * .5f) * .9f * k), true);
                        }
                    break;
                case 3:  // columns down from the emitter strip: the wall's lanes, and the strip floods
                    for (int i = -4; i <= 4; i++) line(jx + i * u * .13f, jy + u * .55f, jx + i * u * .13f, jy + u * (.55f + 2.4f * k), 2.0f, CC(1, .6f, .2f, .4f * k), true);
                    line(jx - u * .6f, jy + u * .55f, jx + u * .6f, jy + u * .55f, 2.0f + 3 * k, CC(1, .75f, .35f, .7f * k), true);
                    break;
                case 4:  // cross of four rays from the hull + a ring closing on the player (it blinks next to you)
                    for (int i = 0; i < 4; i++) {
                        const float a = i * kPi / 2 + .0f;
                        line(jx + std::cos(a) * u * .8f, jy + std::sin(a) * u * .8f, jx + std::cos(a) * u * (.8f + 1.8f * k), jy + std::sin(a) * u * (.8f + 1.8f * k), 2.5f, CC(.75f, .5f, 1, .6f * k), true);
                    }
                    ringShape(plx, ply, u * (.95f - .55f * k), CC(.75f, .5f, 1, .6f * k));
                    break;
                case 5:  // shockwave: three rings tighten onto the hull and tick marks mark the 30 bullets
                    for (int q = 0; q < 3; q++) ringShape(jx, jy, u * (.9f + (2.0f - .6f * q) * (1 - k)), CC(.5f, 1, 1, (.25f + .25f * k) * (1 - q * .2f)));
                    for (int i = 0; i < 30; i++) { const float a = i * kPi / 15; line(jx + std::cos(a) * u * .95f, jy + std::sin(a) * u * .95f, jx + std::cos(a) * u * (.95f + .22f * k), jy + std::sin(a) * u * (.95f + .22f * k), 2.0f, CC(.6f, 1, 1, .6f * k), true); }
                    break;
                case 6:  // twin spiral: two opposite arms of embers curl out of the furnace
                    for (int arm = 0; arm < 2; arm++)
                        for (int i = 0; i < 14; i++) {
                            const float f = i / 13.0f, r = u * (.9f + 1.0f * f * k), a = spin + arm * kPi + f * 2.0f;
                            disc(jx + std::cos(a) * r, jy + std::sin(a) * r, u * .03f, CC(1, .55f - .2f * f, .1f, (1 - f * .5f) * .9f * k), true);
                        }
                    break;
                case 7:  // spiral-in: eighteen frost rays converge towards the hull
                    for (int i = 0; i < 18; i++) {
                        const float a = i * kPi / 9 + spin * .3f, r0 = u * (2.1f - 1.0f * k), r1 = r0 + u * .35f;
                        line(jx + std::cos(a) * r0, jy + std::sin(a) * r0, jx + std::cos(a) * r1, jy + std::sin(a) * r1, 2.2f, CC(.75f, .92f, 1, .6f * k), true);
                    }
                    break;
                default: break;
            }
        }
        if (baFire_ > .02f) {  // volley shockwave
            const float p = 1.0f - baFire_;
            ringShape(jx, jy, u * (.75f + 1.4f * p), CC(ac.r, ac.g, ac.b, .55f * baFire_));
            glow(jx, jy, u * (1.0f + .5f * p), CC(ac.r, ac.g, ac.b, .07f * baFire_));
        }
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
            if (baLastId_ == 2) baDebris_.push_back({baLastX_, baLastY_, 0, 0, baLastRing_, 4.0f, .85f, 1.1f, 1.3f, 1.3f, H, 1.0f, 57});
            if (baLastId_ == 4)
                for (int side = 0; side < 2; side++) {
                    const float sg = side ? 1.0f : -1.0f, ca = std::cos(baLastAng_), sa = std::sin(baLastAng_);
                    const float lx = sg * (.38f + .5f) * u, ly = .1f * u;
                    baDebris_.push_back({baLastX_ + lx * ca - ly * sa, baLastY_ + lx * sa + ly * ca, sg * 230.0f, 40.0f, baLastAng_, sg * 2.2f, .455f, .1f, 1.3f, 1.3f, H, -sg, 59});
                }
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
        const float a = std::min(1.0f, d.life / d.life0 * 1.6f), hh = (d.cell == 55 || d.cell == 57) ? d.H * d.sc : d.H * d.sc / .97f * .97f;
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
            for (int i = 2; i >= 1; i--) fillPoly(px - ca * R * 2.4f * i, py - sa * R * 2.4f * i, pts, 4, R * (1.0f - .2f * i), ang + i * .5f, CC(1, .3f, .45f, .32f / i), true);  // afterimages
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
            for (int k = 0; k < 2; k++) {  // hot sparks thrown off the tracer
                const float f = std::fmod(t * 6 + k * .5f + ph, 1.0f), side = k ? 1.0f : -1.0f;
                disc(px - ca * b.r * (1.5f + 4.0f * f) - sa * side * b.r * 1.6f * f, py - sa * b.r * (1.5f + 4.0f * f) + ca * side * b.r * 1.6f * f, b.r * .22f * (1 - f), CC(1, .75f, .4f, .8f * (1 - f)), true);
            }
            return true;
        }
        // ---- the other 18 endless bosses: bullet look only (their bodies are still the generated art, see the plan) ----
        case 3: {  // Void Sentinel: a hole in space, dark middle with a bright violet rim, pulling light inward
            const float R = b.r, pu = pulse01(t, 6, ph);
            glow(px, py, R * 3.4f, CC(.6f, .4f, 1, .38f));
            disc(px, py, R * 1.45f, CC(.6f, .4f, 1, .95f));
            disc(px, py, R * 1.12f, CC(.02f, 0, .08f, 1));
            ringShape(px, py, R * (1.9f - .5f * pu), CC(.75f, .6f, 1, .35f * (1 - pu)));
            quad(px - ca * R * 2.6f, py - sa * R * 2.6f, R * 2.6f, R * .9f, ang, 3, CC(.6f, .4f, 1, .32f), true);  // faint violet wake
            for (int k = 0; k < 4; k++) {  // light pulled into the hole
                const float f = std::fmod(t * 1.8f + k * .25f, 1.0f), a2 = t * 4 + k * 1.57f + ph, rr = R * (3.1f - 2.0f * f);
                disc(px + std::cos(a2) * rr, py + std::sin(a2) * rr, R * .16f, CC(.8f, .65f, 1, .6f * f), true);
            }
            return true;
        }
        case 4: {  // Plasma Behemoth: a fat wobbling blob of plasma
            const float R = b.r;
            glow(px, py, R * 3.8f, CC(1, .62f, .26f, .45f));
            for (int k = 0; k < 3; k++) disc(px + std::cos(t * 7 + k * 2.1f + ph) * R * .35f, py + std::sin(t * 6 + k * 2.1f + ph) * R * .35f, R * (1.25f - k * .12f), CC(1, .55f + k * .12f, .15f, .8f), true);
            disc(px, py, R * .6f, CC(1, .95f, .7f, .95f), true);
            const float L = R * 3.5f + spd * .03f;
            quad(px - ca * L * .55f, py - sa * L * .55f, L * .55f, R * .95f, ang, 3, CC(1, .5f, .12f, .42f), true);  // comet tail
            for (int k = 0; k < 3; k++) {  // droplets shed behind
                const float f = std::fmod(t * 2.2f + k * .33f + ph, 1.0f);
                disc(px - ca * R * (1.4f + 3.2f * f) + std::sin(t * 9 + k) * R * .35f, py - sa * R * (1.4f + 3.2f * f) + std::cos(t * 8 + k) * R * .35f, R * .28f * (1 - f), CC(1, .6f, .2f, .6f * (1 - f)), true);
            }
            return true;
        }
        case 5: {  // Shadow Monarch: a dark four-point dagger cross with a lilac edge
            const float R = b.r, a = t * 4 + ph;
            const float pts[16] = {2.3f, 0, .5f, .5f, 0, 2.3f, -.5f, .5f, -2.3f, 0, -.5f, -.5f, 0, -2.3f, .5f, -.5f};
            glow(px, py, R * 3.2f, CC(.65f, .42f, 1, .35f));
            fillPoly(px, py, pts, 8, R * 1.05f, a, CC(.66f, .42f, 1, 1));
            for (int i = 3; i >= 1; i--) fillPoly(px - ca * R * 1.9f * i, py - sa * R * 1.9f * i, pts, 8, R * (1.0f - .16f * i), a - i * .35f, CC(.66f, .42f, 1, .3f / i), true);  // blur of shadow copies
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
