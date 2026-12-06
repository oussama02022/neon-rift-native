#pragma once
// Part E4 — music player (MusicSource of the mixer). Mirrors js/systems/music.js for the tracks that exist in assets/music:
//  * a track is decoded once to int16 (decodeOggPcm16) and looped
//  * switching track cross-fades: 0.8 s between menu and play, 0.3 s for the rest (boss, win, lose)
//  * the play track remembers its position: going to the boss and back resumes it where it stopped (the others restart);
//    menu / victory / defeat forget it, so the next run starts from the beginning (music.js clears _saved there)
// Threading: play()/setters are game/JNI-thread calls, render() runs on the audio thread; they talk through atomics only.
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

#include "Mixer.h"
#include "OggDecoder.h"

namespace neon::audio {

enum class MusicSlot : int { Menu = 0, Game = 1, Boss = 2, Win = 3, Lose = 4, Count = 5, None = -1 };

class MusicPlayer : public MusicSource {
public:
    explicit MusicPlayer(int outSampleRate = 48000);
    // Hand over a decoded track (any thread). Replaced tracks stay alive until the player is destroyed (in-flight render).
    void setTrack(MusicSlot s, std::shared_ptr<const PcmTrack> t);
    bool hasTrack(MusicSlot s) const { return tracks_[(int)s].load() != nullptr; }
    // Request a track (any thread). No-op when it is already the target. fadeSec < 0 picks the original's value for that slot.
    void play(MusicSlot s, float fadeSec = -1);
    void stop(float fadeSec = .3f) { play(MusicSlot::None, fadeSec); }
    void setEnabled(bool on) { enabledAtomic_.store(on); }  // settings "music"
    void setVolume(float v) { volumeAtomic_.store(v < 0 ? 0 : v > 1 ? 1 : v); }  // settings "musicVolume" 0..1 (original default 0.35)
    MusicSlot target() const { return (MusicSlot)target_.load(); }
    static float defaultFade(MusicSlot to, MusicSlot from);
    // audio thread
    void setOutputRate(int hz) override { outRate_ = hz > 0 ? hz : 48000; }
    void render(float* stereo, int frames) override;

private:
    struct Deck { const PcmTrack* t = nullptr; int slot = -1; double pos = 0; float gain = 0, dGain = 0; };
    void startDeck(Deck& d, int slot, double pos);
    static void mix(Deck& d, float* out, int frames, int outRate, float vol0, float dVol, float& dGain);

    std::array<std::atomic<const PcmTrack*>, (int)MusicSlot::Count> tracks_{};
    std::vector<std::shared_ptr<const PcmTrack>> keep_;
    std::atomic<int> target_{-1};
    std::atomic<std::uint32_t> serial_{0};
    std::atomic<float> fade_{.8f};
    std::atomic<bool> enabledAtomic_{true};
    bool enabled_ = true;
    std::atomic<float> volumeAtomic_{.35f};
    float volume_ = .35f;
    int outRate_;
    // audio thread
    std::uint32_t seenSerial_ = 0;
    Deck cur_;
    std::array<Deck, 3> old_;  // tracks still fading out: a new request during a cross-fade must not cut the previous one
    std::array<double, (int)MusicSlot::Count> saved_{};
    float curVol_ = 0;
    float volSm_ = -1;         // smoothed volume (setTargetAtTime 0.03 s); -1 = not initialised
};

}  // namespace neon::audio
