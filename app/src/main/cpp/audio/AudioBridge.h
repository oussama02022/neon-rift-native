#pragma once
// Part E1 — maps gameplay Events (game/Game.h) to sounds, following the call sites of the original JS:
//   shoot / weapon_<id>  (player.js:636, weapon fire)      hit / boss_hit (bullet.js:256-258)
//   enemy_die(<type>)    (polish.js / enemy kill)           player_hurt    (player.js:1036)
//   explode              (bullet.js, extras.js nova)        xp             (orb.js:61)
//   extra_pickup / heal  (extras.js:261)                    level          (player.js:1102)
//   wave start           (utils.js showWaveAlert: wave_complete, or boss_spawn on boss waves)
// It only reads the events: Fx::update() clears them afterwards, so consume() must run before Fx::update().
#include <vector>

#include "Mixer.h"
#include "game/Game.h"

namespace neon::audio {

class AudioBridge {
public:
    explicit AudioBridge(Mixer& m) : mixer_(m) {}
    // Listener = the player's world position and half the visible area; enemy-side sounds are then panned left/right and softened with distance
    struct Listener { float x = 0, y = 0, halfW = 0, halfH = 0; };
    void consume(const std::vector<Event>& events, double nowMs, const Listener* l = nullptr);

    // Pure mapping, exposed for tests. Returns false when the event makes no sound.
    static bool map(const Event& e, Sfx& sfx, int& variant);

private:
    Mixer& mixer_;
};

}  // namespace neon::audio
