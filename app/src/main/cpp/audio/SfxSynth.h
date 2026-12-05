#pragma once
// Part E3c — offline renderer of the procedural sound effects of js/systems/audio.js (_S table, _T/_N helpers, _renderSfx,
// _trimBuf). The original builds every effect from oscillators, filtered noise and gain envelopes and pre-renders them to
// 22050 Hz mono buffers; this does the same on the CPU so the sounds that have no .ogg file get their real original sound
// instead of a stand-in. Randomness (_rv, noise) uses a generator seeded from the sound's name: renders are repeatable.
#include <cstdint>
#include <string>
#include <vector>

#include "Mixer.h"

namespace neon::audio {

// Renders one sound. `who` is the enemy / pickup / boss name some sounds vary by (enemy_die, extra_pickup, ...); "" = default.
// Returns false for sounds that have no synth definition in the original.
bool synthSfx(Sfx id, const std::string& who, Sample& out);

// Registers a synthesized sample for every Sfx that has none yet, plus enemy_die per enemy type (variant = EnemyType) and
// extra_pickup per pickup kind (variant = PickupKind). Sounds that already have a sample (assets/sfx) are never replaced.
// Returns how many samples were added.
int synthMissingSfx(Mixer& mixer);

namespace synth {
// Building blocks, exposed for tests.
enum class Wave { Sine, Square, Saw, Triangle };
enum class Filt { Lowpass, Highpass, Bandpass };

// WebAudio BiquadFilterNode: lowpass/highpass take Q in dB, bandpass takes a linear Q (Web Audio spec formulas).
class Biquad {
public:
    Biquad(Filt type, float q, int sampleRate) : type_(type), q_(q), sr_(sampleRate) {}
    void setFrequency(float hz);
    float process(float x) {
        const float y = b0_ * x + z1_;
        z1_ = b1_ * x - a1_ * y + z2_;
        z2_ = b2_ * x - a2_ * y;
        return y;
    }
private:
    Filt type_; float q_; int sr_;
    float b0_ = 1, b1_ = 0, b2_ = 0, a1_ = 0, a2_ = 0, z1_ = 0, z2_ = 0;
};
float hash01(const std::string& s);  // _hash01: FNV-1a, 0..1
}  // namespace synth

}  // namespace neon::audio
