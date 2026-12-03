// Quality profile and silent auto-quality, ported from js/core/perf.js, quality.js, autoQuality.js and the
// frame-time average in js/main.js. Visual budgets only: it never touches gameplay. Pure logic (no GL/Android);
// the renderer/platform reads the values.
#pragma once

#include <algorithm>
#include <cmath>

namespace neon {

struct QualityProfile {
    bool low;
    int maxParticles, starCount;
};

// applyQualityLevel(level): 0 low-end, 1 mobile, 2 desktop
inline QualityProfile qualityProfile(int level) {
    if (level <= 0) return {true, 100, 60};
    if (level == 1) return {true, 160, 90};
    return {false, 250, 120};
}

// perfDetectDevice + gfxApply. memoryGb 4 is the original default when the platform does not report it.
inline int deviceQualityLevel(bool mobile, double memoryGb = 4, int cores = 2) {
    if ((mobile && memoryGb <= 2) || cores <= 2) return 0;
    return mobile ? 1 : 2;
}

inline double userResolution(double saved = 1) { return std::isfinite(saved) ? std::max(.5, std::min(2.0, saved)) : 1.0; }
inline int textureResolution(double renderResolution) { return renderResolution >= 1.5 ? 2 : 1; }  // gfxTexRes
inline int vfxMaxLevel(bool qualityLow) { return qualityLow ? 1 : 2; }                              // gfxVfxMax

// window._frameMsEma. frameMs is the target frame time (16.667, or 33.33 with a 30 fps cap).
class FrameTimeAverage {
public:
    void add(double rawDt, double frameMs = 16.667) {  // call only while running and not paused
        if (rawDt > 0 && rawDt < 0.2) ema_ = ema_ * 0.97 + rawDt * 1000 * (16.667 / frameMs) * 0.03;
    }
    double ms() const { return ema_; }

private:
    double ema_ = 16.7;
};

class AutoQuality {
public:
    static constexpr double kResCap[4] = {2, 0.9, 0.8, 0.7};
    static constexpr double kParticleScale[4] = {1, 0.8, 0.65, 0.5};

    explicit AutoQuality(const QualityProfile& base) : base_(base) {}

    // Call once per second. nowMs: wall clock in milliseconds.
    void tick(double frameMsEma, bool running, bool paused, double nowMs) {
        if (!on_ || !running) return;
        if (paused) {  // safe moment: apply a deferred resolution change
            if (pendingRes_) applyRes();
            return;
        }
        if (cool_ > 0) { cool_--; return; }
        if (frameMsEma > 26) { bad_++; good_ = 0; }
        else if (frameMsEma < 17.5) { good_++; bad_ = 0; }
        else { bad_ = std::max(0, bad_ - 1); good_ = 0; }

        if (bad_ >= 4 && tier_ < 3) {
            setTier(tier_ + 1, nowMs);
            if (frameMsEma > 38) applyRes();  // badly lagging: do not wait for a pause
        } else if (good_ >= 30 && tier_ > 0 && nowMs - lastChange_ > 60000) {
            setTier(tier_ - 1, nowMs);
        }
    }

    void setOn(bool on) {
        on_ = on;
        tier_ = bad_ = good_ = cool_ = 0;
        applyRes();
    }

    bool on() const { return on_; }
    int tier() const { return tier_; }
    double resolutionCap() const { return on_ ? resCap_ : 2; }
    double resolution(double user) const { return std::min(userResolution(user), resolutionCap()); }  // gfxResolution
    int maxParticles() const { return (int)std::lround(base_.maxParticles * kParticleScale[tier_]); }
    int starCount() const { return (int)std::lround(base_.starCount * kParticleScale[tier_]); }

private:
    void applyRes() {
        resCap_ = on_ ? kResCap[tier_] : 2;
        pendingRes_ = false;
    }
    void setTier(int t, double nowMs) {
        t = std::max(0, std::min(3, t));
        if (t == tier_) return;
        tier_ = t; bad_ = good_ = 0; cool_ = 8; lastChange_ = nowMs;
        pendingRes_ = true;
    }

    QualityProfile base_;
    bool on_ = true, pendingRes_ = false;
    int tier_ = 0, bad_ = 0, good_ = 0, cool_ = 0;
    double lastChange_ = 0, resCap_ = 2;
};

}  // namespace neon
