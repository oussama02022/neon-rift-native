#include "SfxSynth.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <initializer_list>

#include "game/Game.h"

namespace neon::audio {
namespace synth {

constexpr float kPi = 3.14159265358979f;

void Biquad::setFrequency(float hz) {
    const float f0 = std::max(1.0f, std::min(hz, sr_ * 0.5f * 0.999f));
    const float w0 = 2 * kPi * f0 / sr_, c = std::cos(w0), s = std::sin(w0);
    float b0, b1, b2, alpha;
    if (type_ == Filt::Bandpass) {
        alpha = s / (2 * q_);
        b0 = alpha; b1 = 0; b2 = -alpha;
    } else {
        alpha = s / (2 * std::pow(10.0f, q_ / 20));  // lowpass / highpass: Q is in dB
        if (type_ == Filt::Lowpass) { b0 = (1 - c) / 2; b1 = 1 - c; b2 = (1 - c) / 2; }
        else { b0 = (1 + c) / 2; b1 = -(1 + c); b2 = (1 + c) / 2; }
    }
    const float a0 = 1 + alpha;
    b0_ = b0 / a0; b1_ = b1 / a0; b2_ = b2 / a0;
    a1_ = -2 * c / a0; a2_ = (1 - alpha) / a0;
}

float hash01(const std::string& str) {
    std::uint32_t h = 2166136261u;
    for (unsigned char ch : str) { h ^= ch; h *= 16777619u; }
    return (float)(h % 1000u) / 1000.0f;
}

}  // namespace synth

namespace {
using synth::Biquad;
using synth::Filt;
using synth::Wave;

constexpr int kSR = 22050;  // _SR
constexpr float kPi = 3.14159265358979f;

// Note table of audio.js (_NT)
constexpr float A3 = 220, E4 = 329.63f, A4 = 440, C5 = 523.25f, D5 = 587.33f, E5 = 659.25f, G5 = 783.99f, A5 = 880, C6 = 1046.5f,
                D6 = 1174.66f, E6 = 1318.51f, G6 = 1567.98f, A6 = 1760, C7 = 2093;

float polyblep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1; }
    if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
    return 0;
}
inline float frac(float x) { return x - std::floor(x); }

struct Tone {  // _T({f, to, dur, type, vol, at, atk, lp, lpTo})
    float f_, to_ = 0, dur_ = 0.1f, vol_ = 0.1f, at_ = 0, atk_ = 0.004f, lp_ = 0, lpTo_ = 0;
    Wave type_ = Wave::Sine;
    explicit Tone(float f) : f_(f) {}
    Tone& to(float v) { to_ = v; return *this; }
    Tone& dur(float v) { dur_ = v; return *this; }
    Tone& vol(float v) { vol_ = v; return *this; }
    Tone& at(float v) { at_ = v; return *this; }
    Tone& atk(float v) { atk_ = v; return *this; }
    Tone& lp(float v) { lp_ = v; return *this; }
    Tone& lpTo(float v) { lpTo_ = v; return *this; }
    Tone& sq() { type_ = Wave::Square; return *this; }
    Tone& saw() { type_ = Wave::Saw; return *this; }
    Tone& tri() { type_ = Wave::Triangle; return *this; }
};

struct Noise {  // _N({dur, vol, type, f, to, q, at, atk})
    float dur_, vol_; Filt type_; float f_, to_ = 0, q_ = 0.7f, at_ = 0, atk_ = 0.004f;
    Noise(float dur, float vol, Filt type, float f) : dur_(dur), vol_(vol), type_(type), f_(f) {}
    Noise& to(float v) { to_ = v; return *this; }
    Noise& q(float v) { q_ = v; return *this; }
    Noise& at(float v) { at_ = v; return *this; }
    Noise& atk(float v) { atk_ = v; return *this; }
};

class Synth {
public:
    Synth(float seconds, std::uint32_t seed) : buf((size_t)std::ceil(kSR * seconds), 0.0f), s_(seed ? seed : 1u) {}
    std::vector<float> buf;

    float rnd() { s_ ^= s_ << 13; s_ ^= s_ >> 17; s_ ^= s_ << 5; return (s_ & 0xFFFFFF) / 16777216.0f; }
    float rv(float x) { return 1 + (rnd() * 2 - 1) * x; }  // _rv

    // _env: 0.0001 -> linear to peak over `atk` -> exponential back to 0.0001 at `dur`
    static float envelope(float tt, float atk, float peak, float dur) {
        if (tt < atk) return 0.0001f + (peak - 0.0001f) * (tt / atk);
        const float u = dur > atk ? std::min(tt, dur) - atk : 0.0f;
        const float span = dur > atk ? dur - atk : 1.0f;
        return peak * std::pow(0.0001f / peak, u / span);
    }

    void T(const Tone& o) {
        const int s0 = (int)std::lround((o.at_ + 0.005f) * kSR);
        const float dur = o.dur_, peak = std::max(0.0002f, o.vol_), atk = std::min(o.atk_, dur);
        const int n = (int)std::ceil((dur + 0.03f) * kSR);
        Biquad lp(Filt::Lowpass, 1.0f, kSR);  // a BiquadFilterNode with the default Q (1 dB)
        const bool hasLp = o.lp_ > 0;
        if (hasLp) lp.setFrequency(o.lp_);
        float ph = 0;
        for (int k = 0; k < n; k++) {
            const int idx = s0 + k;
            if (idx >= (int)buf.size()) break;
            const float tt = (float)k / kSR, u = dur > 0 ? std::min(tt, dur) / dur : 1.0f;
            const float f = o.to_ > 0 ? o.f_ * std::pow(std::max(20.0f, o.to_) / o.f_, u) : o.f_;
            const float dt = std::min(0.5f, f / kSR);
            float v;
            switch (o.type_) {
                case Wave::Sine: v = std::sin(2 * kPi * ph); break;
                case Wave::Square: v = (ph < 0.5f ? 1.0f : -1.0f) + polyblep(ph, dt) - polyblep(frac(ph + 0.5f), dt); break;
                case Wave::Saw: { const float p = frac(ph + 0.5f); v = 2 * p - 1 - polyblep(p, dt); break; }
                default: v = ph < 0.25f ? 4 * ph : (ph < 0.75f ? 2 - 4 * ph : 4 * ph - 4); break;
            }
            ph = frac(ph + dt);
            if (hasLp) {
                if (o.lpTo_ > 0 && (k & 7) == 0) lp.setFrequency(o.lp_ * std::pow(std::max(40.0f, o.lpTo_) / o.lp_, u));
                v = lp.process(v);
            }
            buf[idx] += v * envelope(tt, atk, peak, dur);
        }
    }

    void N(const Noise& o) {
        const float dur = std::min(o.dur_, 1.9f), peak = std::max(0.0002f, o.vol_), atk = std::min(o.atk_, dur);
        const int s0 = (int)std::lround((o.at_ + 0.005f) * kSR);
        const int n = (int)std::ceil((dur + 0.03f) * kSR);
        Biquad bf(o.type_, o.q_, kSR);
        bf.setFrequency(o.f_);
        for (int k = 0; k < n; k++) {
            const int idx = s0 + k;
            if (idx >= (int)buf.size()) break;
            const float tt = (float)k / kSR, u = dur > 0 ? std::min(tt, dur) / dur : 1.0f;
            if (o.to_ > 0 && (k & 7) == 0) bf.setFrequency(o.f_ * std::pow(std::max(30.0f, o.to_) / o.f_, u));
            const float v = bf.process(rnd() * 2 - 1);
            buf[idx] += v * envelope(tt, atk, peak, dur);
        }
    }

    void arp(std::initializer_list<float> notes, float step, float dur = 0.16f, float vol = 0.15f, Wave type = Wave::Sine) {
        int i = 0;
        for (float f : notes) { Tone t(f); t.dur(dur).vol(vol).at(i++ * step); t.type_ = type; T(t); }
    }

private:
    std::uint32_t s_;
};

// ---- enemy death signatures (_DIE) ----
struct Die { const char* id; float f, to; const char* t; float d, n; const char* nt; float lp, nv, v; bool sub, pop2; float ring; };
constexpr Die kDie[] = {
    {"chaser", 520, 85, "sawtooth", .15f, 1400, "bandpass", 0, 0, 0, false, false, 0},
    {"speeder", 950, 220, "square", .10f, 3200, "highpass", 0, .07f, 0, false, false, 0},
    {"swarm", 1350, 650, "triangle", .05f, 0, nullptr, 0, 0, .08f, false, false, 0},
    {"shooter", 700, 120, "square", .16f, 2200, "bandpass", 2500, 0, 0, false, false, 0},
    {"tank", 150, 40, "sawtooth", .30f, 700, "lowpass", 0, .15f, .16f, true, false, 0},
    {"bomber", 260, 50, "sawtooth", .22f, 1800, "lowpass", 0, .17f, 0, false, false, 0},
    {"splitter", 640, 260, "triangle", .08f, 0, nullptr, 0, 0, 0, false, true, 0},
    {"sniper", 2200, 620, "sine", .20f, 5200, "highpass", 0, .05f, 0, false, false, 0},
    {"orbiter", 1100, 200, "triangle", .22f, 0, nullptr, 0, 0, 0, false, false, 0},
    {"healer", 880, 440, "sine", .26f, 0, nullptr, 0, 0, .13f, false, false, 0},
    {"ghost", 0, 0, nullptr, .32f, 900, "bandpass", 0, .11f, 0, false, false, 0},
    {"elite", 300, 60, "sawtooth", .30f, 2500, "bandpass", 0, 0, 0, false, false, 1800},
    {"dasher", 1500, 300, "sawtooth", .12f, 3500, "highpass", 0, 0, 0, false, false, 0},
    {"berserker", 190, 55, "square", .26f, 1200, "bandpass", 0, .13f, 0, false, false, 0},
    {"minelayer", 210, 100, "square", .18f, 600, "lowpass", 0, .14f, 0, false, false, 0},
    {"vortex", 1400, 100, "sine", .32f, 800, "bandpass", 0, 0, 0, false, false, 0},
    {"lancer", 1800, 400, "sawtooth", .12f, 0, nullptr, 5000, 0, 0, false, false, 0},
    {"hive", 240, 140, "sawtooth", .22f, 1600, "bandpass", 0, .1f, 0, false, false, 0},
};

Wave waveOf(const char* s) {
    if (!s) return Wave::Saw;
    if (!std::strcmp(s, "sine")) return Wave::Sine;
    if (!std::strcmp(s, "square")) return Wave::Square;
    if (!std::strcmp(s, "triangle")) return Wave::Triangle;
    return Wave::Saw;
}
Filt filtOf(const char* s) {
    if (!s || !std::strcmp(s, "bandpass")) return Filt::Bandpass;
    if (!std::strcmp(s, "lowpass")) return Filt::Lowpass;
    return Filt::Highpass;
}

void dieSound(Synth& s, const std::string& who) {
    Die p{};
    bool known = false;
    for (const Die& d : kDie) if (who == d.id) { p = d; known = true; break; }
    if (!known) {  // unknown type: a fixed signature derived from its name
        const float h = synth::hash01(who.empty() ? "x" : who);
        static const char* waves[3] = {"sawtooth", "square", "triangle"};
        p = Die{"", 300 + h * 900, 70 + h * 120, waves[(int)std::floor(h * 3) % 3], .14f + h * .1f, 800 + h * 2500, "bandpass", 0, 0, 0, false, false, 0};
    }
    const float v = s.rv(0.08f);
    if (p.f > 0) { Tone t(p.f * v); t.to(p.to).dur(p.d).vol(p.v ? p.v : .12f).lp(p.lp ? p.lp : 2400); t.type_ = waveOf(p.t); s.T(t); }
    if (p.n > 0) s.N(Noise(p.d * .9f, p.nv ? p.nv : .1f, filtOf(p.nt), p.n * v).q(.8f));
    if (p.sub) s.T(Tone(95).to(40).dur(.2f).vol(.14f));
    if (p.pop2) s.T(Tone(p.f * 1.35f * v).to(p.to).dur(.08f).vol(.1f).at(.07f));
    if (p.ring > 0) s.T(Tone(p.ring * v).dur(.22f).vol(.05f));
}

float lengthOf(Sfx id) {  // _LEN, default 0.8 s
    switch (id) {
        case Sfx::BossSpawn: return 1.6f;  case Sfx::BossDie: return 1.7f;   case Sfx::NukeFire: return 1.6f;
        case Sfx::Gameover: return 1.3f;   case Sfx::LevelWin: return 1.5f;  case Sfx::LevelLose: return 1.1f;
        case Sfx::BossPhase: return .8f;   case Sfx::BiomeRift: return 1.0f; case Sfx::BiomeVolcanic: return 1.1f;
        case Sfx::RiftCharge: return 2.7f; case Sfx::RiftBurst: return 1.7f;
        case Sfx::BiomeFrozen: return .9f; case Sfx::BiomeVoid: return 1.4f; case Sfx::MeteorAlert: return 1.0f;
        case Sfx::Explode: return .6f;     case Sfx::SkinPulse: return .55f; case Sfx::MeteorFall: return .6f;
        case Sfx::FullHeal: return .7f;    case Sfx::Nuke: return .55f;      case Sfx::WeaponOut: return .4f;
        case Sfx::EnemyDie: return .45f;   case Sfx::Achievement: return .7f; case Sfx::StreakMilestone: return .6f;
        case Sfx::WeaponRift: return .55f; case Sfx::ExtraEvent: return .6f;
        default: return .8f;
    }
}

float bossKey(const std::string& who) { return std::pow(2.0f, (std::floor(synth::hash01(who.empty() ? "b" : who) * 9) - 4) / 12.0f); }

// _S[name](who). Returns false when the original has no definition.
bool define(Sfx id, const std::string& who, Synth& s) {
    auto T = [&](Tone t) { s.T(t); };
    auto N = [&](Noise n) { s.N(n); };
    const Filt LP = Filt::Lowpass, HP = Filt::Highpass, BP = Filt::Bandpass;
    switch (id) {
        // ---- interface ----
        case Sfx::Click: { const float v = s.rv(.03f); T(Tone(1250 * v).to(900 * v).dur(.045f).tri().vol(.13f).lp(5000)); break; }
        case Sfx::MenuHover: T(Tone(E6).dur(.03f).vol(.04f)); break;
        case Sfx::MenuOpen: T(Tone(E5).dur(.09f).vol(.13f)); T(Tone(A5).at(.06f).dur(.14f).vol(.13f)); break;
        case Sfx::MenuClose: T(Tone(A5).dur(.08f).vol(.12f)); T(Tone(E5).at(.055f).dur(.13f).vol(.12f)); break;
        case Sfx::Error: T(Tone(220).dur(.14f).sq().vol(.11f).lp(900)); T(Tone(165).at(.1f).dur(.2f).sq().vol(.11f).lp(800)); break;
        case Sfx::Unlock: s.arp({A5, C6, E6}, .065f, .16f, .14f, Wave::Triangle); break;
        case Sfx::Coin: { const float v = s.rv(.02f); T(Tone(G6 * v).dur(.1f).vol(.12f)); T(Tone(C7 * v).at(.05f).dur(.18f).vol(.12f)); break; }
        case Sfx::Achievement: s.arp({A5, C6, E6, A6}, .09f, .24f, .15f); break;
        case Sfx::StreakMilestone: s.arp({C6, E6, G6, C7}, .085f, .22f, .15f); break;
        // ---- player fire ----
        case Sfx::Shoot: { const float v = s.rv(.07f); T(Tone(1250 * v).to(300 * v).dur(.08f).sq().vol(.085f).lp(3800)); N(Noise(.02f, .05f, HP, 3500)); break; }
        case Sfx::ShootBig: { const float v = s.rv(.05f); T(Tone(900 * v).to(200 * v).dur(.12f).saw().vol(.1f).lp(3000)); T(Tone(150).to(65).dur(.11f).vol(.14f)); break; }
        // ---- the 12 weapons ----
        case Sfx::WeaponShotgun: { const float v = s.rv(.05f); N(Noise(.18f, .2f, LP, 3200).to(350)); T(Tone(160 * v).to(45).dur(.15f).vol(.26f)); break; }
        case Sfx::WeaponSmg: { const float v = s.rv(.08f); T(Tone(1500 * v).to(650 * v).dur(.04f).sq().vol(.07f).lp(4200)); N(Noise(.025f, .07f, BP, 2600).q(.9f)); break; }
        case Sfx::WeaponFlame: N(Noise(.15f, .16f, BP, 900).to(520).q(.6f).atk(.03f)); T(Tone(90 * s.rv(.1f)).dur(.12f).saw().vol(.07f).lp(300)); break;
        case Sfx::WeaponRailgun: T(Tone(3200).to(180).dur(.25f).saw().vol(.12f).lp(6000).lpTo(300)); T(Tone(130).to(38).dur(.28f).vol(.26f)); break;
        case Sfx::WeaponCryo: { const float v = s.rv(.03f); T(Tone(2400 * v).to(1500 * v).dur(.12f).vol(.12f)); T(Tone(3600 * v).at(.04f).dur(.1f).vol(.06f)); break; }
        case Sfx::WeaponRocket: N(Noise(.3f, .21f, BP, 380).to(1700).q(.7f).atk(.05f)); T(Tone(190).to(85).dur(.25f).saw().vol(.18f).lp(500)); break;
        case Sfx::WeaponDisc: { const float v = s.rv(.04f); T(Tone(720 * v).to(1200 * v).dur(.1f).tri().vol(.12f)); T(Tone(1200 * v).to(760 * v).at(.08f).dur(.11f).tri().vol(.1f)); break; }
        case Sfx::WeaponChain: { const float v = s.rv(.06f);
            T(Tone(1200 * v).to(2400 * v).dur(.05f).saw().vol(.11f).lp(5000));
            T(Tone(1700 * v).to(3200 * v).at(.035f).dur(.05f).saw().vol(.09f).lp(5000));
            T(Tone(2100 * v).to(900 * v).at(.07f).dur(.07f).saw().vol(.08f).lp(5000)); break; }
        case Sfx::WeaponSwarm: for (int i = 0; i < 3; i++) T(Tone(900 + s.rnd() * 500).dur(.035f).sq().vol(.05f).at(i * .03f).lp(3500)); break;
        case Sfx::WeaponGrenade: { const float v = s.rv(.05f); T(Tone(300 * v).to(110 * v).dur(.11f).vol(.2f)); N(Noise(.06f, .12f, LP, 900)); break; }
        case Sfx::WeaponSniper: N(Noise(.08f, .2f, HP, 1400)); T(Tone(240).to(55).dur(.28f).vol(.26f)); break;
        case Sfx::WeaponRift: T(Tone(200).to(1300).dur(.28f).vol(.14f)); T(Tone(1300).to(120).at(.18f).dur(.25f).tri().vol(.1f)); break;
        // ---- weapon proc effects ----
        case Sfx::ProcBurn: N(Noise(.2f, .1f, BP, 1400).to(700).q(.7f).atk(.03f)); T(Tone(180).to(90).dur(.15f).saw().vol(.05f).lp(400)); break;
        case Sfx::ProcSlow: T(Tone(2600).to(900).dur(.22f).vol(.1f)); T(Tone(3800).to(1800).at(.05f).dur(.14f).vol(.05f)); break;
        case Sfx::ProcPull: T(Tone(120).to(420).dur(.3f).vol(.14f)); T(Tone(900).to(200).dur(.28f).tri().vol(.07f)); break;
        case Sfx::ProcStun: T(Tone(1800).to(500).dur(.12f).sq().vol(.08f).lp(3000)); N(Noise(.06f, .08f, HP, 3000)); break;
        case Sfx::ProcArc: T(Tone(1500).to(3800).dur(.07f).saw().vol(.09f).lp(6000)); T(Tone(2200).to(900).at(.05f).dur(.07f).saw().vol(.07f).lp(6000)); break;
        case Sfx::ProcBleed: T(Tone(260).to(120).dur(.12f).vol(.1f)); N(Noise(.05f, .06f, LP, 1200)); break;
        case Sfx::ProcPoison: T(Tone(500).to(300).dur(.16f).tri().vol(.09f)); T(Tone(700).to(420).at(.06f).dur(.14f).tri().vol(.06f)); break;
        case Sfx::ProcKnock: T(Tone(200).to(70).dur(.1f).vol(.14f)); break;
        // ---- combat ----
        case Sfx::Hit: { const float v = s.rv(.1f); N(Noise(.045f, .13f, BP, 1900 * v).q(.9f)); T(Tone(320 * v).to(150).dur(.05f).tri().vol(.1f)); break; }
        case Sfx::Crit: { const float v = s.rv(.03f); T(Tone(1850 * v).dur(.15f).vol(.14f)); T(Tone(2780 * v).dur(.1f).vol(.08f)); break; }
        case Sfx::BossHit: { const float v = s.rv(.05f); T(Tone(170 * v).to(85).dur(.1f).sq().vol(.14f).lp(900)); N(Noise(.08f, .13f, LP, 1400)); break; }
        case Sfx::EnemyDie: dieSound(s, who); break;
        case Sfx::Explode: { const float v = s.rv(.06f); N(Noise(.5f, .3f, LP, 3200).to(110)); T(Tone(140 * v).to(32).dur(.45f).vol(.3f)); break; }
        case Sfx::PlayerHurt: T(Tone(240).to(105).dur(.2f).saw().vol(.15f).lp(1100)); N(Noise(.14f, .18f, LP, 1800).to(300)); T(Tone(85).to(40).dur(.18f).vol(.2f)); break;
        case Sfx::EnemyShoot: { const float v = s.rv(.06f); T(Tone(520 * v).to(240 * v).dur(.09f).sq().vol(.05f).lp(1800)); break; }
        case Sfx::BossShoot: { const float v = s.rv(.05f); T(Tone(330 * v).to(120 * v).dur(.15f).saw().vol(.08f).lp(1500)); T(Tone(90).to(50).dur(.13f).vol(.11f)); break; }
        case Sfx::Lifesteal: T(Tone(E5).to(A5).dur(.12f).vol(.12f)); T(Tone(A5).at(.06f).dur(.1f).vol(.09f)); break;
        case Sfx::MoveHum: N(Noise(.34f, .035f, LP, 520).to(380).atk(.08f)); T(Tone(92).to(78).dur(.3f).tri().vol(.035f)); break;  // owner: very soft engine hum
        case Sfx::Synergy: {  // docs/SYNERGY_PLAN.md: a short bright two-note chime; each reaction (variant 1..6) sits a step higher
            const float f = 740.0f * std::pow(1.0595f, 2.0f * (float)(who.empty() ? 0 : (who[0] - '1') % 6));
            T(Tone(f).dur(.09f).tri().vol(.07f)); T(Tone(f * 1.5f).at(.06f).dur(.14f).tri().vol(.06f)); N(Noise(.05f, .03f, BP, 4500).q(1.2f)); break;
        }
        case Sfx::Heartbeat: T(Tone(70).to(45).dur(.14f).vol(.2f).lp(180)); T(Tone(62).to(42).at(.2f).dur(.16f).vol(.15f).lp(180)); break;  // owner: lub-dub
        // owner: enemy voices, all synthesized: the tank's cannon, the sniper's rail, dasher wind-up, heavy steps, swarm hum
        case Sfx::TankAim: T(Tone(110).to(260).dur(.42f).saw().vol(.05f).lp(700).lpTo(1500)); T(Tone(60).to(90).dur(.4f).tri().vol(.06f)); break;
        case Sfx::TankFire: { const float v = s.rv(.04f); T(Tone(150 * v).to(38).dur(.34f).vol(.3f).lp(380)); N(Noise(.3f, .28f, LP, 2400).to(120)); T(Tone(520 * v).to(90).dur(.1f).sq().vol(.06f).lp(1200)); break; }
        case Sfx::EnemySnipe: { const float v = s.rv(.04f); T(Tone(2300 * v).to(380).dur(.16f).saw().vol(.07f).lp(3200)); N(Noise(.06f, .1f, BP, 3000).q(1.1f)); break; }
        case Sfx::EnemyDashWind: N(Noise(.26f, .1f, BP, 300).to(2600).q(.9f).atk(.05f)); T(Tone(180).to(620).dur(.22f).saw().vol(.045f).lp(1400)); break;
        case Sfx::EnemyStomp: { const float v = s.rv(.06f); T(Tone(78 * v).to(42).dur(.15f).vol(.1f).lp(220)); N(Noise(.07f, .05f, LP, 500)); break; }
        case Sfx::EnemyBuzz: { const float v = s.rv(.05f); T(Tone(210 * v).to(190 * v).dur(.3f).saw().vol(.022f).lp(900)); T(Tone(212 * v).at(.01f).dur(.28f).sq().vol(.012f).lp(700)); break; }
        case Sfx::EnemySpawn: T(Tone(900).to(260).dur(.12f).tri().vol(.035f)); N(Noise(.1f, .03f, BP, 1500).to(700).q(.9f)); break;  // owner: enemy warp-in blip
        case Sfx::BossRumble: T(Tone(62).to(48).dur(.42f).vol(.12f).lp(200)); T(Tone(41).dur(.3f).at(.02f).tri().vol(.1f)); break;  // owner: boss presence, low pulse
        case Sfx::Dash: N(Noise(.15f, .12f, BP, 600).to(3200).q(.9f).atk(.02f)); T(Tone(1100).to(450).dur(.12f).vol(.07f)); break;
        case Sfx::DashReady: T(Tone(880).dur(.16f).vol(.14f)); T(Tone(1318.5f).at(.075f).dur(.16f).vol(.14f)); break;  // dash.js _dashReadyFeedback
        case Sfx::Power: s.arp({E5, A5, E6}, .06f, .15f, .15f, Wave::Triangle); break;
        // ---- skin abilities ----
        case Sfx::SkinShield: T(Tone(500).to(900).dur(.16f).vol(.14f)); T(Tone(E6).at(.08f).dur(.14f).tri().vol(.1f)); break;
        case Sfx::SkinBlock: T(Tone(900).to(600).dur(.07f).sq().vol(.1f).lp(3500)); N(Noise(.05f, .1f, BP, 2600).q(1.2f)); T(Tone(2400).dur(.12f).vol(.05f)); break;
        case Sfx::SkinPhase: N(Noise(.2f, .1f, BP, 500).to(3200).q(.8f).atk(.03f)); T(Tone(2000).to(400).dur(.18f).tri().vol(.07f)); break;
        case Sfx::SkinPulse: case Sfx::Nuke: T(Tone(320).to(55).dur(.45f).vol(.28f)); N(Noise(.4f, .18f, LP, 3500).to(150)); break;
        // ---- extras and events (a different tone per kind) ----
        case Sfx::ExtraPickup: {
            const float h = synth::hash01(who.empty() ? "p" : who), base = E5 * std::pow(2.0f, std::floor(h * 6) / 12);
            T(Tone(base).dur(.1f).tri().vol(.14f)); T(Tone(base * 1.5f).at(.07f).dur(.16f).tri().vol(.14f)); break; }
        case Sfx::ExtraEvent: {
            const float h = synth::hash01(who.empty() ? "e" : who);
            T(Tone(180 + h * 160).to(440 + h * 400).dur(.3f).saw().vol(.12f).lp(1800)); T(Tone(70).to(45).at(.25f).dur(.25f).vol(.2f)); break; }
        // ---- weapon handling ----
        case Sfx::WeaponSwap: T(Tone(D5).dur(.06f).tri().vol(.15f)); T(Tone(A5).at(.05f).dur(.07f).tri().vol(.15f)); break;
        case Sfx::WeaponOut: T(Tone(600).to(150).dur(.3f).saw().vol(.13f).lp(1800).lpTo(200)); break;
        case Sfx::WeaponCharge: T(Tone(1400).to(1800).dur(.09f).vol(.12f)); break;
        case Sfx::WeaponEquip: s.arp({D5, G5, D6}, .07f, .12f, .15f, Wave::Triangle); break;
        case Sfx::WeaponDiscard: T(Tone(500).to(190).dur(.16f).sq().vol(.11f).lp(1500)); break;
        // ---- healing ----
        case Sfx::Heal: s.arp({A5, C6, E6}, .075f, .18f, .14f); break;
        case Sfx::FullHeal: s.arp({A4, E5, A5, C6, E6}, .07f, .22f, .14f); break;
        // ---- bosses (_duck calls are handled by the mixer) ----
        case Sfx::BossSpawn: { const float k = bossKey(who);
            T(Tone(55 * k).to(110 * k).dur(1.2f).saw().vol(.18f).lp(200).lpTo(1400).atk(.2f));
            T(Tone(41 * k).to(36).dur(1.3f).vol(.3f).atk(.1f));
            N(Noise(1.1f, .14f, LP, 150).to(900).atk(.35f)); break; }
        case Sfx::BossPhase: T(Tone(220).to(880).dur(.38f).saw().vol(.14f).lp(1200).lpTo(4000)); T(Tone(70).to(40).at(.36f).dur(.33f).vol(.28f)); break;
        case Sfx::BossDie: { const float k = bossKey(who);
            N(Noise(1.4f, .34f, LP, 3500).to(70));
            T(Tone(120 * k).to(26).dur(1.3f).vol(.36f));
            T(Tone(400 * k).to(40).dur(1.0f).saw().vol(.13f).lp(1500).lpTo(100)); break; }
        // ---- progress ----
        case Sfx::Xp: { const float f = E6; T(Tone(f).to(f * 1.12f).dur(.05f).vol(.075f).lp(6000)); break; }  // pitch chain is the mixer's job
        case Sfx::Level: s.arp({A5, C6, E6, A6}, .06f, .15f, .16f); break;
        case Sfx::WaveComplete: s.arp({A5, C6, E6}, .11f, .22f, .16f); break;
        case Sfx::LevelWin: s.arp({A5, C6, E6, A6}, .12f, .3f, .16f); T(Tone(A5).at(.5f).dur(.8f).vol(.09f)); T(Tone(E6).at(.5f).dur(.8f).vol(.08f)); break;
        case Sfx::LevelLose: T(Tone(440).to(140).dur(.7f).tri().vol(.17f).lp(1500).lpTo(300)); T(Tone(330).to(100).at(.3f).dur(.6f).tri().vol(.14f).lp(1200).lpTo(250)); break;
        case Sfx::Gameover: T(Tone(440).to(60).dur(1.1f).saw().vol(.18f).lp(2000).lpTo(150)); T(Tone(110).to(32).at(.1f).dur(1.1f).vol(.26f)); break;
        // ---- nuke ----
        case Sfx::NukeReady: s.arp({A5, E6}, .08f, .2f, .16f); break;
        case Sfx::NukeFire:
            T(Tone(90).to(22).dur(1.3f).vol(.42f)); N(Noise(1.4f, .34f, LP, 5000).to(80));
            T(Tone(1800).to(120).at(.2f).dur(.8f).saw().vol(.13f).lp(3000).lpTo(150)); break;
        // ---- companions ----
        case Sfx::CompanionHit: {
            const float h = synth::hash01(who.empty() ? "c" : who), v = .8f + h * .7f;
            Tone t(1300 * v); t.to(600 * v).dur(.07f).vol(.09f).lp(4500);
            t.type_ = ((int)std::floor(h * 3) % 3 == 0) ? Wave::Triangle : (((int)std::floor(h * 3) % 3 == 1) ? Wave::Square : Wave::Sine);
            T(t); N(Noise(.05f, .09f, BP, 1500 * v).q(.9f)); break; }
        case Sfx::CompanionDown: {
            const float h = synth::hash01(who.empty() ? "c" : who), v = .85f + h * .4f;
            T(Tone(A5 * v).to(A4 * v).dur(.33f).tri().vol(.13f).lp(2500)); T(Tone(E5 * v).to(E4 * v).at(.1f).dur(.33f).tri().vol(.1f).lp(2500)); break; }
        // ---- biomes ----
        case Sfx::BiomeRift: T(Tone(E5).dur(.8f).vol(.08f).atk(.2f)); T(Tone(A5).dur(.8f).vol(.07f).atk(.25f)); break;
        case Sfx::BiomeVolcanic: N(Noise(.9f, .15f, LP, 220).to(120).atk(.2f)); T(Tone(55).to(48).dur(.9f).vol(.2f).atk(.2f)); break;
        case Sfx::BiomeFrozen: { int i = 0; for (float f : {E6, G6, C7}) T(Tone(f).dur(.4f).vol(.06f).at(i++ * .11f)); break; }
        case Sfx::BiomeVoid: T(Tone(55).to(82).dur(1.2f).vol(.2f).atk(.5f)); T(Tone(110).to(164).dur(1.2f).saw().vol(.07f).atk(.55f).lp(500).lpTo(1500)); break;
        // ---- loading screen: the neon rift opens (charge, ~2.4 s) and bursts (flash into the menu) ----
        case Sfx::RiftCharge:
            T(Tone(55).to(120).dur(2.4f).vol(.2f).atk(.5f));                                      // low hum swelling
            T(Tone(110).to(240).dur(2.4f).saw().vol(.07f).atk(.6f).lp(300).lpTo(2400));            // rising saw
            T(Tone(330).to(1760).dur(2.2f).tri().vol(.05f).atk(.3f).lp(2000).lpTo(6000));          // riser shimmer
            N(Noise(2.4f, .09f, BP, 400).to(5000).q(.9f).atk(.5f));                                // wind opening
            for (int i = 0; i < 9; i++) T(Tone(1500 + 260 * (i % 5)).to(600).at(.35f + i * .22f).dur(.05f).vol(.05f + i * .004f).lp(5000)); // crackles
            break;
        case Sfx::RiftBurst:
            T(Tone(160).to(34).dur(.9f).vol(.34f).atk(.003f));                                     // boom
            N(Noise(.9f, .26f, LP, 6000).to(180));                                                 // crash
            T(Tone(220).to(1760).dur(.25f).saw().vol(.1f).lp(1500).lpTo(7000));                    // sweep up
            s.arp({A5, C6, E6, A6}, .07f, .5f, .13f, Wave::Triangle);                              // bright resolve
            T(Tone(A5).at(.3f).dur(1.1f).vol(.07f).atk(.05f)); T(Tone(E6).at(.3f).dur(1.1f).vol(.06f).atk(.05f));
            break;
        // ---- meteors ----
        case Sfx::MeteorWarn: T(Tone(880).to(620).dur(.22f).tri().vol(.07f).lp(3000)); T(Tone(880).at(.16f).dur(.2f).tri().vol(.06f).lp(3000)); break;
        case Sfx::MeteorFall: N(Noise(.5f, .07f, BP, 3200).to(500).q(.8f).atk(.05f)); break;
        case Sfx::MeteorAlert: T(Tone(196).to(98).dur(.9f).saw().vol(.13f).lp(700).lpTo(200)); T(Tone(55).to(40).dur(.9f).vol(.2f)); break;
        case Sfx::Default: T(Tone(900).to(700).dur(.04f).tri().vol(.08f).lp(4000)); break;
        default:  // companions/*.ogg ship as files (companionSfx.js); this blip only stands in if one is missing
            if (id >= Sfx::CompSkillPixie) { T(Tone(700).to(500).dur(.08f).tri().vol(.08f).lp(4000)); break; }
            return false;
    }
    return true;
}

// _trimBuf: cut the silent tail and fade the last 192 samples so there is no click.
void trim(std::vector<float>& d) {
    int e = (int)d.size() - 1;
    while (e > 0 && std::fabs(d[e]) < 0.0006f) e--;
    const int n = std::min((int)d.size(), e + 1 + (int)std::ceil(kSR * 0.012f));
    if (n >= (int)d.size() - 256) return;
    d.resize(n);
    const int f = std::min(n, 192);
    for (int i = 0; i < f; i++) d[n - 1 - i] *= (float)i / f;
}

constexpr const char* kEnemyNames[18] = {"chaser", "speeder", "swarm", "shooter", "tank", "bomber", "splitter", "berserker", "sniper",
                                         "orbiter", "healer", "ghost", "elite", "dasher", "minelayer", "vortex", "lancer", "hive"};
constexpr const char* kPickupNames[14] = {"overdrive", "shield", "magnet", "nova", "heal", "freeze", "bolt", "coins", "pierce",
                                          "lifesteal", "explosive", "homing", "regen", "xpmult"};
static_assert(kPickupKinds == 14, "kPickupNames must follow PickupKind");
static_assert(HIVE == 17 && BERSERKER == 7, "kEnemyNames must follow EnemyType");
}  // namespace

bool synthSfx(Sfx id, const std::string& who, Sample& out) {
    Synth s(lengthOf(id), 2166136261u ^ ((unsigned)id * 16777619u) ^ (unsigned)(synth::hash01(who) * 1000003));
    if (!define(id, who, s)) { out = Sample{}; return false; }
    trim(s.buf);
    out.data = std::move(s.buf);
    out.channels = 1;
    out.sampleRate = kSR;
    return true;
}

int synthMissingSfx(Mixer& mixer) {
    int added = 0;
    auto put = [&](Sfx id, int variant, const std::string& who) {
        if (mixer.hasSample(id, variant)) return;
        auto s = std::make_shared<Sample>();
        if (!synthSfx(id, who, *s)) return;
        mixer.setSample(id, variant, std::move(s));
        added++;
    };
    for (int i = 0; i < (int)Sfx::Count; i++) put((Sfx)i, -1, "");
    for (int t = 0; t < 18; t++) put(Sfx::EnemyDie, t, kEnemyNames[t]);
    for (int k = 0; k < kPickupKinds; k++) put(Sfx::ExtraPickup, k, kPickupNames[k]);
    const char* const events[] = {"frenzy", "gold", "supply", "ambush", "meteor", "hunt"};  // extras.js sfx('extra_event', id)
    for (int i = 0; i < 6; i++) put(Sfx::ExtraEvent, i, events[i]);
    for (int i = 1; i <= 6; i++) put(Sfx::Synergy, i, std::string(1, (char)('0' + i)));  // one chime per reaction
    return added;
}

}  // namespace neon::audio
