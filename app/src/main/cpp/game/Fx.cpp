#include "Fx.h"

#include <algorithm>
#include <cmath>

namespace neon {

namespace {
constexpr size_t kMaxParticles = 700;
Rgb weaponColor(int kind, const Game& g) {
    if (kind >= KIND_WEAPON && kind < KIND_WEAPON + kWeaponCount) return kWeaponFx[kind - KIND_WEAPON].color;
    if (kind == KIND_COMPANION) return kCompanionColors[g.companionIndex];
    if (kind == KIND_ENEMY || kind == KIND_BOSS) return hexRgb(0xff2a40);
    return hexRgb(0x52f7ff);
}
}  // namespace

Fx::Fx() { particles.reserve(kMaxParticles); }

float Fx::frand() {
    rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
    return (rng_ & 0xFFFFFF) / 16777216.0f;
}

void Fx::reset(const Game& g) {
    particles.clear();
    stars.clear();
    time = 0; shake = 0; damageFlash = 0; biomeFlash = 0; waveBanner = 0; lowHp = 0; hitStop = 0;
    // three parallax layers: far (many, dim), mid, near (few, big)
    const int counts[3] = {64, 30, 11};
    const float sizes[3] = {.8f, 1.3f, 1.9f};
    for (int l = 0; l < 3; l++)
        for (int i = 0; i < counts[l]; i++)
            stars.push_back({frand(), frand(), sizes[l] * frand(.8f, 1.3f), frand(0, 6.28f), frand(.5f, 1.9f), l});
    biomeIndex = biomeIndexForWave(g.wave);
    applyBiome(biomeIndex, false);
    lastPX_ = g.playerX; lastPY_ = g.playerY;
}

void Fx::applyBiome(int index, bool animate) {
    if (animate) {
        fromInner_ = inner; fromOuter_ = outer; fromStar_ = star; fromAccent_ = accent; fromMote_ = moteColor;
        biomeBlend = 0;
        biomeFlash = 1;
    } else {
        const BiomeDef& b = kBiomes[index];
        inner = fromInner_ = b.inner; outer = fromOuter_ = b.outer; star = fromStar_ = b.star;
        accent = fromAccent_ = b.accent; moteColor = fromMote_ = b.mote;
        biomeBlend = 1;
    }
    prevBiomeIndex = animate ? biomeIndex : index;
    biomeIndex = index;
    const BiomeDef& b = kBiomes[index];
    moteKind = b.moteKind;
    moteSpeed = b.moteSpeed;
    motes.clear();
    for (int i = 0; i < b.moteCount; i++)
        motes.push_back({frand(), frand(), frand(1.2f, 3.2f), frand(0, 6.28f), frand(0, 6.28f), frand(.08f, .42f)});
}

void Fx::burst(const Game& g, float x, float y, int n, float speedPx, float size, Rgb c, float life) {
    const float k = 2.0f / g.height;
    for (int i = 0; i < n && particles.size() < particleCap; i++) {
        const float a = frand(0, 2 * kPi), s = speedPx * frand(.35f, 1.0f) * k;
        particles.push_back({x, y, std::cos(a) * s, std::sin(a) * s, life * frand(.6f, 1.0f), life,
                             size * frand(.7f, 1.3f), -size * .6f / life, c.r, c.g, c.b, 2.5f, false});
    }
}

void Fx::ring(float x, float y, float sizePx, float growPx, Rgb c, float life) {
    if (particles.size() >= particleCap) return;
    particles.push_back({x, y, 0, 0, life, life, sizePx, growPx, c.r, c.g, c.b, 0, true});
}

void Fx::update(float dt, Game& g) {
    dt = std::clamp(dt, 0.0f, .05f);
    time += dt;
    const float k = 2.0f / g.height;

    pFlash = std::max(0.0f, pFlash - dt);
    for (size_t i = bgLights.size(); i-- > 0;) if (time - bgLights[i].t0 > .9f) bgLights.erase(bgLights.begin() + i);
    for (size_t i = bossBursts.size(); i-- > 0;) {
        BossBurst& b = bossBursts[i];
        b.delay -= dt;
        if (b.delay > 0) continue;
        burst(g, b.x, b.y, b.n, b.speed, 3.0f, b.col, .6f);
        shake = std::max(shake, b.shake);
        bossBursts.erase(bossBursts.begin() + i);
    }
    // weaponProcs.js: pistol bullet trail per ship skin (45% per frame) + 1 particle / 0.12 s on every afflicted target
    if (g.skin > 0 && g.skin < 8) {
        static const Rgb tc[8] = {{1, 1, 1}, {1, .30f, .43f}, {.84f, .94f, 1}, {.30f, 1, .72f}, {1, .91f, .63f}, {.61f, .42f, 1}, {1, .62f, .26f}, {.88f, .88f, 1}};
        static const float ts[8] = {0, 25, 35, 25, 30, 40, 45, 20};
        for (const Bullet& b : g.bullets)
            if (!b.enemy && b.kind == KIND_PRIMARY && frand() <= .45f) burst(g, b.x - b.vx * .012f, b.y - b.vy * .012f, 1, ts[g.skin], 3.0f, tc[g.skin], .3f);
    }
    if ((wpT -= dt) <= 0) {
        wpT = .12f;
        static const Rgb pc[8] = {{1, 1, 1}, {1, .30f, .43f}, {.63f, .85f, 1}, {.30f, 1, .72f}, {1, .82f, .40f}, {.61f, .42f, 1}, {1, .62f, .26f}, {.88f, .88f, 1}};
        auto tick = [&](const WpStatus& w, float x, float y, float r) {
            if (!w.active() || w.color <= 0 || w.color > 7) return;
            burst(g, x + frand(-r, r) * .6f * k, y + frand(-r, r) * .6f * k, 1, 30, 3.0f, pc[w.color], .3f);
        };
        for (const Enemy& e : g.enemies) if (e.hp > 0) tick(e.wp, e.x, e.y, e.r);
        if (g.boss.active && g.boss.hp > 0) tick(g.boss.wp, g.boss.x, g.boss.y, 40);
    }
    // ---- events ----
    for (const Event& e : g.events) {
        const Rgb c{e.cr, e.cg, e.cb};
        switch (e.type) {
            case EvType::Cue:  // audio; the synergy reactions also get their own look (docs/SYNERGY_PLAN.md)
                if (e.a == CUE_SYNERGY) switch (e.flags) {
                    case 1: burst(g, e.x, e.y, 14, 340, 3.5f, Rgb{.7f, .9f, 1}, .45f); ring(e.x, e.y, 6, 90, Rgb{.85f, .95f, 1}, .3f); break;   // shatter: ice shards
                    case 2: burst(g, e.x, e.y, 10, 140, 7.0f, Rgb{1, .95f, .85f}, .7f); ring(e.x, e.y, 8, 120, Rgb{1, .6f, .2f}, .4f); break;      // thermal shock: steam
                    case 3: burst(g, e.x, e.y, 12, 380, 2.5f, Rgb{1, .95f, .4f}, .3f); ring(e.x, e.y, 6, 70, Rgb{1, .9f, .3f}, .25f); break;       // conduct: sparks
                    case 4: burst(g, e.x, e.y, 18, 300, 4.0f, Rgb{1, .7f, .2f}, .45f); burst(g, e.x, e.y, 8, 200, 3.0f, Rgb{1, 1, 1}, .3f); ring(e.x, e.y, 8, 130, Rgb{1, .8f, .3f}, .35f); break;  // overload
                    case 5: burst(g, e.x, e.y, 12, 120, 8.0f, Rgb{.4f, 1, .5f}, .8f); ring(e.x, e.y, 8, 100, Rgb{.35f, 1, .45f}, .6f); break;     // toxic flare: green cloud
                    case 6: ring(e.x, e.y, 10, 200, Rgb{.7f, .4f, 1}, .55f); ring(e.x, e.y, 6, 120, Rgb{.9f, .7f, 1}, .4f); burst(g, e.x, e.y, 16, 200, 4.0f, Rgb{.7f, .4f, 1}, .6f); break;  // collapse
                    default: break;
                }
                break;
            case EvType::Shot: {
                sfx |= 1u<<0;
                lastShot = time; lastShotKind = e.a; lastShotAim = g.lastAim();
                const Rgb w = weaponColor(e.a, g);
                burst(g, e.x, e.y, e.a >= KIND_WEAPON ? 5 : 2, e.a >= KIND_WEAPON ? 170.f : 90.f, 3.0f, w, .18f);
                break;
            }
            case EvType::EnemyHit: {
                sfx |= 1u<<1;
                burst(g, e.x, e.y, 4, 150, 3.0f, c, .28f);
                const int wk = e.a - KIND_WEAPON;
                if (wk < 0 || wk >= kWeaponCount) break;
                const Rgb wc = kWeaponFx[wk].color;
                switch (wk) {  // per-weapon impact effects
                    case 0: burst(g, e.x, e.y, 7, 330, 2.6f, wc, .22f); break;                                                              // shotgun: scattering sparks
                    case 1: burst(g, e.x, e.y, 3, 220, 2.2f, Rgb{1, 1, 1}, .15f); break;                                                   // smg: tiny white flecks
                    case 2: burst(g, e.x, e.y, 4, 70, 5.0f, Rgb{1, .55f, .12f}, .5f); break;                                               // flame: slow embers
                    case 3: ring(e.x, e.y, 4, 46, Rgb{.8f, 1, 1}, .25f); burst(g, e.x, e.y, 8, 420, 2.4f, wc, .2f); break;                 // railgun: shock ring + sparks
                    case 4: burst(g, e.x, e.y, 7, 190, 3.4f, Rgb{.85f, .95f, 1}, .5f); ring(e.x, e.y, 4, 26, wc, .3f); break;              // cryo: ice shards
                    case 6: ring(e.x, e.y, 3, 22, wc, .2f); burst(g, e.x, e.y, 5, 300, 2.4f, wc, .2f); break;                              // disc: slash
                    case 7: burst(g, e.x, e.y, 8, 260, 2.2f, Rgb{1, 1, .8f}, .18f); break;                                                 // chain: electric crackle
                    case 8: burst(g, e.x, e.y, 5, 130, 3.0f, wc, .28f); break;                                                             // swarm: pop
                    case 10: ring(e.x, e.y, 3, 38, wc, .28f); burst(g, e.x, e.y, 6, 360, 2.6f, Rgb{1, .9f, 1}, .22f); break;               // sniper: piercing flash
                    case 11: ring(e.x, e.y, 36, 4, wc, .35f); burst(g, e.x, e.y, 10, 120, 3.2f, wc, .4f); break;                           // rift: implosion
                    default: break;
                }
                break;
            }
            case EvType::EnemyKill:
                sfx |= 1u<<2;
                burst(g, e.x, e.y, 12, 240, 4.5f, c, .55f);
                burst(g, e.x, e.y, 5, 120, 6.5f, Rgb{1, 1, 1}, .3f);
                ring(e.x, e.y, e.r * .6f, e.r * 7.0f, c, .38f);
                shake = std::min(.02f, shake + .0035f);
                if (e.a == ELITE) hitStop = std::max(hitStop, .06f);  // juice.js: elite kill freezes the game for 60 ms
                break;
            case EvType::PlayerHit:
                sfx |= 1u<<5;
                damageFlash = 1;
                burst(g, e.x, e.y, 8, 200, 4.0f, Rgb{1, .2f, .2f}, .4f);
                shake = std::min(.035f, shake + .018f);
                hitStop = std::max(hitStop, .045f);  // juice.js: taking damage freezes the game for 45 ms
                break;
            case EvType::BossHit:
                sfx |= 1u<<1;
                burst(g, e.x, e.y, 3, 150, 3.5f, c, .3f);
                break;
            case EvType::BossKill:
                sfx |= 1u<<7;
                hitStop = std::max(hitStop, .14f);  // juice.js: boss kill freezes the game for 140 ms
                burst(g, e.x, e.y, 70, 420, 6.0f, c, 1.1f);
                burst(g, e.x, e.y, 30, 260, 8.0f, Rgb{1, 1, 1}, .8f);
                ring(e.x, e.y, e.r * .5f, e.r * 9.0f, c, .8f);
                ring(e.x, e.y, e.r * .3f, e.r * 6.0f, Rgb{1, 1, 1}, .6f);
                ring(e.x, e.y, e.r * .2f, e.r * 12.0f, accent, 1.0f);
                shake = .05f;
                biomeFlash = std::max(biomeFlash, .6f);
                {  // polish.js polishBossDeath
                    pFlashCol = c; pFlash = .65f;
                    const Rgb cols[4] = {c, Rgb{1, .82f, .4f}, Rgb{1, 1, 1}, Rgb{.32f, .97f, 1}};
                    for (int i = 0; i < 9; i++) {
                        const float a = frand(0, 6.2831853f), d = e.r * (.2f + frand() * 1.1f) * k;
                        bossBursts.push_back({i * .13f, e.x + std::cos(a) * d, e.y - std::sin(a) * d, cols[i % 4], 18 + (i % 3) * 8, 200 + frand() * 160, .05f * (10 - i * .7f) / 18.0f});
                    }
                }
                break;
            case EvType::OrbPickup:
                sfx |= 1u<<3;
                burst(g, e.x, e.y, 2, 80, 2.5f, c, .2f);
                break;
            case EvType::LevelUp:
                sfx |= 1u<<4;
                burst(g, e.x, e.y, 40, 320, 5.0f, Rgb{1, .85f, .4f}, .9f);
                ring(e.x, e.y, 14, 260, Rgb{1, .85f, .4f}, .7f);
                ring(e.x, e.y, 10, 420, accent, .9f);
                break;
            case EvType::Heal:
                burst(g, e.x, e.y, 6, 70, 3.0f, c, .5f);
                ring(e.x, e.y, 10, e.r * .9f, c, .5f);
                break;
            case EvType::Teleport:
                burst(g, e.x, e.y, 10, 130, 3.5f, c, .4f);
                ring(e.x, e.y, e.r * .5f, e.r * 4.0f, c, .3f);
                break;
            case EvType::Explosion:
                if (bgLights.size() < 8) bgLights.push_back({e.x, e.y, time, c.r, c.g, c.b, std::min(1.0f, .35f + e.r / 90.0f)});
                burst(g, e.x, e.y, 14, 260, 5.0f, c, .5f);
                ring(e.x, e.y, e.r * .3f, e.r * 3.2f, c, .35f);
                shake = std::min(.02f, shake + .004f);
                break;
            case EvType::PlayerDeath:
                sfx |= 1u<<5;
                burst(g, e.x, e.y, 60, 380, 6.0f, c, 1.0f);
                burst(g, e.x, e.y, 25, 220, 7.0f, Rgb{1, 1, 1}, .7f);
                ring(e.x, e.y, 16, 520, c, .9f);
                shake = .05f;
                break;
            case EvType::WaveStart: {
                sfx |= (e.a % 10 == 0 ? 1u<<6 : 0u);
                bannerWave = e.a;
                waveBanner = 2.0f;
                const int idx = biomeIndexForWave(e.a);
                if (idx != biomeIndex) {
                    applyBiome(idx, true);
                    // endlessCheckBiomeChange: three accent bursts at 120 degree steps, 60 px from the player
                    if (g.storyLevel == 0)
                        for (int k = 0; k < 3; k++) {
                            const float a = 6.2831853f / 3 * k;
                            burst(g, g.playerX + std::cos(a) * 60, g.playerY + std::sin(a) * 60, 20, 180, 5.0f, kBiomes[idx].accent, .8f);
                        }
                }
                break;
            }
        }
    }
    g.events.clear();

    // ---- biome blend / flashes / shake ----
    if (biomeBlend < 1) biomeBlend = std::min(1.0f, biomeBlend + dt / kBiomeTransition);
    const BiomeDef& b = kBiomes[biomeIndex];
    inner = mix(fromInner_, b.inner, biomeBlend);
    outer = mix(fromOuter_, b.outer, biomeBlend);
    star = mix(fromStar_, b.star, biomeBlend);
    accent = mix(fromAccent_, b.accent, biomeBlend);
    moteColor = mix(fromMote_, b.mote, biomeBlend);
    biomeFlash = std::max(0.0f, biomeFlash - dt * .8f);
    damageFlash = std::max(0.0f, damageFlash - dt * 3.0f);
    waveBanner = std::max(0.0f, waveBanner - dt);
    shake *= std::exp(-dt * 9.0f);
    shakeX = shake > .0004f ? frand(-1, 1) * shake * shakeScale : 0;
    shakeY = shake > .0004f ? frand(-1, 1) * shake * shakeScale : 0;
    lowHp = g.playerHp < 35 ? (1 - g.playerHp / 35.0f) * (.55f + .45f * std::sin(time * 6.0f)) : 0;

    // ---- bullet trails (flame embers, rocket smoke, companion sparkle) + ship thrust ----
    trailAcc_ += dt;
    if (trailAcc_ >= .03f) {
        trailAcc_ = 0;
        int budget = 40;
        for (const Bullet& bl : g.bullets) {
            if (budget <= 0 || particles.size() >= particleCap) break;
            if (bl.life <= 0) continue;
            if (bl.kind == KIND_WEAPON + 2) {  // flame
                budget--;
                particles.push_back({bl.x, bl.y, frand(-.05f, .05f), frand(.02f, .12f), .45f, .45f, bl.r * 1.4f, -bl.r * 2.0f,
                                     1.0f, frand(.25f, .55f), .1f, 1.5f, false});
            } else if (bl.kind == KIND_WEAPON + 5) {  // rocket smoke
                budget--;
                particles.push_back({bl.x, bl.y, frand(-.03f, .03f), frand(-.03f, .03f), .55f, .55f, 5.0f, 9.0f,
                                     .8f, .55f, .35f, 1.2f, false});
            } else if (bl.kind == KIND_COMPANION && frand() < .5f) {
                budget--;
                const Rgb c = kCompanionColors[g.companionIndex];
                particles.push_back({bl.x, bl.y, 0, 0, .25f, .25f, 3.0f, -8.0f, c.r, c.g, c.b, 0, false});
            }
        }
        // owner review: the cyan thrust dots behind the ship do not exist in the original
        lastPX_ = g.playerX; lastPY_ = g.playerY;
    }

    // ---- integrate particles ----
    for (Particle& p : particles) {
        p.life -= dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        const float d = std::exp(-p.drag * dt);
        p.vx *= d; p.vy *= d;
        p.size = std::max(0.0f, p.size + p.grow * dt);
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(), [](const Particle& p) { return p.life <= 0; }),
                    particles.end());

    // ---- biome motes ----
    for (BgMote& m : motes) {
        m.phase += dt * 1.6f;
        switch (moteKind) {
            case MoteKind::Drift:
                m.u += std::cos(m.angle) * moteSpeed * .05f * dt;
                m.v += std::sin(m.angle) * moteSpeed * .05f * dt;
                break;
            case MoteKind::Rise:
                m.v -= moteSpeed * .09f * dt;
                m.u += std::sin(m.phase) * .012f * dt;
                break;
            case MoteKind::Fall:
                m.v += moteSpeed * .08f * dt;
                m.u += std::sin(m.phase * .7f) * .02f * dt;
                break;
            case MoteKind::Pulse:
                m.u += std::cos(m.angle) * moteSpeed * .02f * dt;
                m.v += std::sin(m.angle) * moteSpeed * .02f * dt;
                break;
            case MoteKind::Orbit:
                m.angle += moteSpeed * .5f * dt;
                m.u = .5f + std::cos(m.angle) * m.radius * 1.2f;
                m.v = .5f + std::sin(m.angle) * m.radius * .9f;
                break;
        }
        m.u -= std::floor(m.u);
        m.v -= std::floor(m.v);
    }
}

}  // namespace neon
