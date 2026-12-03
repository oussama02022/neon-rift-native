// Fixed 60 Hz timestep, ported from js/core/fixedStep.js and the frame clamp in js/main.js (gameLoop).
// Pure logic (no GL, no Android). Doubles, as in the JS original.
#pragma once

#include <algorithm>
#include <cmath>

namespace neon {

class FixedStep {
public:
    static constexpr double kDt = 1.0 / 60;      // FIXED_STEP.dt
    static constexpr int kMaxStepsPerFrame = 5;  // against the spiral of death
    static constexpr double kMaxRealDt = 0.1;    // FIXED_STEP.maxRealDt
    static constexpr double kFrameClamp = 0.033, kFrameClamp30 = 0.0405;  // _dtClamp (60 fps / 30 fps cap)
    static constexpr double kStall = 0.1;        // a longer frame is a stall: one normal step, no catch-up

    void reset() { acc_ = 0; }  // fixedStepReset(): new run, resume, or after a stall

    // fixedStepAdvance(): calls update(dt) zero or more times; returns the number of steps.
    template <class F> int advance(double realDt, F&& update) {
        if (realDt > kMaxRealDt) realDt = kMaxRealDt;
        if (std::abs(realDt - kDt) < 0.0012) realDt = kDt;  // smooth frame timing jitter
        acc_ += realDt;
        int steps = 0;
        while (acc_ >= kDt - 0.0015 && steps < kMaxStepsPerFrame) {
            update(static_cast<float>(kDt));
            acc_ -= kDt;
            frames_++;
            steps++;
        }
        return steps;
    }

    // What gameLoop does with the raw frame time before stepping.
    template <class F> int frame(double rawDt, F&& update, bool cap30 = false) {
        double realDt = std::min(cap30 ? kFrameClamp30 : kFrameClamp, rawDt);
        if (rawDt > kStall) { realDt = kDt; reset(); }
        return advance(realDt, update);
    }

    double alpha() const { return std::min(1.0, std::max(0.0, acc_ / kDt)); }  // fixedStepAlpha()
    long frames() const { return frames_; }

private:
    double acc_ = 0;
    long frames_ = 0;
};

}  // namespace neon
