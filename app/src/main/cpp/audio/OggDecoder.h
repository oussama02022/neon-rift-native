#pragma once
// Part E2 — Ogg Vorbis decoding (stb_vorbis v1.25, public domain) and loading of assets/ into the mixer.
// Whole-file decoding is meant for sound effects. Music (E4) will want streaming (stb_vorbis_open_memory +
// get_samples) instead of expanding a multi-minute track to floats; that is decided there.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "Mixer.h"

namespace neon::audio {

// Decodes a complete .ogg held in memory into float samples in [-1, 1] (interleaved).
// Files with more than 2 channels keep their first two. Returns false (and an empty `out`) for null/empty/corrupt input.
bool decodeOgg(const uint8_t* data, size_t size, Sample& out);

// Music: the same decode but kept as int16 (a multi-minute track as floats would be 2x the memory). Files with more than
// 2 channels keep their first two.
struct PcmTrack {
    std::vector<int16_t> data;  // interleaved
    int channels = 2;
    int sampleRate = 44100;
    int frames() const { return channels > 0 ? (int)(data.size() / channels) : 0; }
};
bool decodeOggPcm16(const uint8_t* data, size_t size, PcmTrack& out);

// Reads a named asset's bytes (same shape as game/render/Texture.h's AssetLoader, so the JNI AAssetManager loader fits both).
using AssetReader = std::function<bool(const std::string& name, std::vector<uint8_t>& bytes)>;

bool loadOggAsset(const AssetReader& read, const std::string& name, Sample& out);

// Loads "<dir><sfx name>.ogg" (e.g. "sfx/shoot.ogg") for every Sfx that has a file and registers it as that Sfx's
// default sample (variant -1). Every sound still without a sample is then rendered with the original's procedural
// generator (SfxSynth, E3c), so after this call the whole sound table can be played. Returns how many were loaded
// from files (the synthesized ones are not counted).
int loadSfxBank(const AssetReader& read, Mixer& mixer, const std::string& dir = "sfx/");

}  // namespace neon::audio
