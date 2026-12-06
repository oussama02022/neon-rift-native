#include "OggDecoder.h"

#include "SfxSynth.h"

#include <cstdlib>
#include <memory>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wcast-qual"
#pragma GCC diagnostic ignored "-Wold-style-cast"
#endif
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "stb_vorbis.c"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace neon::audio {

bool decodeOggPcm16(const uint8_t* data, size_t size, PcmTrack& out) {
    out = PcmTrack();
    if (!data || size < 4 || size > 0x7fffffff) return false;
    int channels = 0, rate = 0;
    short* pcm = nullptr;
    const int frames = stb_vorbis_decode_memory(data, static_cast<int>(size), &channels, &rate, &pcm);
    std::unique_ptr<short, decltype(&std::free)> guard(pcm, &std::free);
    if (frames <= 0 || !pcm || channels < 1 || rate <= 0) return false;
    const int outCh = channels > 2 ? 2 : channels;
    out.channels = outCh;
    out.sampleRate = rate;
    out.data.resize(static_cast<size_t>(frames) * outCh);
    for (int i = 0; i < frames; i++)
        for (int c = 0; c < outCh; c++) out.data[static_cast<size_t>(i) * outCh + c] = pcm[static_cast<size_t>(i) * channels + c];
    return true;
}

bool decodeOgg(const uint8_t* data, size_t size, Sample& out) {
    out = Sample();
    if (!data || size < 4 || size > 0x7fffffff) return false;
    int channels = 0, rate = 0;
    short* pcm = nullptr;
    const int frames = stb_vorbis_decode_memory(data, static_cast<int>(size), &channels, &rate, &pcm);
    std::unique_ptr<short, decltype(&std::free)> guard(pcm, &std::free);
    if (frames <= 0 || !pcm || channels < 1 || rate <= 0) return false;
    const int outCh = channels > 2 ? 2 : channels;
    out.channels = outCh;
    out.sampleRate = rate;
    out.data.resize(static_cast<size_t>(frames) * outCh);
    for (int f = 0; f < frames; f++)
        for (int c = 0; c < outCh; c++) out.data[static_cast<size_t>(f) * outCh + c] = pcm[static_cast<size_t>(f) * channels + c] / 32768.0f;
    return true;
}

bool loadOggAsset(const AssetReader& read, const std::string& name, Sample& out) {
    out = Sample();
    std::vector<uint8_t> bytes;
    if (!read || !read(name, bytes)) return false;
    return decodeOgg(bytes.data(), bytes.size(), out);
}

int loadSfxBank(const AssetReader& read, Mixer& mixer, const std::string& dir) {
    int loaded = 0;
    for (int i = 1; i < static_cast<int>(Sfx::Count); i++) {  // 0 is Default ("_default"): no file
        const Sfx id = static_cast<Sfx>(i);
        auto s = std::make_shared<Sample>();
        if (!loadOggAsset(read, dir + kSfxCfg[i].name + ".ogg", *s)) continue;
        mixer.setSample(id, -1, s);
        loaded++;
    }
    synthMissingSfx(mixer);  // E3c: fill every gap with the original's procedural render
    return loaded;
}

}  // namespace neon::audio
