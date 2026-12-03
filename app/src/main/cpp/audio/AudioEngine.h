#pragma once
// Part E1 — output device. AAudio is loaded with dlopen() because minSdk is 24 and AAudio exists from API 26;
// on older devices (or if the stream fails) start() returns false and the game simply runs silent.
// TODO(E1b): OpenSL ES fallback for API 24-25.
#include <memory>

#include "Mixer.h"

namespace neon::audio {

class AudioEngine {
public:
    explicit AudioEngine(Mixer& mixer);
    ~AudioEngine();
    bool start();   // open + start the stream; safe to call again after stop()
    void stop();    // close the stream
    void pause();   // app in background / ad playing
    void resume();
    bool running() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace neon::audio
