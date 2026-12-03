// XP orbs: drop, merge, magnet, pickup (part A).
// Included by Game.cpp (not listed in the build files yet, see CONVERSION_PLAN.md section 6).
#include "Game.h"

#include <cmath>
#include <vector>

namespace neon {

void Game::dropOrbs(const Enemy& e) {
    if (orbs.size() >= 600) return;
    orbs.push_back({e.x + rnd(-20, 20) * 2.0f / height, e.y + rnd(-20, 20) * 2.0f / height, kEnemyDefs[e.type].val, 0});
}

void Game::updateOrbs(float dt) {
    orbMergeTimer_ -= dt;
    if (orbMergeTimer_ <= 0) {  // merge crowded orbs to keep counts low (ORB_MERGE_* in orb.js)
        orbMergeTimer_ = .5f;
        const int n = (int)orbs.size();
        if (n >= 20) {
            const float rad = 48.0f * 2.0f / height;
            std::vector<char> dead(n, 0);
            for (int i = 0; i < n && i < 300; i++) {
                if (dead[i]) continue;
                for (int j = i + 1; j < n && j < 300; j++)
                    if (!dead[j] && orbs[i].kind == orbs[j].kind && std::hypot(orbs[i].x - orbs[j].x, orbs[i].y - orbs[j].y) < rad) {
                        orbs[i].v += orbs[j].v;
                        dead[j] = 1;
                    }
            }
            size_t w = 0;
            for (int i = 0; i < n; i++) if (!dead[i]) orbs[w++] = orbs[i];
            orbs.resize(w);
        }
    }
    const float mag = magnetRadius() * 2.0f / height, pickup = (16 + 9) * 2.0f / height;
    for (int i = (int)orbs.size() - 1; i >= 0; i--) {
        Orb& o = orbs[i];
        float d = std::hypot(playerX - o.x, playerY - o.y);
        if (d < mag) {
            const float a = std::atan2(playerY - o.y, playerX - o.x);
            const float sp = (180.0f + (mag - d) * height) * 2.0f / height;
            o.x += std::cos(a) * sp * dt;
            o.y += std::sin(a) * sp * dt;
            d = std::hypot(playerX - o.x, playerY - o.y);
        }
        if (d < pickup) {
            emit(EvType::OrbPickup, o.x, o.y, 6, .32f, .95f, 1.0f);
            gainXp(o.v);
            orbs.erase(orbs.begin() + i);
            if (levelUpPending) break;
        }
    }
}

}  // namespace neon
