// save.js saveGame / loadGame for the endless run: wave, score and the player's build (hp, level, xp, upgrades, weapon, shards).
// Text format is native (key=value lines). Loading restarts the run, restores the snapshot and starts the saved wave again.
#include "Game.h"

#include <cmath>
#include <cstdlib>
#include <map>
#include <sstream>

namespace neon {

std::string Game::saveRun() const {
    std::ostringstream o;
    o << "v=1\nwave=" << wave << "\nkills=" << kills << "\nlevel=" << level << "\nxp=" << xp << "\nxpNext=" << xpNext
      << "\nmaxHp=" << playerMaxHp << "\nhp=" << playerHp << "\nshards=" << shards << "\nblade=" << bladeStartWave
      << "\nnukeCharge=" << nukeCharge << "\nnukeReady=" << nukeReady << "\nsecIdx=" << secondaryIndex_ << "\nsecCharges=" << secondaryCharges_
      << "\nsecCur=" << (int)secondaryCurrent_ << "\nforce=" << (int)weaponForcePick_ << "\nlastEvent=" << lastEventWave << "\nup=";
    for (int i = 0; i < kUpgradeCount; i++) o << upLevel[i] << (i + 1 < kUpgradeCount ? "," : "");
    o << "\nbonus=";
    for (int i = 0; i < kUpgradeCount; i++) o << upBonus[i] << (i + 1 < kUpgradeCount ? "," : "");
    o << '\n';
    return o.str();
}

bool Game::loadRun(const std::string& text) {
    std::map<std::string, std::string> kv;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) { const size_t e = line.find('='); if (e != std::string::npos) kv[line.substr(0, e)] = line.substr(e + 1); }
    auto num = [&](const char* k, double d) { auto it = kv.find(k); if (it == kv.end()) return d; const double v = std::atof(it->second.c_str()); return std::isfinite(v) ? v : d; };
    if (num("v", 0) != 1) return false;
    const double hp = num("hp", 0), maxHp = num("maxHp", 0);
    if (!(hp > 0) || !(maxHp > 0) || num("wave", 0) < 1) return false;  // loadGame: corrupt save rejected
    start(); headStartQueue_ = false;  // a resumed run does not repeat the head start
    wave = std::max(1, (int)num("wave", 1));
    kills = std::max(0, (int)num("kills", 0));
    level = std::max(1, (int)num("level", 1)); xp = (float)std::max(0.0, num("xp", 0)); xpNext = (float)std::max(1.0, num("xpNext", base::XP_BASE));
    playerMaxHp = (float)maxHp; playerHp = (float)std::min(hp, maxHp);
    shards = (float)std::max(0.0, num("shards", 0)); bladeStartWave = std::max(1, (int)num("blade", 1));
    nukeCharge = (float)num("nukeCharge", 0); nukeReady = (int)num("nukeReady", 0); lastEventWave = (int)num("lastEvent", 0);
    auto list = [&](const char* k, auto&& set) { auto it = kv.find(k); if (it == kv.end()) return; std::istringstream s(it->second); std::string t; for (int i = 0; i < kUpgradeCount && std::getline(s, t, ','); i++) set(i, std::atof(t.c_str())); };
    list("up", [&](int i, double v) { upLevel[i] = std::max(0, (int)v); });
    list("bonus", [&](int i, double v) { upBonus[i] = (float)v; });
    const int si = (int)num("secIdx", -1);
    if (si >= 0 && si < kWeaponCount) {
        secondaryIndex_ = si; secondaryCharges_ = std::max(0, (int)num("secCharges", 0));
        secondaryCurrent_ = num("secCur", 1) != 0; weaponForcePick_ = num("force", 0) != 0; exhausted_ = secondaryCharges_ <= 0;
        run.weaponsUsed |= 1u << si;
    }
    runSaveSeq = 0;
    beginWave();  // spawns the saved wave (start() had begun wave 1)
    return true;
}

}  // namespace neon
