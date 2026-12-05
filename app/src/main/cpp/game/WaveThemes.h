// Port of js/systems/waveThemes.js (v3): from wave 6 every endless wave is planned in advance as an army of squads
// (role + spawn geometry + start time + burst rhythm) taken from 23 written formations or improvised (~30%).
#pragma once
#include <vector>

namespace neon {

struct ThemeSpawn { float key = 0; int type = 0, role = 0; float ang = 0, rad = 0, gap = 1; };

struct WaveThemeState {
    int wave = -1;
    std::vector<int> last;  // formation ids of the last 4 waves (improvised = kThemeImprov)
    std::vector<ThemeSpawn> plan;
    size_t i = 0;
    bool hasCur = false, active = false;
    ThemeSpawn cur;
};

inline constexpr int kThemeMinWave = 6, kThemeImprov = 100, kThemeLibSize = 23;

}  // namespace neon
