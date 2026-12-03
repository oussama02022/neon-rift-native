// Game unit: boss movement and attack patterns. Moved verbatim from Game.cpp (A1). Built via #include at the end of Game.cpp.
#include "Game.h"
#include "GameInternal.h"

namespace neon {

void Game::updateBoss(float dt) {
    if (!boss.active) return;
    if (boss.frozen > 0) { boss.frozen -= dt; return; }
    const float k = 2.0f / height;  // px -> world
    const float dx = playerX - boss.x, dy = playerY - boss.y;
    const float d = std::max(.001f, std::hypot(dx, dy)), a = std::atan2(dy, dx), dpx = d / k;
    boss.phase = boss.hp > boss.maxHp * .66f ? 1 : (boss.hp > boss.maxHp * .33f ? 2 : 3);
    const float speed = boss.speed * (1 + (boss.phase - 1) * .25f) * k;
    if (dpx > 280) { boss.x += std::cos(a) * speed * dt; boss.y += std::sin(a) * speed * dt; }
    else if (dpx < 220) { boss.x -= std::cos(a) * speed * .6f * dt; boss.y -= std::sin(a) * speed * .6f * dt; }
    boss.shot -= dt;
    boss.touchCd = std::max(0.0f, boss.touchCd - dt);
    if (boss.shot <= 0) bossAttack();
    if (boss.burstLeft > 0) {
        boss.burstT -= dt;
        if (boss.burstT <= 0) { boss.burstT = .3f; boss.burstLeft--; bossAimedVolley(); }
    }
    if (d < (boss.r + 16) * k && boss.touchCd <= 0) {
        playerHp = std::max(0.0f, playerHp - 7);
        boss.touchCd = .6f;
        hitTimer = .15f;
        emit(EvType::PlayerHit, playerX, playerY, 16, 1, .2f, .2f);
    }
}

namespace {
constexpr int kBossPat[20] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 2, 3, 12, 5, 1, 15, 12, 8, 15, 19};
constexpr float kBossDmg[20] = {12, 12, 13, 11, 13, 12, 14, 14, 14, 13, 13, 13, 14, 13, 15, 15, 14, 15, 15, 15};
}  // namespace

// One boss attack: 20 bosses share 11 patterns (ported from the original boss tables). Speeds are px/s.
void Game::bossAimedVolley() {
    Boss& b = boss;
    const float k = 2.0f / height, aim = std::atan2(playerY - b.y, playerX - b.x), sp = 330 * k;
    const int n = b.phase == 3 ? 9 : 7;
    for (int i = 0; i < n; i++) {
        const float aa = aim + (i - (n - 1) / 2.0f) * .11f;
        bullets.push_back({b.x, b.y, std::cos(aa) * sp, std::sin(aa) * sp, 3, 6, kBossDmg[b.id % 20], true, KIND_BOSS});
    }
}

void Game::bossAttack() {
    Boss& b = boss;
    const float k = 2.0f / height, p = (float)b.phase, kPi2 = 2 * kPi;
    const float dmg = kBossDmg[b.id % 20], aggr = 1 + (p - 1) * .15f;
    int pat = kBossPat[b.id % 20];
    if (pat == 19) { static const int f[4] = {0, 15, 4, 6}; pat = f[(int)rnd(0, 3.99f)]; }
    auto shot = [&](float ang, float spd, float ox = 0, float oy = 0) {
        bullets.push_back({b.x + ox, b.y + oy, std::cos(ang) * spd * k, std::sin(ang) * spd * k, 3, 6, dmg, true, KIND_BOSS});
    };
    auto radial = [&](int n, float spd = 240) { for (int i = 0; i < n; i++) shot(b.spiral + kPi2 * i / n, spd); };
    auto aimed = [&](int n, float spread, float spd = 330) {
        const float aim = std::atan2(playerY - b.y, playerX - b.x);
        for (int i = 0; i < n; i++) shot(aim + (i - (n - 1) / 2.0f) * spread, spd);
    };
    const int ph = b.phase;
    switch (pat) {
        case 0: radial(ph == 3 ? 16 : ph == 2 ? 12 : 8); b.spiral += .23f; b.shot = 1.9f / aggr; break;
        case 1: aimed(ph == 3 ? 8 : ph == 2 ? 6 : 4, .12f); b.burstLeft = 2; b.burstT = .15f; b.shot = 2.6f / aggr; break;
        case 2: { b.spiral += .7f; const int arms = ph == 3 ? 5 : 4; for (int i = 0; i < arms; i++) shot(b.spiral + kPi2 * i / arms, 330); b.shot = .4f / aggr; break; }
        case 3: {  // wall with a gap to slip through
            const int n = ph == 3 ? 20 : ph == 2 ? 16 : 12, gap = 2 + (int)rnd(0, n - 4 - .01f);
            const float aim = std::atan2(playerY - b.y, playerX - b.x);
            for (int i = 0; i < n; i++) { if (i >= gap && i < gap + 4) continue; shot(aim + (i - (n - 1) / 2.0f) * .15f, 260); }
            b.shot = 2.0f / aggr; break;
        }
        case 4: { for (int i = 0; i < 4; i++) shot(i * kPi / 2 + b.spiral, 300); radial((ph == 3 ? 12 : ph == 2 ? 8 : 4) + 4); aimed(ph == 3 ? 7 : ph == 2 ? 5 : 3, .14f); b.shot = 1.5f / aggr; break; }
        case 5: radial(ph == 3 ? 24 : ph == 2 ? 20 : 16, ph == 3 ? 280 : ph == 2 ? 260 : 240); b.shot = 3.2f / aggr; break;
        case 6: { b.spiral += .35f; for (int i = 0; i < 2; i++) { shot(b.spiral + i * kPi, 260); shot(b.spiral + i * kPi + .5f, 260); } b.shot = .15f / aggr; break; }
        case 7: { b.spiral -= .5f; const int arms = ph == 3 ? 4 : 3; for (int i = 0; i < arms; i++) shot(b.spiral + kPi2 * i / arms + kPi, 280); b.shot = .15f / aggr; break; }
        case 8: {  // four fast lances with a trail
            const float base = std::atan2(playerY - b.y, playerX - b.x);
            for (int i = 0; i < 4; i++) for (int j = 0; j < 6; j++) {
                const float a = base + i * kPi / 2 + .12f;
                shot(a, 400, -std::cos(a) * 16 * j * k, -std::sin(a) * 16 * j * k);
            }
            b.shot = 2.8f / aggr; break;
        }
        case 9: radial(ph == 3 ? 20 : ph == 2 ? 16 : 12); aimed(ph == 3 ? 7 : 5, .12f); b.shot = 2.4f / aggr; break;
        case 12: {  // blink near the player, then fire a volley
            const float a = rnd(0, kPi2), r = rnd(200, 280) * k;
            b.x = playerX + std::cos(a) * r; b.y = playerY + std::sin(a) * r;
            emit(EvType::Teleport, b.x, b.y, b.r * k, 1, .4f, .9f);
            bossAimedVolley(); b.burstLeft = ph == 3 ? 2 : 1; b.burstT = .5f; b.shot = 2.5f / aggr; break;
        }
        case 15: aimed(ph == 3 ? 12 : ph == 2 ? 9 : 6, .2f, 260); radial(ph == 3 ? 16 : 10); b.shot = 1.5f / aggr; break;
        default: radial(8); b.shot = 2; break;
    }
}

}  // namespace neon
