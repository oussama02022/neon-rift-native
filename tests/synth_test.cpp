// Part E3c host tests: the offline renderer of the original's procedural sound effects (audio/SfxSynth.*).
// Build + run: see tests/run.sh (synth_test).
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "audio/AudioBridge.h"
#include "audio/Mixer.h"
#include "audio/OggDecoder.h"
#include "audio/SfxSynth.h"

using namespace neon;
using namespace neon::audio;

static int failures = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s (line %d)\n", msg, __LINE__); failures++; } } while (0)

static double goertzel(const std::vector<float>& d, double hz, int sr) {  // energy of one frequency
    const double w = 2 * 3.14159265358979 * hz / sr, c = 2 * std::cos(w);
    double s0 = 0, s1 = 0, s2 = 0;
    for (float x : d) { s0 = x + c * s1 - s2; s2 = s1; s1 = s0; }
    return (s1 * s1 + s2 * s2 - c * s1 * s2) / d.size();
}
static void stats(const std::vector<float>& d, double& peak, double& rms) {
    peak = 0; double e = 0;
    for (float x : d) { peak = std::fmax(peak, std::fabs(x)); e += (double)x * x; }
    rms = std::sqrt(e / std::max<size_t>(1, d.size()));
}

int main() {
    // ---- every sound of the table is defined, finite and in a sane range ----
    for (int i = 0; i < (int)Sfx::Count; i++) {
        Sample s;
        const bool ok = synthSfx((Sfx)i, "", s);
        CHECK(ok, kSfxCfg[i].name);
        if (!ok) continue;
        double pk, rms; stats(s.data, pk, rms);
        bool finite = true; for (float x : s.data) if (!std::isfinite(x)) finite = false;
        const double dur = s.data.size() / (double)s.sampleRate;
        CHECK(finite, "finite samples");
        CHECK(pk > 0.02 && pk < 1.0, "peak in range");
        CHECK(dur > 0.02 && dur < 3.0, "duration in range");  // rift_charge (loading screen) is ~2.7 s
        CHECK(s.channels == 1 && s.sampleRate == 22050, "mono 22050 Hz like the original");
    }

    // ---- deterministic: same name => same samples; different names differ ----
    {
        Sample a, b, c;
        synthSfx(Sfx::WeaponSwarm, "", a); synthSfx(Sfx::WeaponSwarm, "", b); synthSfx(Sfx::Shoot, "", c);
        CHECK(a.data == b.data, "repeatable render");
        CHECK(a.data != c.data, "different sounds differ");
    }

    // ---- oscillator and envelope: menu_hover is a 30 ms sine at E6 (1318.51 Hz) ----
    {
        Sample s; synthSfx(Sfx::MenuHover, "", s);
        const double on = goertzel(s.data, 1318.51, 22050), off1 = goertzel(s.data, 800, 22050), off2 = goertzel(s.data, 2400, 22050);
        CHECK(on > 20 * off1 && on > 20 * off2, "pure tone at the requested frequency");
        double pk, rms; stats(s.data, pk, rms);
        CHECK(pk > 0.03 && pk < 0.045, "peak follows the 0.04 volume");
        CHECK(std::fabs(s.data.back()) < 1e-3f, "fades to silence (no click)");
    }

    // ---- BiquadFilterNode formulas: lowpass/highpass/bandpass attenuate where they should ----
    {
        auto gain = [](synth::Filt t, float q, float fc, float probe) {
            synth::Biquad bq(t, q, 22050); bq.setFrequency(fc);
            std::vector<float> out; const int n = 8192;
            for (int k = 0; k < n; k++) out.push_back(bq.process(std::sin(2 * 3.14159265f * probe * k / 22050)));
            out.erase(out.begin(), out.begin() + 2048);  // settle
            return std::sqrt(goertzel(out, probe, 22050) / (out.size() / 4.0));  // 1.0 = unity gain for a unit sine
        };
        CHECK(gain(synth::Filt::Lowpass, 0.7f, 500, 100) > 0.9 && gain(synth::Filt::Lowpass, 0.7f, 500, 4000) < 0.05, "lowpass");
        CHECK(gain(synth::Filt::Highpass, 0.7f, 3000, 8000) > 0.9 && gain(synth::Filt::Highpass, 0.7f, 3000, 300) < 0.05, "highpass");
        CHECK(gain(synth::Filt::Bandpass, 0.9f, 2600, 2600) > 0.9 && gain(synth::Filt::Bandpass, 0.9f, 2600, 200) < 0.2, "bandpass");
    }
    CHECK(std::fabs(synth::hash01("b") - synth::hash01("b")) == 0 && synth::hash01("chaser") != synth::hash01("tank"), "hash01");

    // ---- per-name variation (enemy_die, boss key) ----
    {
        Sample tank, speeder, unknown1, unknown2;
        synthSfx(Sfx::EnemyDie, "tank", tank); synthSfx(Sfx::EnemyDie, "speeder", speeder);
        synthSfx(Sfx::EnemyDie, "mystery_a", unknown1); synthSfx(Sfx::EnemyDie, "mystery_b", unknown2);
        CHECK(tank.data.size() > speeder.data.size(), "tank dies longer than speeder (d .30 vs .10)");
        CHECK(unknown1.data != unknown2.data && !unknown1.data.empty(), "unknown types get a signature derived from their name");
        Sample b1, b2; synthSfx(Sfx::BossDie, "boss_1", b1); synthSfx(Sfx::BossDie, "boss_2", b2);
        CHECK(b1.data != b2.data, "boss sounds are keyed by name");
    }

    // ---- fidelity: the effects shipped as files were rendered from the original generator; ours must match them ----
    {
        const char* names[] = {"click", "shoot", "hit", "enemy_die", "level", "player_hurt", "boss_spawn", "boss_die", "weapon_swap", "xp"};
        const Sfx ids[] = {Sfx::Click, Sfx::Shoot, Sfx::Hit, Sfx::EnemyDie, Sfx::Level, Sfx::PlayerHurt, Sfx::BossSpawn, Sfx::BossDie, Sfx::WeaponSwap, Sfx::Xp};
        int compared = 0;
        for (int i = 0; i < 10; i++) {
            std::ifstream f(std::string("app/src/main/assets/sfx/") + names[i] + ".ogg", std::ios::binary);
            if (!f) continue;
            std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            Sample ref, mine;
            if (!decodeOgg(bytes.data(), bytes.size(), ref)) continue;
            synthSfx(ids[i], "", mine);
            double p1, r1, p2, r2; stats(ref.data, p1, r1); stats(mine.data, p2, r2);
            const double d1 = ref.data.size() / (double)ref.sampleRate, d2 = mine.data.size() / 22050.0;
            CHECK(std::fabs(d1 - d2) < 0.06, "same duration as the original render");
            if (!(r2 > 0.75 * r1 && r2 < 1.25 * r1)) std::printf("  %s: rms file %.4f synth %.4f\n", names[i], r1, r2);
            CHECK(r2 > 0.75 * r1 && r2 < 1.25 * r1, "same loudness (RMS) as the original render");
            CHECK(p2 > 0.6 * p1 && p2 < 1.6 * p1, "same peak order of magnitude");
            compared++;
        }
        std::printf("fidelity: compared %d of 10 shipped effects with the generator\n", compared);
    }

    // ---- synthMissingSfx fills gaps only and gives per-type variants ----
    {
        Mixer m(48000, 1);
        auto own = std::make_shared<Sample>(); own->data.assign(500, 0.1f);
        m.setSample(Sfx::Click, -1, own);  // a shipped file: must be kept
        const int added = synthMissingSfx(m);
        // every sound but the shipped one, plus the per-type variants (18 enemies, 14 pickups, the extra wave events)
        CHECK(added >= ((int)Sfx::Count - 1) + 18 + 14, "all sounds except the one that already had a sample, plus the per-type variants");
        CHECK(m.hasSample(Sfx::WeaponRift) && m.hasSample(Sfx::EnemyDie, TANK) && m.hasSample(Sfx::ExtraPickup, PK_NOVA) && m.hasSample(Sfx::ExtraEvent, 0), "gaps filled");
        CHECK(synthMissingSfx(m) == 0, "second call adds nothing");
        CHECK(m.trigger(Sfx::WeaponRift, 1000) && m.trigger(Sfx::EnemyDie, 2000, SPEEDER) && m.trigger(Sfx::Gameover, 3000), "synthesized sounds play");
        CHECK(m.applyFallbacks() == 0, "nothing left for the stand-ins to fill");
    }

    // ---- end to end: every event the bridge can map to a sound is audible once the gaps are synthesized ----
    {
        Mixer m(48000, 3);
        synthMissingSfx(m);
        double t = 1000; int silent = 0, mapped = 0;
        for (int type = 0; type <= (int)EvType::Teleport; type++)
            for (int a : {0, 3, 10, (int)KIND_PRIMARY, (int)KIND_WEAPON + 5, (int)PK_NOVA, (int)PK_HEAL, (int)PK_SHIELD})
                for (int r : {6, 20}) {
                    Event e{(EvType)type, 0, 0, (float)r, 1, 1, 1, a};
                    Sfx s; int v;
                    if (!AudioBridge::map(e, s, v)) continue;
                    mapped++;
                    std::vector<float> b(2 * 4096);
                    for (int i = 0; i < 12; i++) m.render(b.data(), 4096);  // let earlier sounds finish
                    if (!m.trigger(s, t += 1000, v)) silent++;
                }
        CHECK(mapped > 50 && silent == 0, "every mapped event has a sound");
    }

    if (failures) { std::printf("%d FAILED\n", failures); return 1; }
    std::printf("synth_test OK\n");
    return 0;
}
