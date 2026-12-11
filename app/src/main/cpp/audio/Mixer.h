#pragma once
// Part E1 — software mixer. Mirrors the bus layout of js/systems/audio.js (_ensureBus):
//   voices -> sfxBus(gain) ┐
//   music source -> musicBus(duck gain) ┴-> compressor -> soft limiter -> master 0.85
// Threading: trigger()/setX() are called from the game (GL) thread, render() from the audio thread.
// They talk through a lock-free single-producer/single-consumer command ring, so render() never blocks.
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <map>
#include <vector>

#include "AudioConfig.h"

namespace neon::audio {

struct Sample {
    std::vector<float> data;  // interleaved
    int channels = 1;         // 1 or 2
    int sampleRate = 22050;   // original renders SFX at 22050 Hz
    int frames() const { return channels > 0 ? (int)(data.size() / channels) : 0; }
};

// Music (E4) plugs in here: write `frames` stereo-interleaved samples into `stereo` (overwrite, not add).
class MusicSource {
public:
    virtual ~MusicSource() = default;
    virtual void render(float* stereo, int frames) = 0;
    virtual void setOutputRate(int) {}  // the mixer tells the source the device rate (E4: resampling)
};

class Mixer {
public:
    static constexpr int kMaxVoices = 10;   // _MAX_VOICES: normal-priority sounds are dropped above this
    static constexpr int kLowVoices = 6;    // _LOW_VOICES: low-priority sounds are dropped above this
    static constexpr int kPhysVoices = 32;  // hard cap of simultaneously playing sources

    explicit Mixer(int outSampleRate = 48000, unsigned seed = 1);

    // ---- game thread ----
    // Register a rendered/decoded sound. variant = -1 is the default for that Sfx; other values are per-type
    // variants (e.g. enemy type for EnemyDie, same idea as the original's `enemy_die:<type>` buffers).
    void setSample(Sfx id, int variant, std::shared_ptr<const Sample> s);
    // Same rules as sfx(name, who): min-gap throttle, voice-count gating by priority, music ducking,
    // ±5% pitch jitter (unless fixed pitch) and the rising "xp chain" pitch. Returns true when it was played.
    bool trigger(Sfx id, double nowMs, int variant = -1, float pan = 0, float atten = 1);  // pan -1..1 and atten 0..1: positional sounds (owner)
    // Fills every sound that has no sample yet with the one fallbackFor() names (AudioConfig.h). Call after the bank is
    // loaded; returns how many sounds were filled. Sounds that already have a sample are never touched.
    int applyFallbacks();
    // True when exactly this (sound, variant) has a sample (no fallback to the default variant).
    bool hasSample(Sfx id, int variant = -1) const { return bank_.count({(int)id, variant}) != 0; }
    void setSfxVolume(float v);            // 0..1, original default 0.9
    // Owner: separate volume per sound group (0 player/weapons, 1 enemies+bosses, 2 companions, 3 interface), 0..1, default 1
    void setCategoryVolume(int c, float v) { if (c >= 0 && c < 4) catVol_[c].store(std::max(0.0f, std::min(1.0f, v))); }
    static int category(Sfx id);
    void setEnabled(bool on) { enabled_ = on; }  // state.audioOn
    void setHold(bool hold) { hold_ = hold; }    // audioAdHold (ads): no new sounds
    void setMusicSource(MusicSource* m) { if (m) m->setOutputRate(outRate_); music_.store(m); }
    void setOutputRate(int hz) { outRate_ = hz > 0 ? hz : 48000; if (MusicSource* m = music_.load()) m->setOutputRate(outRate_); }
    void duckMusic(float amount, float holdSec);  // _duck()

    // ---- audio thread ----
    void render(float* stereoOut, int frames);

    // ---- diagnostics (safe to read from any thread) ----
    int activeVoices() const { return voices_.load(); }
    float musicGain() const { return musicGain_.load(); }
    float lastRate() const { return lastRate_; }
    int accepted(Sfx s) const { return accepted_[(int)s]; }
    int dropped(Sfx s) const { return dropped_[(int)s]; }

private:
    struct Cmd { enum Type : std::uint8_t { Play, Duck } type; const Sample* s; float a, b; float pan = 0; };
    struct Voice { const Sample* s = nullptr; double pos = 0, step = 1; bool active = false; float gain = 1, gl = 1, gr = 1; };

    bool push(const Cmd& c);
    float rnd();  // [0,1) deterministic xorshift, game thread only
    const Sample* find(Sfx id, int variant) const;

    // command ring (SPSC)
    static constexpr unsigned kRing = 256;
    std::array<Cmd, kRing> ring_{};
    std::atomic<unsigned> head_{0}, tail_{0};

    // game-thread state
    std::map<std::pair<int, int>, std::shared_ptr<const Sample>> bank_;
    std::vector<std::shared_ptr<const Sample>> graveyard_;  // replaced samples stay alive for in-flight voices
    std::array<double, (int)Sfx::Count> lastMs_{};
    std::array<int, (int)Sfx::Count> accepted_{}, dropped_{};
    unsigned rng_;
    int xpChain_ = 0;
    double xpLast_ = 0;
    float lastRate_ = 1;
    bool enabled_ = true, hold_ = false;
    std::atomic<float> sfxVol_{0.9f};
    std::atomic<float> catVol_[4] = {{1.0f}, {1.0f}, {1.0f}, {1.0f}};

    // audio-thread state
    int outRate_;
    std::array<Voice, kPhysVoices> voices_arr_{};
    double compLastAny_ = 0;                      // companionSfx.js: lastAny / active (expiry times of recently started companion sounds)
    std::array<double, 8> compEnd_{};
    std::atomic<int> voices_{0};
    std::atomic<MusicSource*> music_{nullptr};
    std::atomic<float> musicGain_{1.0f};
    float sfxGain_ = 0.9f, musicG_ = 1, musicTarget_ = 1, musicTc_ = 0.35f, duckHold_ = 0;
    float compGainDb_ = 0;
    std::vector<float> musicBuf_;
};

}  // namespace neon::audio
