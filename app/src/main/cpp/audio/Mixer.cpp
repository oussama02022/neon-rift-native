#include "Mixer.h"

#include <algorithm>
#include <cmath>

namespace neon::audio {

namespace {
constexpr float kMasterGain = 0.85f;                     // out.gain.value
constexpr float kCompThresholdDb = -12, kCompKneeDb = 24, kCompRatio = 3;  // DynamicsCompressor settings
constexpr float kCompAttack = 0.006f, kCompRelease = 0.25f;
constexpr int kMinorSteps[11] = {0, 2, 3, 5, 7, 8, 10, 12, 14, 15, 17};     // _MINOR_STEPS
constexpr float kPi = 3.14159265358979f;

// _ensureBus WaveShaper curve: linear below K = 0.6, tanh soft clip above. 512 points like the original.
struct Limiter {
    float c[512];
    Limiter() {
        const float K = 0.6f;
        for (int i = 0; i < 512; i++) {
            const float x = i / 255.5f - 1, a = std::fabs(x);
            c[i] = a <= K ? x : (x < 0 ? -1.0f : 1.0f) * (K + (1 - K) * std::tanh((a - K) / (1 - K)));
        }
    }
    float operator()(float x) const {
        x = std::max(-1.0f, std::min(1.0f, x));
        const float p = (x + 1) * 255.5f;
        const int i = std::min(510, (int)p);
        return c[i] + (c[i + 1] - c[i]) * (p - i);
    }
};
const Limiter& limiter() { static const Limiter l; return l; }
}  // namespace

Mixer::Mixer(int outSampleRate, unsigned seed) : rng_(seed ? seed : 1u), outRate_(outSampleRate > 0 ? outSampleRate : 48000) {
    lastMs_.fill(-1e12);  // a sound that never played is never throttled (the JS uses a huge performance.now())
    xpLast_ = -1e12;
}

float Mixer::rnd() {
    rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
    return (rng_ & 0xFFFFFF) / 16777216.0f;
}

void Mixer::setSample(Sfx id, int variant, std::shared_ptr<const Sample> s) {
    auto& slot = bank_[{(int)id, variant}];
    if (slot) graveyard_.push_back(slot);
    slot = std::move(s);
}

const Sample* Mixer::find(Sfx id, int variant) const {
    auto it = bank_.find({(int)id, variant});
    if (it == bank_.end() && variant != -1) it = bank_.find({(int)id, -1});
    return it == bank_.end() ? nullptr : it->second.get();
}

int Mixer::applyFallbacks() {
    int filled = 0;
    for (int i = 1; i < (int)Sfx::Count; i++) {
        const Sfx fb = fallbackFor((Sfx)i);
        if (fb == Sfx::Count || bank_.count({i, -1})) continue;
        auto it = bank_.find({(int)fb, -1});
        if (it == bank_.end()) continue;
        bank_[{i, -1}] = it->second;  // shared: the mixer only reads samples
        filled++;
    }
    return filled;
}

bool Mixer::push(const Cmd& c) {
    const unsigned h = head_.load(std::memory_order_relaxed), t = tail_.load(std::memory_order_acquire);
    if (h - t >= kRing) return false;
    ring_[h % kRing] = c;
    head_.store(h + 1, std::memory_order_release);
    return true;
}

void Mixer::setSfxVolume(float v) { sfxVol_.store(std::max(0.0f, std::min(1.0f, v))); }

int Mixer::category(Sfx id) {
    if (id >= Sfx::CompSkillPixie && id <= Sfx::CompCompReturn) return 2;
    switch (id) {
        case Sfx::CompanionHit: case Sfx::CompanionDown: return 2;
        case Sfx::Hit: case Sfx::Crit: case Sfx::BossHit: case Sfx::EnemyDie: case Sfx::EnemyShoot: case Sfx::BossShoot:
        case Sfx::EnemySpawn: case Sfx::BossRumble: case Sfx::BossSpawn: case Sfx::BossPhase: case Sfx::BossDie: case Sfx::MeteorWarn: case Sfx::MeteorFall: case Sfx::MeteorAlert: return 1;
        case Sfx::Click: case Sfx::MenuHover: case Sfx::MenuOpen: case Sfx::MenuClose: case Sfx::Unlock: case Sfx::Error:
        case Sfx::Achievement: case Sfx::LevelWin: case Sfx::LevelLose: case Sfx::Gameover: return 3;
        default: break;
    }
    if (id >= Sfx::Shoot && id <= Sfx::ProcKnock) return 0;
    if (id == Sfx::Heartbeat || id == Sfx::Synergy || id == Sfx::MoveHum || id == Sfx::Dash || id == Sfx::DashReady || id == Sfx::PlayerHurt || id == Sfx::Heal || id == Sfx::Lifesteal) return 0;
    return -1;  // everything else follows only the general effects volume
}

void Mixer::duckMusic(float amount, float holdSec) { push({Cmd::Duck, nullptr, amount, holdSec}); }

bool Mixer::trigger(Sfx id, double nowMs, int variant, float pan, float atten) {
    if (!enabled_ || hold_) return false;
    const SfxCfg& cfg = kSfxCfg[(int)id];
    const int voices = voices_.load();
    // throttle, then voice gating by priority (priority 2 is never dropped) — same order as sfx()
    if (nowMs - lastMs_[(int)id] < cfg.gapMs) { dropped_[(int)id]++; return false; }
    if (cfg.prio == 0 ? voices > kLowVoices : (cfg.prio < 2 && voices > kMaxVoices)) { dropped_[(int)id]++; return false; }
    const Sample* s = find(id, variant);
    if (!s) { dropped_[(int)id]++; return false; }  // not rendered/loaded yet
    const bool comp = id >= Sfx::CompSkillPixie && id <= Sfx::CompCompReturn;
    if (comp) {  // companionSfx.js play(): non-important sounds -> no two within 70 ms and at most 2 companion sounds still playing
        int active = 0;
        for (double e : compEnd_) if (e > nowMs) active++;
        if (cfg.prio < 2 && (nowMs - compLastAny_ < 70 || active >= 2)) { dropped_[(int)id]++; return false; }
        compLastAny_ = nowMs;
        for (double& e : compEnd_) if (e <= nowMs) { e = nowMs + std::min(900.0, 1000.0 * s->frames() / s->sampleRate + 30); break; }
    }
    lastMs_[(int)id] = nowMs;

    const Duck d = duckFor(id);
    if (d.amount < 1) duckMusic(d.amount, d.hold);
    float rate = fixedPitch(id) ? 1.0f : 1 + (rnd() * 2 - 1) * 0.05f;
    if (id == Sfx::Xp) {  // rising minor-scale pitch while orbs are collected in quick succession
        xpChain_ = (nowMs - xpLast_ < 280) ? std::min(xpChain_ + 1, 10) : 0;
        xpLast_ = nowMs;
        rate = std::pow(2.0f, kMinorSteps[xpChain_] / 12.0f);
    }
    lastRate_ = rate;
    const int cat = category(id);
    const float cg = (cat < 0 ? 1.0f : catVol_[cat].load()) * std::max(0.0f, std::min(1.0f, atten));
    if (cg <= 0.001f) return false;
    if (!push({Cmd::Play, s, rate, cg, std::max(-1.0f, std::min(1.0f, pan))})) { dropped_[(int)id]++; return false; }
    accepted_[(int)id]++;
    return true;
}

void Mixer::render(float* out, int frames) {
    // 1) drain commands
    for (unsigned t = tail_.load(std::memory_order_relaxed); t != head_.load(std::memory_order_acquire); t++) {
        const Cmd& c = ring_[t % kRing];
        if (c.type == Cmd::Duck) {
            musicTarget_ = c.a; musicTc_ = 0.025f; duckHold_ = c.b;
        } else {
            for (Voice& v : voices_arr_) {
                if (v.active) continue;
                v.s = c.s; v.pos = 0; v.active = true; v.gain = c.b > 0 ? c.b : 1.0f;
                { const float a = (c.pan + 1.0f) * 0.78539816f; v.gl = std::cos(a) * 1.41421356f; v.gr = std::sin(a) * 1.41421356f; }  // constant-power pan, 1.0 at the centre
                v.step = (double)c.s->sampleRate / outRate_ * c.a;
                voices_.fetch_add(1);
                break;
            }
        }
        tail_.store(t + 1, std::memory_order_release);
    }

    const float dt = 1.0f / outRate_;
    const float volTarget = sfxVol_.load();
    const float volK = 1 - std::exp(-dt / 0.02f);                        // setTargetAtTime(_sg, t, 0.02)
    const float attackK = std::exp(-dt / kCompAttack), releaseK = std::exp(-dt / kCompRelease);
    MusicSource* ms = music_.load();
    if ((int)musicBuf_.size() < frames * 2) musicBuf_.assign(frames * 2, 0.0f);
    if (ms) ms->render(musicBuf_.data(), frames);

    for (int f = 0; f < frames; f++) {
        sfxGain_ += (volTarget - sfxGain_) * volK;
        // music duck: hold at `amount`, then return to 1 with time constant 0.35 s
        if (duckHold_ > 0) { duckHold_ -= dt; if (duckHold_ <= 0) { musicTarget_ = 1; musicTc_ = 0.35f; } }
        musicG_ += (musicTarget_ - musicG_) * (1 - std::exp(-dt / musicTc_));

        float l = 0, r = 0;
        for (Voice& v : voices_arr_) {
            if (!v.active) continue;
            const Sample& s = *v.s;
            const int n = s.frames(), i = (int)v.pos;
            if (i >= n - 1) { v.active = false; voices_.fetch_sub(1); continue; }
            const float fr = (float)(v.pos - i);
            if (s.channels == 2) {
                l += (s.data[2 * i] + (s.data[2 * i + 2] - s.data[2 * i]) * fr) * v.gain * v.gl;
                r += (s.data[2 * i + 1] + (s.data[2 * i + 3] - s.data[2 * i + 1]) * fr) * v.gain * v.gr;
            } else {
                const float m = s.data[i] + (s.data[i + 1] - s.data[i]) * fr;
                l += m * v.gain * v.gl; r += m * v.gain * v.gr;
            }
            v.pos += v.step;
        }
        l *= sfxGain_; r *= sfxGain_;
        if (ms) { l += musicBuf_[2 * f] * musicG_; r += musicBuf_[2 * f + 1] * musicG_; }

        // compressor (feed-forward, soft knee, stereo-linked peak detector)
        const float peak = std::max(std::fabs(l), std::fabs(r));
        float wantDb = 0;
        if (peak > 1e-4f) {
            const float x = 20 * std::log10(peak), over = x - kCompThresholdDb;
            if (2 * over > kCompKneeDb) wantDb = over / kCompRatio - over;
            else if (2 * over > -kCompKneeDb) { const float q = over + kCompKneeDb / 2; wantDb = (1 / kCompRatio - 1) * q * q / (2 * kCompKneeDb); }
        }
        const float k = wantDb < compGainDb_ ? attackK : releaseK;
        compGainDb_ = wantDb + (compGainDb_ - wantDb) * k;
        const float g = std::pow(10.0f, compGainDb_ / 20);

        out[2 * f] = limiter()(l * g) * kMasterGain;
        out[2 * f + 1] = limiter()(r * g) * kMasterGain;
    }
    musicGain_.store(musicG_);
}

}  // namespace neon::audio
