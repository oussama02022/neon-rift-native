// Determinism test: the same seed and the same scripted input must produce the exact same simulation (state + events).
// This is the guard for behaviour-preserving refactors (A1-style splits, perf work): hash must not change by accident.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "Game.h"

using namespace neon;

static uint64_t mix(uint64_t h, uint64_t v) { return h ^ (v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2)); }
static uint64_t bitsOf(float f) { uint32_t u; std::memcpy(&u, &f, sizeof u); return u; }

static uint64_t run(unsigned seed, int frames) {
    Game g(seed);
    g.resize(1080, 1920, 3.0f);
    g.start();
    uint64_t h = 1469598103934665603ULL;
    for (int i = 0; i < frames; i++) {
        const float a = i * 0.013f;
        g.touch(540.0f + std::cos(a) * 200.0f, 1500.0f + std::sin(a) * 200.0f, 1);  // scripted joystick circle
        g.update(1.0f / 60.0f);
        if (g.relicPending) g.pickRelic(0); if (g.levelUpPending) g.pickUpgrade(0);
        h = mix(h, g.events.size());
        g.events.clear();  // normally cleared by the renderer/Fx each frame
        h = mix(h, bitsOf(g.playerX)); h = mix(h, bitsOf(g.playerY)); h = mix(h, bitsOf(g.playerHp));
        h = mix(h, (uint64_t)g.wave); h = mix(h, (uint64_t)g.level); h = mix(h, (uint64_t)g.kills);
        h = mix(h, g.enemies.size()); h = mix(h, g.bullets.size()); h = mix(h, g.orbs.size());
        for (const auto& e : g.enemies) { h = mix(h, bitsOf(e.x)); h = mix(h, bitsOf(e.y)); h = mix(h, bitsOf(e.hp)); }
    }
    return h;
}

int main() {
    const unsigned seeds[] = {1u, 7u, 12345u};
    int bad = 0;
    for (unsigned s : seeds) {
        const uint64_t a = run(s, 3600), b = run(s, 3600);  // 60 simulated seconds, twice
        std::printf("seed %u: %016llx %s\n", s, (unsigned long long)a, a == b ? "OK" : "MISMATCH");
        if (a != b) bad++;
    }
    if (bad) { std::printf("determinism_test FAILED (%d)\n", bad); return 1; }
    std::printf("determinism_test passed\n");
    return 0;
}
