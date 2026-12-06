#include "AudioEngine.h"

#if defined(__ANDROID__)
#include <android/log.h>
#include <dlfcn.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <thread>

#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, "NeonAudio", __VA_ARGS__)

namespace neon::audio {
namespace {
// Minimal AAudio declarations (the NDK header hides them below API 26). Values from <aaudio/AAudio.h>.
struct AAudioStream; struct AAudioStreamBuilder;
using Result = std::int32_t;
constexpr std::int32_t kDirectionOutput = 0, kFormatFloat = 2, kSharingShared = 1, kPerfPowerSaving = 11, kContinue = 0;
using DataCb = std::int32_t (*)(AAudioStream*, void*, void*, std::int32_t);
using ErrCb = void (*)(AAudioStream*, void*, Result);

struct Api {
    Result (*createBuilder)(AAudioStreamBuilder**) = nullptr;
    void (*setDirection)(AAudioStreamBuilder*, std::int32_t) = nullptr;
    void (*setPerf)(AAudioStreamBuilder*, std::int32_t) = nullptr;
    void (*setSharing)(AAudioStreamBuilder*, std::int32_t) = nullptr;
    void (*setFormat)(AAudioStreamBuilder*, std::int32_t) = nullptr;
    void (*setChannels)(AAudioStreamBuilder*, std::int32_t) = nullptr;
    void (*setDataCb)(AAudioStreamBuilder*, DataCb, void*) = nullptr;
    void (*setErrCb)(AAudioStreamBuilder*, ErrCb, void*) = nullptr;
    Result (*open)(AAudioStreamBuilder*, AAudioStream**) = nullptr;
    Result (*delBuilder)(AAudioStreamBuilder*) = nullptr;
    Result (*start)(AAudioStream*) = nullptr;
    Result (*pause)(AAudioStream*) = nullptr;
    Result (*close)(AAudioStream*) = nullptr;
    std::int32_t (*rate)(AAudioStream*) = nullptr;
    bool ok = false;
};
Api& api() {
    static Api a = [] {
        Api x;
        void* h = dlopen("libaaudio.so", RTLD_NOW);
        if (!h) return x;
#define LOAD(field, sym) x.field = reinterpret_cast<decltype(x.field)>(dlsym(h, sym)); if (!x.field) return x;
        LOAD(createBuilder, "AAudio_createStreamBuilder") LOAD(setDirection, "AAudioStreamBuilder_setDirection")
        LOAD(setPerf, "AAudioStreamBuilder_setPerformanceMode") LOAD(setSharing, "AAudioStreamBuilder_setSharingMode")
        LOAD(setFormat, "AAudioStreamBuilder_setFormat") LOAD(setChannels, "AAudioStreamBuilder_setChannelCount")
        LOAD(setDataCb, "AAudioStreamBuilder_setDataCallback") LOAD(setErrCb, "AAudioStreamBuilder_setErrorCallback")
        LOAD(open, "AAudioStreamBuilder_openStream") LOAD(delBuilder, "AAudioStreamBuilder_delete")
        LOAD(start, "AAudioStream_requestStart") LOAD(pause, "AAudioStream_requestPause")
        LOAD(close, "AAudioStream_close") LOAD(rate, "AAudioStream_getSampleRate")
#undef LOAD
        x.ok = true;
        return x;
    }();
    return a;
}
}  // namespace

struct AudioEngine::Impl {
    Mixer& mixer;
    AAudioStream* stream = nullptr;
    std::atomic<bool> wantRunning{false}, restarting{false};
    std::mutex mu;  // E6: stream is touched by the UI thread (pause/resume), the GL thread (start) and the rebuild thread (onError)
    explicit Impl(Mixer& m) : mixer(m) {}

    static std::int32_t onData(AAudioStream*, void* user, void* data, std::int32_t frames) {
        static_cast<Impl*>(user)->mixer.render(static_cast<float*>(data), frames);
        return kContinue;
    }
    static void onError(AAudioStream*, void* user, Result) {  // device unplugged / audio server restarted: rebuild (audioRebuild())
        Impl* self = static_cast<Impl*>(user);
        if (!self->wantRunning || self->restarting.exchange(true)) return;
        std::thread([self] { { std::lock_guard<std::mutex> lk(self->mu); self->close(); if (self->wantRunning) self->open(); } self->restarting = false; }).detach();
    }
    bool open() {
        Api& a = api();
        if (!a.ok) { LOGW("AAudio not available"); return false; }
        AAudioStreamBuilder* b = nullptr;
        if (a.createBuilder(&b) != 0 || !b) return false;
        a.setDirection(b, kDirectionOutput);
        a.setPerf(b, kPerfPowerSaving);  // bigger buffer, same idea as latencyHint:'playback' (avoids underruns)
        a.setSharing(b, kSharingShared);
        a.setFormat(b, kFormatFloat);
        a.setChannels(b, 2);
        a.setDataCb(b, &Impl::onData, this);
        a.setErrCb(b, &Impl::onError, this);
        Result r = a.open(b, &stream);
        a.delBuilder(b);
        if (r != 0 || !stream) { LOGW("open failed %d", (int)r); stream = nullptr; return false; }
        mixer.setOutputRate(a.rate(stream));
        if (a.start(stream) != 0) { LOGW("start failed"); close(); return false; }
        return true;
    }
    void close() { if (stream) { api().close(stream); stream = nullptr; } }
};

AudioEngine::AudioEngine(Mixer& m) : impl_(new Impl(m)) {}
AudioEngine::~AudioEngine() { stop(); }
bool AudioEngine::start() { std::lock_guard<std::mutex> lk(impl_->mu); impl_->wantRunning = true; return impl_->stream ? true : impl_->open(); }
void AudioEngine::stop() { std::lock_guard<std::mutex> lk(impl_->mu); impl_->wantRunning = false; impl_->close(); }
void AudioEngine::pause() { std::lock_guard<std::mutex> lk(impl_->mu); if (impl_->stream) api().pause(impl_->stream); }
void AudioEngine::resume() { std::lock_guard<std::mutex> lk(impl_->mu); if (impl_->stream) api().start(impl_->stream); else if (impl_->wantRunning) impl_->open(); }
bool AudioEngine::running() const { std::lock_guard<std::mutex> lk(impl_->mu); return impl_->stream != nullptr; }

}  // namespace neon::audio

#else  // host build (tests): no device, the mixer is driven manually via Mixer::render()

namespace neon::audio {
struct AudioEngine::Impl {};
AudioEngine::AudioEngine(Mixer&) : impl_(new Impl) {}
AudioEngine::~AudioEngine() = default;
bool AudioEngine::start() { return false; }
void AudioEngine::stop() {}
void AudioEngine::pause() {}
void AudioEngine::resume() {}
bool AudioEngine::running() const { return false; }
}  // namespace neon::audio

#endif
