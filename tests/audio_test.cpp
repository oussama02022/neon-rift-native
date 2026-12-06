// Part E1 host tests: mixer rules, limiter/compressor bounds, ducking, event bridge. No audio device needed.
// Build + run (repo root; same unit glob as the sim test in .github/workflows/android-native.yml):
//   G=app/src/main/cpp/game; UNITS=$(ls $G/*.cpp | grep -v Renderer.cpp)
//   g++ -std=c++17 -O1 -Wall -Wextra -Iapp/src/main/cpp -I$G tests/audio_test.cpp app/src/main/cpp/audio/*.cpp $UNITS -o audio_test && ./audio_test
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>

#include "audio/AudioBridge.h"
#include "audio/Mixer.h"
#include "audio/OggDecoder.h"

using namespace neon;
using namespace neon::audio;

static int failures = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s (line %d)\n", msg, __LINE__); failures++; } } while (0)

static std::shared_ptr<Sample> tone(float seconds, float amp = 0.5f, int sr = 22050, float hz = 440) {
    auto s = std::make_shared<Sample>();
    s->sampleRate = sr;
    const int n = (int)(seconds * sr);
    s->data.resize(n);
    for (int i = 0; i < n; i++) s->data[i] = amp * std::sin(2 * 3.14159265f * hz * i / sr);
    return s;
}
static void renderSeconds(Mixer& m, float sec, std::vector<float>* keep = nullptr, int rate = 48000) {
    std::vector<float> buf(512 * 2);
    for (int f = 0; f < (int)(sec * rate); f += 512) {
        m.render(buf.data(), 512);
        if (keep) keep->insert(keep->end(), buf.begin(), buf.end());
    }
}
static float peakOf(const std::vector<float>& v) { float p = 0; for (float x : v) p = std::fmax(p, std::fabs(x)); return p; }

struct ConstMusic : MusicSource {
    void render(float* o, int n) override { for (int i = 0; i < n * 2; i++) o[i] = 0.1f; }
};

int main() {
    // ---- config table is the literal port of _CFG ----
    CHECK(kSfxCfg[(int)Sfx::Shoot].gapMs == 75 && kSfxCfg[(int)Sfx::Shoot].prio == 1, "shoot cfg");
    CHECK(kSfxCfg[(int)Sfx::Xp].gapMs == 75 && kSfxCfg[(int)Sfx::Xp].prio == 0, "xp cfg");
    CHECK(kSfxCfg[(int)Sfx::BossDie].prio == 2 && kSfxCfg[(int)Sfx::PlayerHurt].gapMs == 140, "boss_die / player_hurt cfg");
    CHECK(kSfxCfg[(int)Sfx::WeaponRift].gapMs == 90 && (int)Sfx::WeaponRift - (int)Sfx::WeaponShotgun == 11, "weapon block order");
    CHECK(duckFor(Sfx::NukeFire).amount == .35f && duckFor(Sfx::Hit).amount == 1.0f, "duck table");
    CHECK(fixedPitch(Sfx::Coin) && !fixedPitch(Sfx::Shoot), "fixed pitch table");

    // ---- throttle ----
    {
        Mixer m(48000, 7);
        m.setSample(Sfx::Shoot, -1, tone(0.3f));
        CHECK(m.trigger(Sfx::Shoot, 1000), "first shot plays");
        CHECK(!m.trigger(Sfx::Shoot, 1050), "shot inside 75 ms gap is dropped");
        CHECK(m.trigger(Sfx::Shoot, 1080), "shot after the gap plays");
        CHECK(!m.trigger(Sfx::Hit, 1100), "sound without a sample is dropped, no crash");
        CHECK(m.accepted(Sfx::Shoot) == 2 && m.dropped(Sfx::Shoot) == 1, "counters");
        m.setEnabled(false); CHECK(!m.trigger(Sfx::Shoot, 5000), "audio off");
        m.setEnabled(true); m.setHold(true); CHECK(!m.trigger(Sfx::Shoot, 6000), "ad hold");
    }

    // ---- companionSfx.js: no two non-important companion sounds within 70 ms, at most 2 still playing; important ones always play ----
    {
        Mixer m(48000, 1);
        for (Sfx x : {Sfx::CompDroneShot, Sfx::CompWolfBite, Sfx::CompTeslaZap, Sfx::CompOwlShot, Sfx::CompSkillPixie}) m.setSample(x, -1, tone(0.5f));
        CHECK(m.trigger(Sfx::CompDroneShot, 1000), "first companion shot plays");
        CHECK(!m.trigger(Sfx::CompWolfBite, 1030), "second companion sound within 70 ms is dropped");
        CHECK(m.trigger(Sfx::CompWolfBite, 1100), "second companion sound after 70 ms plays");
        CHECK(!m.trigger(Sfx::CompTeslaZap, 1200), "third simultaneous companion sound is dropped");
        CHECK(m.trigger(Sfx::CompSkillPixie, 1210), "important companion skill sound is never dropped");
        CHECK(m.trigger(Sfx::CompOwlShot, 2000), "plays again once the earlier ones ended");
    }

    // ---- priority gating by voice count (6 low / 10 normal / high always) ----
    {
        Mixer m(48000, 3);
        m.setSample(Sfx::Click, -1, tone(2.0f));   m.setSample(Sfx::Hit, -1, tone(2.0f));
        m.setSample(Sfx::BossDie, -1, tone(2.0f)); m.setSample(Sfx::Default, -1, tone(2.0f));
        m.setSample(Sfx::Xp, -1, tone(2.0f)); m.setSample(Sfx::Error, -1, tone(2.0f));
        // fill with 7 voices (> kLowVoices): use sounds with no gap (prio 1, gap 0)
        for (int i = 0; i < 7; i++) CHECK(m.trigger(Sfx::Error, 100.0 * i), "fill voice");
        std::vector<float> b(64 * 2); m.render(b.data(), 64);
        CHECK(m.activeVoices() == 7, "7 active voices");
        CHECK(!m.trigger(Sfx::Xp, 10000), "low priority dropped above 6 voices");
        CHECK(m.trigger(Sfx::Hit, 10000), "normal priority still plays at 7 voices");
        for (int i = 0; i < 4; i++) m.trigger(Sfx::Error, 20000 + 100.0 * i);
        m.render(b.data(), 64);
        CHECK(m.activeVoices() > Mixer::kMaxVoices, "more than 10 voices");
        CHECK(!m.trigger(Sfx::Hit, 30000), "normal priority dropped above 10 voices");
        CHECK(m.trigger(Sfx::BossDie, 30000), "high priority never dropped");
    }

    // ---- playback rate & voice release ----
    {
        Mixer m(48000, 1);
        m.setSample(Sfx::Error, -1, tone(0.5f, .3f, 24000));  // 24 kHz sample -> half step at 48 kHz
        CHECK(m.trigger(Sfx::Error, 0), "plays");
        std::vector<float> keep; renderSeconds(m, 0.2f, &keep);
        CHECK(m.activeVoices() == 1 && peakOf(keep) > 0.05f, "audible while playing");
        renderSeconds(m, 1.2f);
        CHECK(m.activeVoices() == 0, "voice freed after the sample ends");
    }

    // ---- xp pitch chain ----
    {
        Mixer m(48000, 1);
        m.setSample(Sfx::Xp, -1, tone(0.1f));
        m.trigger(Sfx::Xp, 0);   const float r0 = m.lastRate();
        m.trigger(Sfx::Xp, 100); const float r1 = m.lastRate();   // +2 semitones
        m.trigger(Sfx::Xp, 200); const float r2 = m.lastRate();   // +3 semitones
        CHECK(std::fabs(r0 - 1.0f) < 1e-4f, "chain starts at 1.0");
        CHECK(std::fabs(r1 - std::pow(2.0f, 2 / 12.0f)) < 1e-4f && std::fabs(r2 - std::pow(2.0f, 3 / 12.0f)) < 1e-4f, "chain climbs the minor scale");
        m.trigger(Sfx::Xp, 1000);
        CHECK(std::fabs(m.lastRate() - 1.0f) < 1e-4f, "chain resets after 280 ms");
    }

    // ---- variants: enemy_die per type, fallback to default ----
    {
        Mixer m(48000, 1);
        m.setSample(Sfx::EnemyDie, -1, tone(0.1f));
        CHECK(m.trigger(Sfx::EnemyDie, 0, neon::TANK), "falls back to the default variant");
        m.setSample(Sfx::EnemyDie, neon::SWARM, tone(0.05f));
        CHECK(m.trigger(Sfx::EnemyDie, 500, neon::SWARM), "specific variant plays");
    }

    // ---- output is bounded and finite even with a pile of loud voices (limiter + compressor + master) ----
    {
        Mixer m(48000, 5);
        m.setSample(Sfx::BossDie, -1, tone(1.0f, 1.0f));
        for (int i = 0; i < 20; i++) m.trigger(Sfx::BossDie, i * 1.0);
        std::vector<float> keep; renderSeconds(m, 0.5f, &keep);
        bool finite = true; for (float x : keep) if (!std::isfinite(x)) finite = false;
        CHECK(finite, "no NaN/inf");
        CHECK(peakOf(keep) <= 0.85f + 1e-4f, "peak never exceeds master gain 0.85");
        CHECK(peakOf(keep) > 0.2f, "still audible");
    }

    // ---- sfx volume ----
    {
        Mixer m(48000, 1);
        m.setSample(Sfx::Error, -1, tone(1.0f));
        m.setSfxVolume(0.0f);
        renderSeconds(m, 0.3f);  // let the 20 ms smoothing settle
        m.trigger(Sfx::Error, 0);
        std::vector<float> keep; renderSeconds(m, 0.2f, &keep);
        CHECK(peakOf(keep) < 0.01f, "volume 0 is silent");
    }

    // ---- music ducking: boss_spawn pulls music to 0.5 for 1.4 s, then recovers ----
    {
        Mixer m(48000, 1);
        ConstMusic music; m.setMusicSource(&music);
        m.setSample(Sfx::BossSpawn, -1, tone(0.2f, 0.01f));
        renderSeconds(m, 0.1f);
        CHECK(m.musicGain() > 0.99f, "music at full level");
        m.trigger(Sfx::BossSpawn, 0);
        renderSeconds(m, 0.5f);
        CHECK(std::fabs(m.musicGain() - 0.5f) < 0.02f, "music ducked to ~0.5");
        renderSeconds(m, 3.0f);
        CHECK(m.musicGain() > 0.97f, "music recovers after the hold");
    }

    // ---- determinism: same seed + same triggers => identical samples ----
    {
        auto run = [](std::vector<float>& out) {
            Mixer m(48000, 99);
            m.setSample(Sfx::Shoot, -1, tone(0.2f)); m.setSample(Sfx::Hit, -1, tone(0.2f));
            m.trigger(Sfx::Shoot, 0); m.trigger(Sfx::Hit, 10); m.trigger(Sfx::Shoot, 100);
            renderSeconds(m, 0.4f, &out);
        };
        std::vector<float> a, b; run(a); run(b);
        CHECK(a == b && peakOf(a) > 0.1f, "deterministic rendering");
    }

    // ---- bridge mapping ----
    {
        Sfx s; int v;
        Event e{EvType::Shot, 0, 0, 0, 1, 1, 1, KIND_PRIMARY};
        CHECK(AudioBridge::map(e, s, v) && s == Sfx::Shoot, "primary shot -> shoot");
        e.a = KIND_WEAPON + 3;
        CHECK(AudioBridge::map(e, s, v) && s == Sfx::WeaponRailgun, "weapon index 3 -> weapon_railgun");
        e.type = EvType::EnemyKill; e.a = neon::SPLITTER;
        CHECK(AudioBridge::map(e, s, v) && s == Sfx::EnemyDie && v == neon::SPLITTER, "kill -> enemy_die(type)");
        e.type = EvType::OrbPickup; e.r = 6; e.a = 0;
        CHECK(AudioBridge::map(e, s, v) && s == Sfx::Xp, "xp orb -> xp");
        e.r = 20; e.a = PK_NOVA;
        CHECK(AudioBridge::map(e, s, v) && s == Sfx::Explode, "nova pickup -> explode");
        e.a = PK_HEAL;
        CHECK(AudioBridge::map(e, s, v) && s == Sfx::Heal, "heal pickup -> heal");
        e.a = PK_SHIELD;
        CHECK(AudioBridge::map(e, s, v) && s == Sfx::ExtraPickup, "other pickup -> extra_pickup");
        e.type = EvType::WaveStart; e.a = 4;
        CHECK(AudioBridge::map(e, s, v) && s == Sfx::WaveComplete, "wave start -> wave_complete");
        e.a = 10;
        CHECK(AudioBridge::map(e, s, v) && s == Sfx::BossSpawn, "boss wave -> boss_spawn");
        e.type = EvType::Cue; e.a = CUE_COMP_SND;
        e.flags = 11; CHECK(AudioBridge::map(e, s, v) && s == Sfx::CompSkillPhoenix, "companion skill 11 -> skill_phoenix");
        e.flags = CS_DRONE_SHOT; CHECK(AudioBridge::map(e, s, v) && s == Sfx::CompDroneShot, "drone shot");
        e.flags = CS_COMP_RETURN; CHECK(AudioBridge::map(e, s, v) && s == Sfx::CompCompReturn, "comp_return");
        e.flags = kCompSndCount; CHECK(!AudioBridge::map(e, s, v), "out of range companion sound is silent");
        e.type = EvType::Teleport;
        CHECK(!AudioBridge::map(e, s, v), "teleport is silent");
    }

    // ---- bridge end to end with a real Game: shooting produces sounds ----
    {
        Game g(11); g.resize(1920, 1080, 2); g.start(); g.playerHp = 1e6f; g.playerMaxHp = 1e6f;
        Mixer m(48000, 2);
        for (int i = 0; i < (int)Sfx::Count; i++) m.setSample((Sfx)i, -1, tone(0.05f, 0.2f));
        AudioBridge bridge(m);
        double t = 0; std::vector<float> out(512 * 2); int played = 0;
        for (int i = 0; i < 60 * 8; i++) {
            g.update(1.0f / 60);
            bridge.consume(g.events, t);   // before Fx would clear them
            g.events.clear();
            t += 1000.0 / 60;
            m.render(out.data(), 512);
            if (g.relicPending) g.pickRelic(0); if (g.levelUpPending) g.pickUpgrade(0);
        }
        for (int i = 0; i < (int)Sfx::Count; i++) played += m.accepted((Sfx)i);
        CHECK(m.accepted(Sfx::Shoot) > 0, "a real run produces shoot sounds");
        CHECK(played > 10, "a real run produces many sounds");
        std::printf("game run: %d sounds (shoot=%d hit=%d die=%d xp=%d)\n", played, m.accepted(Sfx::Shoot), m.accepted(Sfx::Hit), m.accepted(Sfx::EnemyDie), m.accepted(Sfx::Xp));
    }

    // ---- E3: fallbacks fill gaps only ----
    {
        CHECK(fallbackFor(Sfx::WeaponRift) == Sfx::Shoot && fallbackFor(Sfx::WeaponShotgun) == Sfx::Shoot, "weapons fall back to shoot");
        CHECK(fallbackFor(Sfx::Crit) == Sfx::Hit && fallbackFor(Sfx::BossHit) == Sfx::Hit && fallbackFor(Sfx::Gameover) == Sfx::PlayerHurt, "crit/boss hit/gameover fallbacks");
        CHECK(fallbackFor(Sfx::Shoot) == Sfx::Count && fallbackFor(Sfx::WaveComplete) == Sfx::Count, "real sounds and silent ones have no fallback");
        Mixer m(48000, 4);
        m.setSample(Sfx::Shoot, -1, tone(0.1f)); m.setSample(Sfx::Hit, -1, tone(0.1f));
        auto own = tone(0.1f, 0.9f);
        m.setSample(Sfx::Crit, -1, own);  // a real Crit sample must win over the fallback
        CHECK(!m.trigger(Sfx::WeaponRift, 1000), "no sample yet");
        const int filled = m.applyFallbacks();
        CHECK(filled == 12 + 1 + 1, "12 weapons + shoot_big + boss_hit filled (Crit already had a sample, others lack a target)");
        CHECK(m.trigger(Sfx::WeaponRift, 2000) && m.trigger(Sfx::BossHit, 2000), "fallback sounds play");
        CHECK(!m.trigger(Sfx::WaveComplete, 3000), "sounds without a fallback stay silent");
        CHECK(m.applyFallbacks() == 0, "second call changes nothing");
    }

    // ---- E3 parity: every sound the old Kotlin GameAudio made is still produced by the native bridge ----
    {
        auto readAsset = [](const std::string& name, std::vector<uint8_t>& bytes) {
            std::ifstream f("app/src/main/assets/" + name, std::ios::binary);
            if (!f) return false;
            bytes.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
            return !bytes.empty();
        };
        Mixer m(48000, 5);
        const int loaded = loadSfxBank(readAsset, m);
        if (loaded == 0) {
            std::printf("skip parity: no assets/sfx next to the tests\n");
        } else {
            m.applyFallbacks();
            double t = 1000;
            auto plays = [&](Event e, const char* what) {
                Sfx sx; int v;
                const bool mapped = AudioBridge::map(e, sx, v);
                const bool ok = mapped && m.trigger(sx, t += 1000, v);
                std::vector<float> b(2 * 4096);  // let the sound finish (1 s) so the voice gating of the next one is not triggered
                for (int i = 0; i < 12; i++) m.render(b.data(), 4096);
                CHECK(ok, what);
            };
            Event e{EvType::Shot, 0, 0, 0, 1, 1, 1, KIND_PRIMARY};
            plays(e, "primary shot");
            for (int w = 0; w < kWeaponCount; w++) { e.a = KIND_WEAPON + w; plays(e, "weapon shot"); }
            e = Event{EvType::EnemyHit, 0, 0, 0, 1, 1, 1, 0};   plays(e, "enemy hit");
            e.flags = EV_CRIT;                                  plays(e, "crit hit");
            e = Event{EvType::BossHit, 0, 0, 0, 1, 1, 1, 0};    plays(e, "boss hit");
            e = Event{EvType::EnemyKill, 0, 0, 0, 1, 1, 1, neon::TANK}; plays(e, "enemy kill");
            e = Event{EvType::PlayerHit, 0, 0, 0, 1, 1, 1, 0};  plays(e, "player hit");
            e = Event{EvType::PlayerDeath, 0, 0, 0, 1, 1, 1, 0}; plays(e, "player death");
            e = Event{EvType::BossKill, 0, 0, 0, 1, 1, 1, 0};   plays(e, "boss kill");
            e = Event{EvType::LevelUp, 0, 0, 0, 1, 1, 1, 0};    plays(e, "level up");
            e = Event{EvType::WaveStart, 0, 0, 0, 1, 1, 1, 10}; plays(e, "boss wave start");
            e = Event{EvType::OrbPickup, 0, 0, 6, 1, 1, 1, 0};  plays(e, "xp orb");
            e = Event{EvType::OrbPickup, 0, 0, 20, 1, 1, 1, PK_NOVA}; plays(e, "nova pickup");
            e.a = PK_HEAL;                                      plays(e, "heal pickup");
            e.a = PK_SHIELD;                                    plays(e, "other pickup");
            e = Event{EvType::Explosion, 0, 0, 40, 1, 1, 1, 0}; plays(e, "explosion");
        }
    }

    if (failures) { std::printf("%d FAILED\n", failures); return 1; }
    std::printf("OK\n");
    return 0;
}
