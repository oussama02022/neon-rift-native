// Part E2 host tests: Ogg Vorbis decoding of the real game assets, loader, SFX bank, mixer integration. No audio device.
// Build + run from the repo root (tests/run.sh does this):
//   g++ -std=c++17 -O1 -Wall -Wextra -Iapp/src/main/cpp tests/ogg_test.cpp app/src/main/cpp/audio/OggDecoder.cpp app/src/main/cpp/audio/Mixer.cpp app/src/main/cpp/audio/SfxSynth.cpp -o ogg_test && ./ogg_test
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

#include "audio/OggDecoder.h"

using namespace neon::audio;

static int failures = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s (line %d)\n", msg, __LINE__); failures++; } } while (0)

static bool readFile(const std::string& path, std::vector<uint8_t>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return !out.empty();
}

// The same asset names the Android loader receives ("sfx/shoot.ogg") resolve under assets/.
static bool assetReader(const std::string& name, std::vector<uint8_t>& bytes) { return readFile("app/src/main/assets/" + name, bytes); }

static void checkSample(const Sample& s, const char* what, float minSec, float maxSec) {
    char m[160];
    const float sec = s.frames() / (float)s.sampleRate;
    std::snprintf(m, sizeof m, "%s: channels 1 or 2", what);
    CHECK(s.channels == 1 || s.channels == 2, m);
    std::snprintf(m, sizeof m, "%s: sample rate sane (%d)", what, s.sampleRate);
    CHECK(s.sampleRate >= 8000 && s.sampleRate <= 96000, m);
    std::snprintf(m, sizeof m, "%s: duration %.2fs in [%.2f, %.2f]", what, sec, minSec, maxSec);
    CHECK(sec >= minSec && sec <= maxSec, m);
    bool ok = true;
    double energy = 0;
    for (float v : s.data) { if (!std::isfinite(v) || std::fabs(v) > 1.0f) ok = false; energy += (double)v * v; }
    std::snprintf(m, sizeof m, "%s: finite, within [-1,1]", what);
    CHECK(ok, m);
    std::snprintf(m, sizeof m, "%s: not silent", what);
    CHECK(energy > 1e-4, m);
}

int main() {
    // every shipped sound effect decodes
    const char* sfx[] = {"boss_die", "boss_spawn", "click", "enemy_die", "hit", "level", "player_hurt", "shoot", "weapon_swap", "xp"};
    for (const char* n : sfx) {
        Sample s;
        const std::string name = std::string("sfx/") + n + ".ogg";
        CHECK(loadOggAsset(assetReader, name, s), (name + " loads").c_str());
        checkSample(s, n, 0.03f, 8.0f);
    }
    // music decodes too (long file: only prove the decoder copes, E4 will stream)
    {
        Sample s;
        CHECK(loadOggAsset(assetReader, "music/menu_a.ogg", s), "music/menu_a.ogg loads");
        checkSample(s, "menu_a", 5.0f, 600.0f);
    }

    // bad input never crashes and leaves an empty sample
    {
        Sample s;
        CHECK(!decodeOgg(nullptr, 0, s) && s.data.empty(), "null rejected");
        const uint8_t junk[] = {1, 2, 3, 4, 5, 6, 7, 8};
        CHECK(!decodeOgg(junk, sizeof junk, s) && s.data.empty(), "garbage rejected");
        std::vector<uint8_t> bytes;
        CHECK(readFile("app/src/main/assets/sfx/shoot.ogg", bytes), "read shoot.ogg");
        CHECK(!decodeOgg(bytes.data(), 40, s) && s.data.empty(), "header-only truncation rejected");
        std::vector<uint8_t> half(bytes.begin(), bytes.begin() + bytes.size() / 2);
        Sample part;
        decodeOgg(half.data(), half.size(), part);  // truncated body: may yield a shorter sample or fail; must not crash
        Sample full;
        CHECK(decodeOgg(bytes.data(), bytes.size(), full), "full file decodes");
        CHECK(part.frames() < full.frames(), "truncated file never yields more audio than the full one");
        CHECK(!loadOggAsset(assetReader, "sfx/does_not_exist.ogg", s) && s.data.empty(), "missing asset rejected");
        CHECK(!loadOggAsset(nullptr, "sfx/shoot.ogg", s), "empty reader rejected");
    }

    // SFX bank: names come from the Sfx table, only sounds with a file are registered, and the mixer plays them
    {
        Mixer m(48000, 1);
        const int n = loadSfxBank(assetReader, m);
        CHECK(n == 10 + 24, "bank loads exactly the shipped effects (10 + 24 companions/*.ogg, E5)");
        CHECK(loadSfxBank([](const std::string&, std::vector<uint8_t>&) { return false; }, m) == 0, "no assets -> nothing loaded");
        CHECK(m.trigger(Sfx::Shoot, 1000), "decoded shoot plays through the mixer");
        std::vector<float> buf(2 * 4096, 0.0f);
        double energy = 0;
        for (int i = 0; i < 6; i++) {
            m.render(buf.data(), 4096);
            for (float v : buf) energy += (double)v * v;
        }
        CHECK(energy > 1e-3, "mixer output carries the decoded shot");
        CHECK(m.trigger(Sfx::Hit, 5000), "decoded hit plays through the mixer");
        CHECK(m.trigger(Sfx::WeaponRift, 6000), "sound without a file plays its synthesized original (E3c)");
    }

    std::printf(failures ? "FAILED (%d)\n" : "ogg_test OK\n", failures);
    return failures ? 1 : 0;
}
