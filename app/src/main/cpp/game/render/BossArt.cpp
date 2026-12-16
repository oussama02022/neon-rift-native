// Designed boss art: per-boss animation + per-boss bullet look (docs/BOSS_REDESIGN_PLAN.md).
// Everything here is Renderer members, VISUAL ONLY (never mutates Game, never touches the RNG), so the simulation stays deterministic.
// To add a boss: put its cells in assets/sprites (tools/make_boss_sprites.py), add its id to bossArtHas(), add a `case` in drawBossArt()
// and (optionally) a `case` in drawBossBullet().  Bullet look id = endless boss id + 1 (Bullet::bStyle, set in Bosses.cpp).
#include <algorithm>
#include <cmath>

#include "Renderer.h"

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
    switch (id) {
        case 0: {  // Rift Warden: 8-cannon fortress, a ring of 8 emitter pods turns above it, magma core in the middle
            const float sway = std::sin(t * .9f + ph) * .03f, br = 1 + .012f * std::sin(t * 1.7f);
            sprite(15, jx, jy, H * br, white, sway);
            quad(jx, jy, H * br, H * br, sway, 5.0f + 15, CC(1, .5f, .6f, (.07f + .07f * pu) * hot), true);  // emissive parts breathe
            glow(jx, jy, u * .42f * (1 + .12f * pu), CC(accent.r, accent.g, accent.b, (.13f + .13f * pu) * hot));  // magma core
            glow(jx, jy, u * .16f, CC(1, .8f, .85f, .2f + .2f * pu));
            const float ringK = .8f, spin = bossSpin_;  // smaller than the hull: the pods turn over the armour, the 8 cannon tips stay visible
            sprite(55, jx, jy, H * br * ringK, white, spin);
            const float pr = .713f * ringK * u;
            for (int k = 0; k < 8; k++) {  // pod lenses
                const float a = -kPi / 2 + spin + k * kPi / 4, lx = jx + std::cos(a) * pr, ly = jy + std::sin(a) * pr;
                const float lp = pulse01(t, 3.0f, k * .8f) * .5f + baFire_ * .9f + tele * .6f;
                glow(lx, ly, u * (.11f + .1f * baFire_), CC(1, .35f, .48f, std::min(1.0f, .2f + .45f * lp)));
                disc(lx, ly, u * .025f * (1 + baFire_), CC(1, .92f, .94f, .8f), true);
            }
            for (int k = 0; k < 8; k++) {  // cannon muzzles: charge while telegraphing, flash on the shot
                const float a = -kPi / 2 + k * kPi / 4 + sway, mx = jx + std::cos(a) * .86f * u, my = jy + std::sin(a) * .86f * u;
                const float cg = tele * .6f + baFire_;
                if (cg > .02f) { glow(mx, my, u * (.12f + .2f * baFire_), CC(1, .3f, .4f, std::min(1.0f, cg))); disc(mx, my, u * .04f * cg, CC(1, 1, 1, cg), true); }
            }
            break;
        }
        case 1: {  // Crimson Tyrant: bulk gunship, two gatling arms that kick back alternately, eye + chest core
            const float sway = std::sin(t * .9f + ph) * .035f, br = 1 + .014f * std::sin(t * 1.3f), ca = std::cos(sway), sa = std::sin(sway);
            auto at = [&](float lx, float ly, float& ox, float& oy) { ox = jx + (lx * ca - ly * sa) * u; oy = jy + (lx * sa + ly * ca) * u; };
            sprite(16, jx, jy, H * br, white, sway);
            quad(jx, jy, H * br, H * br, sway, 5.0f + 16, CC(1, .45f, .4f, (.06f + .07f * pu) * hot), true);
            float cx, cy;
            at(0, -.09f, cx, cy); glow(cx, cy, u * .3f * (1 + .15f * pu), CC(1, .25f, .2f, (.3f + .3f * pu) * hot)); disc(cx, cy, u * .035f, CC(1, .9f, .9f, .8f), true);  // chest core
            at(0, -.43f, cx, cy); glow(cx, cy, u * .12f, CC(1, .2f, .2f, (.35f + .35f * pu) * hot));                                                                   // visor eye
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
        default: return false;
    }
}

}  // namespace neon
