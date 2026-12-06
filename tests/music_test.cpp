// Part E4 host tests: MusicPlayer (cross-fades, resume position of the play track, settings, late-arriving track) and the real
// assets decoded to int16. No audio device. tests/run.sh builds and runs it.
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <thread>
#include <vector>

#include "audio/Music.h"

using namespace neon::audio;
static int failures = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s (line %d)\n", msg, __LINE__); failures++; } } while (0)

// A ramp: sample i = (i % 20000) - 10000, so the output value tells which frame is playing. Rate == output rate, so 1 frame per frame.
static std::shared_ptr<PcmTrack> ramp(int frames, int16_t amp = 10000) {
    auto t = std::make_shared<PcmTrack>(); t->channels = 2; t->sampleRate = 48000; t->data.resize((size_t)frames * 2);
    for (int i = 0; i < frames; i++) { const int16_t v = (int16_t)(((i % 20000) - 10000) * amp / 10000); t->data[i * 2] = v; t->data[i * 2 + 1] = v; }
    return t;
}
static std::shared_ptr<PcmTrack> level(int frames, int16_t v) {
    auto t = std::make_shared<PcmTrack>(); t->channels = 2; t->sampleRate = 48000; t->data.assign((size_t)frames * 2, v); return t;
}
static float peak(const std::vector<float>& b) { float m = 0; for (float x : b) m = std::max(m, std::fabs(x)); return m; }

int main() {
    // 1. no tracks: silence, no crash
    {
        MusicPlayer m(48000); std::vector<float> b(2 * 480);
        m.render(b.data(), 480); CHECK(peak(b) == 0, "no track -> silence");
        m.play(MusicSlot::Menu); m.render(b.data(), 480); CHECK(peak(b) == 0, "requested but not decoded -> silence, no crash");
        // 2. the track arrives late: it starts as soon as it is there
        m.setTrack(MusicSlot::Menu, level(48000, 16384));
        for (int i = 0; i < 100; i++) m.render(b.data(), 480);
        CHECK(peak(b) > .1f, "late track starts playing");
    }
    // 3. fade-in length (menu -> 0.8 s) and volume scaling
    {
        MusicPlayer m(48000); m.setVolume(1); m.setTrack(MusicSlot::Menu, level(96000, 32767)); m.setTrack(MusicSlot::Game, level(96000, 32767));
        m.play(MusicSlot::Menu); std::vector<float> b(2 * 4800);
        float at = 0; for (int i = 0; i < 20; i++) { m.render(b.data(), 4800); if (i == 3) at = std::fabs(b[2 * 4799]); }
        CHECK(at > .35f && at < .65f, "0.4 s into the 0.8 s fade-in the level is about half");
        CHECK(std::fabs(b[2 * 4799]) > .95f, "full level after the fade");
        m.setVolume(.35f); m.render(b.data(), 4800); m.render(b.data(), 4800); CHECK(std::fabs(std::fabs(b[2 * 4799]) - .35f) < .02f, "music volume scales the output");
        m.setEnabled(false); m.render(b.data(), 4800); CHECK(peak(b) == 0, "music off -> silence");
    }
    // 4. cross-fade menu -> game: the middle has both, the end only the new one
    {
        MusicPlayer m(48000); m.setVolume(1); m.setTrack(MusicSlot::Menu, level(480000, 16384)); m.setTrack(MusicSlot::Game, level(480000, 8192));
        m.play(MusicSlot::Menu); std::vector<float> b(2 * 4800); for (int i = 0; i < 30; i++) m.render(b.data(), 4800);
        CHECK(std::fabs(b[2 * 4799] - .5f) < .01f, "menu at full level");
        m.play(MusicSlot::Game); m.render(b.data(), 4800); m.render(b.data(), 4800);
        const float mid = b[2 * 4799]; CHECK(mid > .26f && mid < .5f, "mid fade: both tracks audible (sum of the fading menu and rising game)");
        for (int i = 0; i < 20; i++) m.render(b.data(), 4800);
        CHECK(std::fabs(b[2 * 4799] - .25f) < .01f, "after 0.8 s only the game track is left");
    }
    // 5. boss and back: the play music resumes where it stopped; the boss fades in faster (0.3 s)
    {
        MusicPlayer m(48000); m.setVolume(1); m.setTrack(MusicSlot::Game, ramp(2000000)); m.setTrack(MusicSlot::Boss, level(480000, 20000));
        m.play(MusicSlot::Game, 0.02f); std::vector<float> b(2 * 4800);
        for (int i = 0; i < 10; i++) m.render(b.data(), 4800);   // 48000 frames of the ramp
        m.play(MusicSlot::Boss);
        for (int i = 0; i < 10; i++) m.render(b.data(), 4800);   // 0.3 s fade is long over
        CHECK(std::fabs(b[2 * 4799] - 20000 / 32768.0f) < .01f, "boss track alone after 0.3 s");
        m.play(MusicSlot::Game, 0.02f);
        for (int i = 0; i < 5; i++) m.render(b.data(), 4800);    // fade done
        // the ramp frame index now is ~ 48000 (where it stopped) + 4800*5 -> value (idx % 20000) - 10000
        const int idx = 48000 + 4800 * 5 - 1; const float want = ((idx % 20000) - 10000) / 32768.0f;
        CHECK(std::fabs(b[2 * 4799] - want) < .05f, "game music resumes from the saved position, not from zero");
        // a restart would give a value from the first frames instead: 24000 frames after a restart -> index 24000-1
        const float restart = (((4800 * 5 - 1) % 20000) - 10000) / 32768.0f; CHECK(std::fabs(want - restart) > .05f, "(test sanity) resume != restart");
    }
    // 6. a repeated request for the same track does not restart or re-fade it
    {
        MusicPlayer m(48000); m.setVolume(1); m.setTrack(MusicSlot::Game, level(480000, 16384)); m.play(MusicSlot::Game, .02f);
        std::vector<float> b(2 * 4800); for (int i = 0; i < 5; i++) m.render(b.data(), 4800);
        m.play(MusicSlot::Game); m.render(b.data(), 4800); CHECK(std::fabs(b[2 * 4799] - .5f) < .01f, "same track requested again: no restart/dip");
    }
    // 7. the real assets decode to int16 and loop
    {
        const char* names[] = {"menu_a", "game_a", "boss_a"}; MusicSlot slots[] = {MusicSlot::Menu, MusicSlot::Game, MusicSlot::Boss};
        MusicPlayer m(48000); m.setVolume(1); bool all = true;
        for (int i = 0; i < 3; i++) {
            std::ifstream f(std::string("app/src/main/assets/music/") + names[i] + ".ogg", std::ios::binary);
            std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            auto t = std::make_shared<PcmTrack>(); const bool ok = decodeOggPcm16(bytes.data(), bytes.size(), *t);
            CHECK(ok && t->frames() > 44100 * 5 && t->channels >= 1, "real music track decodes");
            if (ok) m.setTrack(slots[i], t); else all = false;
        }
        if (all) { m.play(MusicSlot::Game, .02f); std::vector<float> b(2 * 4800); float pk = 0; for (int i = 0; i < 400; i++) { m.render(b.data(), 4800); pk = std::max(pk, peak(b)); }
            CHECK(pk > .05f && pk <= 1.0f, "real music is audible and not clipping after 40 s (past one loop)"); }
    }

    // 8. a new run starts the play track from the beginning (music.js clears the saved position on menu / victory / defeat)
    for (MusicSlot away : {MusicSlot::Menu, MusicSlot::Win, MusicSlot::Lose}) {
        MusicPlayer m(48000); m.setVolume(1); m.setTrack(MusicSlot::Game, ramp(2000000)); m.setTrack(away, level(480000, 8000));
        m.play(MusicSlot::Game, .02f); std::vector<float> b(2 * 4800);
        for (int i = 0; i < 10; i++) m.render(b.data(), 4800);
        m.play(away, .02f); for (int i = 0; i < 5; i++) m.render(b.data(), 4800);
        m.play(MusicSlot::Game, .02f); for (int i = 0; i < 2; i++) m.render(b.data(), 4800);
        const float restart = (((4800 * 2 - 1) % 20000) - 10000) / 32768.0f;
        CHECK(std::fabs(b[2 * 4799] - restart) < .05f, "game music restarts after menu/victory/defeat");
    }
    // 9. changing the music volume never clicks (setTargetAtTime 0.03 s)
    {
        MusicPlayer m(48000); m.setVolume(1); m.setTrack(MusicSlot::Menu, level(480000, 16384)); m.play(MusicSlot::Menu, .02f);
        std::vector<float> b(2 * 4800); for (int i = 0; i < 5; i++) m.render(b.data(), 4800);
        std::vector<float> all(b.end() - 2, b.end());
        m.setVolume(.1f); m.render(b.data(), 4800); all.insert(all.end(), b.begin(), b.end());
        float step = 0; for (size_t i = 2; i < all.size(); i += 2) step = std::max(step, std::fabs(all[i] - all[i - 2]));
        CHECK(step < .01f, "no click when the volume drops");
        for (int i = 0; i < 3; i++) m.render(b.data(), 4800);
        CHECK(std::fabs(b[2 * 4799] - .05f) < .005f, "and it settles on the new volume");
    }
    // 10. a third request during a cross-fade does not cut the track that is still fading out
    {
        MusicPlayer m(48000); m.setVolume(1);
        for (MusicSlot s : {MusicSlot::Menu, MusicSlot::Game, MusicSlot::Boss}) m.setTrack(s, level(480000, 16384));
        m.play(MusicSlot::Menu, .02f); std::vector<float> b(2 * 4800); for (int i = 0; i < 5; i++) m.render(b.data(), 4800);
        m.play(MusicSlot::Game); std::vector<float> a(2 * 1200); m.render(a.data(), 1200);
        m.play(MusicSlot::Boss); std::vector<float> c(2 * 1200); m.render(c.data(), 1200);
        a.insert(a.end(), c.begin(), c.end());
        float step = 0; for (size_t i = 2; i < a.size(); i += 2) step = std::max(step, std::fabs(a[i] - a[i - 2]));
        CHECK(step < .02f, "no jump when a third track is requested mid-fade");
        for (int i = 0; i < 20; i++) m.render(b.data(), 4800);
        CHECK(std::fabs(b[2 * 4799] - .5f) < .01f, "only the last requested track remains after the fades");
    }
    // 11. control calls from another thread while the audio thread renders (run under TSan/ASan in CI-like checks)
    {
        MusicPlayer m(48000);
        for (MusicSlot s : {MusicSlot::Menu, MusicSlot::Game, MusicSlot::Boss, MusicSlot::Win, MusicSlot::Lose}) m.setTrack(s, level(96000, 12000));
        std::atomic<bool> go{true};
        std::thread ui([&] {
            int i = 0;
            while (go) {
                m.play((MusicSlot)(i % 5)); m.setVolume(.1f * (i % 10)); m.setEnabled(i % 17 != 0);
                if (i % 7 == 0) m.stop();
                i++; std::this_thread::sleep_for(std::chrono::microseconds(300));
            }
        });
        std::vector<float> b(2 * 256); bool ok = true;
        for (int i = 0; i < 1200; i++) { m.render(b.data(), 256); for (float x : b) if (!std::isfinite(x) || std::fabs(x) > 1.01f) ok = false; std::this_thread::sleep_for(std::chrono::microseconds(150)); }
        go = false; ui.join();
        CHECK(ok, "output stays finite and bounded under concurrent control");
    }
    // 12. every shipped music file (5 tracks x classic / calm / rhythm) decodes with the native decoder: one broken file would be silence
    {
        const char* ids[] = {"menu_a", "game_a", "boss_a", "victory", "defeat"}; const char* suffix[] = {"", "_calm", "_rhythm"};
        int decoded = 0;
        for (const char* id : ids) for (const char* suf : suffix) {
            const std::string key = std::string(id) + suf;
            std::ifstream f("app/src/main/assets/music/" + key + ".ogg", std::ios::binary);
            std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            if (bytes.empty()) continue;  // a file that is not in the repo (yet) is not a decode failure
            auto t = std::make_shared<PcmTrack>();
            const bool ok = decodeOggPcm16(bytes.data(), bytes.size(), *t);
            CHECK(ok, (key + " decodes").c_str());
            if (!ok) continue;
            double e = 0; for (int16_t v : t->data) e += (double)v * v;
            const double rms = std::sqrt(e / std::max<size_t>(1, t->data.size())) / 32768.0;
            CHECK(t->frames() > t->sampleRate * 5 || std::string(id) == "victory" || std::string(id) == "defeat", (key + " is a full track").c_str());
            CHECK(t->frames() > t->sampleRate * 3 && rms > 0.005, (key + " is audible").c_str());
            CHECK(t->channels >= 1 && t->channels <= 2 && t->sampleRate >= 22050 && t->sampleRate <= 96000, (key + " format").c_str());
            decoded++;
        }
        std::printf("music files decoded: %d of 15\n", decoded);
    }
    std::printf(failures ? "music_test: %d FAILED\n" : "music_test: all passed\n", failures);
    return failures ? 1 : 0;
}
