#include "Music.h"

#include <algorithm>
#include <cmath>

namespace neon::audio {

MusicPlayer::MusicPlayer(int outSampleRate) : outRate_(outSampleRate) {
    for (auto& t : tracks_) t.store(nullptr);
    saved_.fill(0);
}

float MusicPlayer::defaultFade(MusicSlot to, MusicSlot from) {
    const bool soft = (to == MusicSlot::Menu || to == MusicSlot::Game) && (from == MusicSlot::Menu || from == MusicSlot::Game || from == MusicSlot::None);
    return soft ? .8f : .3f;
}

void MusicPlayer::setTrack(MusicSlot s, std::shared_ptr<const PcmTrack> t) {
    if ((int)s < 0 || (int)s >= (int)MusicSlot::Count) return;
    keep_.push_back(t);
    tracks_[(int)s].store(t.get());
}

void MusicPlayer::play(MusicSlot s, float fadeSec) {
    if (target_.load() == (int)s) return;
    const MusicSlot from = (MusicSlot)target_.load();
    fade_.store(fadeSec >= 0 ? fadeSec : defaultFade(s, from));
    target_.store((int)s);
    serial_.fetch_add(1);
}

void MusicPlayer::startDeck(Deck& d, int slot, double pos) {
    d.slot = slot;
    d.t = slot >= 0 ? tracks_[slot].load() : nullptr;
    d.pos = pos;
}

void MusicPlayer::mix(Deck& d, float* out, int frames, int outRate, float vol0, float dVol, float& dGain) {
    if (!d.t || d.t->frames() <= 0) return;
    const int n = d.t->frames(), ch = d.t->channels;
    const double step = (double)d.t->sampleRate / outRate;
    const float k = 1.0f / 32768.0f;
    for (int i = 0; i < frames; i++) {
        d.gain = std::min(1.0f, std::max(0.0f, d.gain + dGain));
        int i0 = (int)d.pos; const float f = (float)(d.pos - i0); int i1 = i0 + 1;
        if (i0 >= n) i0 -= n;
        if (i1 >= n) i1 -= n;
        const int16_t* a = &d.t->data[(size_t)i0 * ch]; const int16_t* b = &d.t->data[(size_t)i1 * ch];
        const float l = (a[0] + (b[0] - a[0]) * f) * k, r = ch > 1 ? (a[1] + (b[1] - a[1]) * f) * k : l;
        const float g = d.gain * (vol0 + dVol * i);
        out[i * 2] += l * g; out[i * 2 + 1] += r * g;
        d.pos += step; if (d.pos >= n) d.pos -= n;
    }
}

void MusicPlayer::render(float* stereo, int frames) {
    std::fill(stereo, stereo + (size_t)frames * 2, 0.0f);
    enabled_ = enabledAtomic_.load();
    volume_ = volumeAtomic_.load();
    // a new request: old track fades out, the new one fades in (a track that is not decoded yet starts when it is: see below)
    const std::uint32_t ser = serial_.load();
    if (ser != seenSerial_) {
        seenSerial_ = ser;
        const int want = target_.load();
        if (want != cur_.slot) {
            if (cur_.slot == (int)MusicSlot::Game) saved_[(int)MusicSlot::Game] = cur_.pos;  // remember where the play music stopped
            if (want == (int)MusicSlot::Menu || want == (int)MusicSlot::Win || want == (int)MusicSlot::Lose) saved_[(int)MusicSlot::Game] = 0;  // a new run starts from the beginning
            const float fs = std::max(.02f, fade_.load()) * outRate_;
            if (cur_.t) {  // the current track becomes a fading tail; a tail that is still audible keeps fading on its own
                std::size_t k = 0;
                for (std::size_t i = 0; i < old_.size(); i++) {
                    if (!old_[i].t) { k = i; break; }
                    if (old_[i].gain < old_[k].gain) k = i;
                }
                old_[k] = cur_;
                old_[k].dGain = -std::max(cur_.gain, .0001f) / fs;
            }
            startDeck(cur_, want, want == (int)MusicSlot::Game ? saved_[(int)MusicSlot::Game] : 0);
            cur_.gain = 0; cur_.dGain = 1.0f / fs;
        }
    }
    if (cur_.slot >= 0 && !cur_.t) {  // requested before its decode finished: pick it up as soon as it is there
        if (tracks_[cur_.slot].load()) { startDeck(cur_, cur_.slot, cur_.slot == (int)MusicSlot::Game ? saved_[(int)MusicSlot::Game] : 0); cur_.gain = 0; cur_.dGain = 1.0f / (std::max(.02f, fade_.load()) * outRate_); }
    }
    if (!enabled_) return;
    // the user volume follows its target with a 0.03 s time constant (setTargetAtTime), linearly inside the block: no clicks
    if (volSm_ < 0) volSm_ = volume_;
    const float vEnd = volSm_ + (volume_ - volSm_) * (1.0f - std::exp(-(float)frames / (.03f * (float)outRate_)));
    const float dVol = frames > 0 ? (vEnd - volSm_) / (float)frames : 0.0f;
    const float v0 = volSm_;
    volSm_ = vEnd;
    for (Deck& o : old_) {
        if (!o.t) continue;
        float dOld = o.dGain;
        if (o.gain > 0) mix(o, stereo, frames, outRate_, v0, dVol, dOld);
        if (o.gain <= 0) o.t = nullptr;
    }
    float dCur = cur_.dGain;
    mix(cur_, stereo, frames, outRate_, v0, dVol, dCur);
}

}  // namespace neon::audio
