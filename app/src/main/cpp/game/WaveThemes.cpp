// Port of js/systems/waveThemes.js (v3). Formation library, improvisation, plan building and the three hooks
// (pickEnemyType / waveThemesAngle+RadiusAdd / waveThemesGap / maxRangedEnemies +2) used by the endless spawner.
#include <algorithm>
#include <cmath>
#include <functional>

#include "Game.h"
#include "GameInternal.h"

namespace neon {

namespace {
enum Role { R_V, R_HEAVY, R_BROOD, R_S, R_FAST, R_KAMI, R_STEALTH, R_A, R_GUN, R_SUP, kRoles };
enum Geo { G_FRONT, G_WALL, G_WIDE, G_REAR, G_SIDES, G_PAIRS, G_RING, G_CORNERS, G_TRI, G_FAN, G_SPIRAL, kGeos };

const std::vector<int>& roleTypes(int r) {
    static const std::vector<int> t[kRoles] = {
        {TANK, ELITE, HIVE, SPLITTER}, {TANK, ELITE}, {HIVE, SPLITTER}, {SWARM, CHASER}, {SPEEDER, DASHER, BERSERKER},
        {BOMBER, BERSERKER}, {GHOST, DASHER}, {SNIPER, LANCER}, {SHOOTER, MINELAYER, ORBITER}, {HEALER, VORTEX}};
    return t[r];
}
float roleRad(int r) {
    switch (r) { case R_A: return 130; case R_GUN: return 100; case R_SUP: return 70; case R_V: case R_HEAVY: return -30; default: return 0; }
}

struct Squad { int role, geo; float share, start, burst, span; };
struct Formation { int id; std::vector<Squad> squads; };

const std::vector<Formation>& library() {
    static const std::vector<Formation> lib = {
        {0, {{R_V, G_FRONT, 22, 0, 0, 0}, {R_S, G_FRONT, 30, 0, 0, 0}, {R_A, G_WIDE, 14, .1f, 0, 0}, {R_FAST, G_REAR, 22, .35f, 0, .4f}, {R_SUP, G_REAR, 6, .2f, 0, 0}}},
        {1, {{R_V, G_FRONT, 20, 0, 0, 0}, {R_S, G_FRONT, 25, 0, 0, 0}, {R_FAST, G_SIDES, 30, .3f, 0, .4f}, {R_A, G_WIDE, 15, .1f, 0, 0}}},
        {2, {{R_S, G_WALL, 55, 0, 6, 0}, {R_V, G_FRONT, 15, .1f, 0, 0}, {R_FAST, G_SIDES, 20, .4f, 0, 0}}},
        {3, {{R_HEAVY, G_WALL, 25, 0, 0, 0}, {R_A, G_WIDE, 35, .1f, 0, 0}, {R_GUN, G_WIDE, 20, .15f, 0, 0}, {R_S, G_FRONT, 20, .3f, 0, 0}}},
        {4, {{R_S, G_FRONT, 30, 0, 0, 0}, {R_V, G_FRONT, 15, 0, 0, 0}, {R_STEALTH, G_REAR, 30, .4f, 0, .3f}, {R_FAST, G_REAR, 25, .45f, 0, .3f}}},
        {5, {{R_S, G_RING, 45, 0, 0, 0}, {R_KAMI, G_RING, 20, .3f, 0, 0}, {R_A, G_WIDE, 15, .1f, 0, 0}, {R_V, G_FRONT, 20, 0, 0, 0}}},
        {6, {{R_V, G_CORNERS, 30, 0, 0, 0}, {R_S, G_CORNERS, 30, 0, 0, 0}, {R_A, G_WIDE, 20, .1f, 0, 0}, {R_FAST, G_CORNERS, 20, .4f, 0, 0}}},
        {7, {{R_HEAVY, G_TRI, 25, 0, 0, 0}, {R_S, G_TRI, 30, 0, 0, 0}, {R_A, G_TRI, 20, .1f, 0, 0}, {R_FAST, G_TRI, 25, .4f, 0, 0}}},
        {8, {{R_S, G_FAN, 45, 0, 0, 0}, {R_V, G_FAN, 25, .1f, 0, 0}, {R_A, G_WIDE, 20, .15f, 0, 0}, {R_STEALTH, G_REAR, 10, .6f, 0, 0}}},
        {9, {{R_S, G_SPIRAL, 50, 0, 0, 0}, {R_KAMI, G_SPIRAL, 25, .2f, 0, 0}, {R_V, G_SPIRAL, 25, 0, 0, 0}}},
        {10, {{R_V, G_FRONT, 15, 0, 0, 0}, {R_KAMI, G_WALL, 50, .1f, 5, 0}, {R_S, G_FRONT, 20, 0, 0, 0}, {R_SUP, G_REAR, 10, .3f, 0, 0}}},
        {11, {{R_FAST, G_WALL, 50, 0, 5, 0}, {R_S, G_SIDES, 25, 0, 0, 0}, {R_V, G_FRONT, 15, .3f, 0, 0}, {R_A, G_WIDE, 10, .1f, 0, 0}}},
        {12, {{R_HEAVY, G_WALL, 35, 0, 0, 0}, {R_BROOD, G_FRONT, 15, .1f, 0, 0}, {R_GUN, G_WIDE, 20, .1f, 0, 0}, {R_SUP, G_REAR, 10, .2f, 0, 0}, {R_S, G_FRONT, 20, 0, 0, 0}}},
        {13, {{R_BROOD, G_FRONT, 35, 0, 0, 0}, {R_S, G_WALL, 30, 0, 0, 0}, {R_SUP, G_REAR, 10, .1f, 0, 0}, {R_A, G_WIDE, 15, .2f, 0, 0}}},
        {14, {{R_STEALTH, G_SIDES, 35, .1f, 0, 0}, {R_S, G_FRONT, 25, 0, 0, 0}, {R_GUN, G_WIDE, 15, .1f, 0, 0}, {R_V, G_FRONT, 15, 0, 0, 0}}},
        {15, {{R_SUP, G_FRONT, 20, 0, 0, 0}, {R_S, G_RING, 30, 0, 0, 0}, {R_A, G_WIDE, 20, .1f, 0, 0}, {R_V, G_FRONT, 20, 0, 0, 0}}},
        {16, {{R_A, G_SIDES, 35, 0, 0, 0}, {R_V, G_FRONT, 25, 0, 0, 0}, {R_S, G_FRONT, 25, 0, 0, 0}, {R_FAST, G_REAR, 15, .4f, 0, 0}}},
        {17, {{R_S, G_FRONT, 30, 0, 4, 0}, {R_V, G_FRONT, 20, 0, 3, 0}, {R_FAST, G_PAIRS, 25, .2f, 4, 0}, {R_A, G_WIDE, 15, .1f, 0, 0}}},
        {18, {{R_V, G_SIDES, 30, 0, 0, 0}, {R_S, G_SIDES, 30, 0, 0, 0}, {R_A, G_FRONT, 20, .1f, 0, 0}, {R_FAST, G_REAR, 20, .5f, 0, 0}}},
        {19, {{R_S, G_FRONT, 45, 0, 0, 0}, {R_STEALTH, G_REAR, 20, .3f, 0, 0}, {R_A, G_WIDE, 20, .1f, 0, 0}, {R_KAMI, G_REAR, 15, .4f, 0, 0}}},
        {20, {{R_HEAVY, G_FRONT, 30, 0, 0, 0}, {R_BROOD, G_FRONT, 15, 0, 0, 0}, {R_A, G_WIDE, 20, .1f, 0, 0}, {R_S, G_WALL, 20, 0, 0, 0}, {R_SUP, G_REAR, 10, .2f, 0, 0}}},
        {21, {{R_V, G_FRONT, 15, 0, 0, 0}, {R_S, G_RING, 20, 0, 0, 0}, {R_A, G_PAIRS, 20, .1f, 0, 0}, {R_FAST, G_REAR, 20, .3f, 0, 0}, {R_KAMI, G_SIDES, 15, .4f, 0, 0}}},
    };
    return lib;
}
}  // namespace

bool Game::themeUnlocked(int type) const { return kEnemyDefs[type].unlock <= wave; }

std::vector<int> Game::themeAvail(int role) const {
    std::vector<int> out;
    for (int t : roleTypes(role)) if (themeUnlocked(t)) out.push_back(t);
    return out;
}

float Game::themeGeoAngle(int g, int k, int n, float c, float mir) {
    const float f = n > 1 ? (float)k / (n - 1) : .5f;
    auto jit = [&](float w) { return (rnd(0, 1) - .5f) * w; };
    const float TAU_ = 2 * kPi;
    switch (g) {
        case G_FRONT: return c + jit(.9f);
        case G_WALL: return c + (f - .5f) * 2.6f + jit(.2f);
        case G_WIDE: return c + jit(2.6f);
        case G_REAR: return c + kPi + jit(.9f);
        case G_SIDES: return c + (k % 2 ? 1 : -1) * kPi / 2 + jit(.8f);
        case G_PAIRS: return c + (k % 2 ? kPi : 0.0f) + jit(.7f);
        case G_RING: return c + TAU_ * k / n + jit(.25f);
        case G_CORNERS: return c + kPi / 4 + (k % 4) * kPi / 2 + jit(.5f);
        case G_TRI: return c + (k % 3) * TAU_ / 3 + jit(.6f);
        case G_FAN: return c + mir * ((f - .5f) * 2.6f) + jit(.15f);
        case G_SPIRAL: return c + mir * k * .45f;
    }
    return c + jit(1);
}

// improv(): a random 3..5 squad formation (an opener plus roles that are unlocked)
static Formation improvFormation(Game& g, const std::vector<int>& rs, std::function<float()> rr) {
    (void)g;
    Formation f{kThemeImprov, {}};
    auto pickOf = [&](const std::vector<int>& a) { return a[std::min((size_t)(rr() * a.size()), a.size() - 1)]; };
    const int n = 3 + (int)(rr() * 3);
    bool used[kRoles] = {};
    std::vector<int> openers;
    for (int r : {(int)R_S, (int)R_V, (int)R_HEAVY, (int)R_FAST}) if (std::find(rs.begin(), rs.end(), r) != rs.end()) openers.push_back(r);
    const int opener = pickOf(openers);
    static const int openGeos[] = {G_FRONT, G_WALL, G_RING, G_TRI, G_CORNERS};
    f.squads.push_back({opener, openGeos[std::min(4, (int)(rr() * 5))], 25 + rr() * 20, 0, rr() < .4f ? 5.0f : 0.0f, 0});
    used[opener] = true;
    while ((int)f.squads.size() < n) {
        const int r = pickOf(rs);
        if (used[r]) { if (rr() < .6f) continue; }
        used[r] = true;
        const bool late = r == R_FAST || r == R_STEALTH || r == R_KAMI;
        const int geo = std::min((int)kGeos - 1, (int)(rr() * kGeos));
        const float share = 10 + rr() * 25, start = late ? .25f + rr() * .3f : rr() * .25f, burst = rr() < .3f ? 4.0f : 0.0f;
        f.squads.push_back({r, geo, share, start, burst, late ? .4f : 0.0f});
    }
    return f;
}

void Game::themeBuildPlan(int total) {
    WaveThemeState& T = theme;
    T.plan.clear();
    T.active = false;
    std::vector<int> rs;
    for (int r = 0; r < kRoles; r++) if (!themeAvail(r).empty()) rs.push_back(r);
    Formation F;
    if (rnd(0, 1) < .3f && !rs.empty()) {
        F = improvFormation(*this, rs, [this] { return rnd(0, 1); });
    } else {
        std::vector<const Formation*> ok;
        for (const Formation& f : library()) if (std::find(T.last.begin(), T.last.end(), f.id) == T.last.end()) ok.push_back(&f);
        if (ok.empty()) for (const Formation& f : library()) ok.push_back(&f);
        F = *ok[std::min(ok.size() - 1, (size_t)(rnd(0, 1) * ok.size()))];
    }
    std::vector<Squad> squads;
    for (const Squad& s : F.squads) if (!themeAvail(s.role).empty()) squads.push_back(s);
    if (squads.empty()) return;
    float sum = 0;
    for (const Squad& s : squads) sum += s.share;
    const float c = rnd(0, 1) * 2 * kPi, mir = rnd(0, 1) < .5f ? 1.0f : -1.0f;
    for (const Squad& s : squads) {
        const int cnt = std::max(1, (int)std::lround(total * s.share / sum));
        const float start = s.start, span = s.span > 0 ? s.span : (1 - start);
        const std::vector<int> pool = themeAvail(s.role);
        const int mainT = pool[std::min(pool.size() - 1, (size_t)(rnd(0, 1) * pool.size()))];
        const int altT = pool[std::min(pool.size() - 1, (size_t)(rnd(0, 1) * pool.size()))];
        const int burst = (int)s.burst;
        for (int k = 0; k < cnt; k++) {
            ThemeSpawn sp;
            sp.key = start + (k + rnd(0, 1) * .6f) / cnt * span;
            sp.type = rnd(0, 1) < .7f ? mainT : altT;
            sp.role = s.role;
            sp.ang = themeGeoAngle(s.geo, k, cnt, c, mir);
            sp.rad = roleRad(s.role);
            sp.gap = burst ? ((k % burst == burst - 1) ? 2.8f : .5f) : 1.0f;
            T.plan.push_back(sp);
        }
    }
    std::stable_sort(T.plan.begin(), T.plan.end(), [](const ThemeSpawn& a, const ThemeSpawn& b) { return a.key < b.key; });
    if ((int)T.plan.size() > total) T.plan.resize(total);
    T.last.push_back(F.id);
    if (T.last.size() > 4) T.last.erase(T.last.begin());
    T.active = !T.plan.empty();
}

// pickEnemyType wrapper: the next planned enemy (or -1 = use the normal pick). Also records the current entry for angle/radius/gap.
int Game::themePick() {
    WaveThemeState& T = theme;
    if (wave <= 1) { T.last.clear(); T.wave = -1; }
    if (T.wave != wave) {
        T.wave = wave; T.i = 0; T.hasCur = false; T.plan.clear(); T.active = false;
        if (wave >= kThemeMinWave && wave % 10 != 0) themeBuildPlan(std::max(4, spawnLeft ? spawnLeft : 10));
    }
    if (!T.active || T.i >= T.plan.size()) { T.hasCur = false; return -1; }
    T.cur = T.plan[T.i++];
    T.hasCur = true;
    return T.cur.type;
}

}  // namespace neon
