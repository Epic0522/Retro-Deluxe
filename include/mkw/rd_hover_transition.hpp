#pragma once

#include <algorithm>

namespace mkw {
inline constexpr unsigned HoverTransitionTicks = 38;
inline constexpr unsigned HoverSpinTicks = 40;
inline constexpr unsigned HoverSpinCooldown = HoverSpinTicks + 6;

inline constexpr float hoverSpinTurns(unsigned elapsed) {
    constexpr float StartRate = .24f;
    constexpr float EndRate = .40f;
    const float t = float(std::min(elapsed, HoverSpinTicks)) / HoverSpinTicks;
    return t * (StartRate + t * ((3.f - 2.f * StartRate - EndRate) +
            t * (StartRate + EndRate - 2.f)));
}

inline constexpr unsigned hoverSpinBoostDuration(unsigned miniTurboFrames) {
    // Wii's blue and orange sparks use the same boost with 1x/3x duration.
    return 2 * miniTurboFrames;
}

struct HoverVisualPose {
    float lift=0;
    float tilt=0;
    float flash=0;
};

inline constexpr HoverVisualPose hoverVisualPose(unsigned tick) {
    const auto ease = [](float t) {
        t = std::clamp(t, 0.f, 1.f);
        return t * t * t * (t * (6.f * t - 15.f) + 10.f);
    };
    const float progress = float(tick) / HoverTransitionTicks;
    const float tilt = ease((progress - .10f) / .76f);
    const float lift = ease(progress / .34f) * (1.f - ease((progress - .35f) / .65f));
    const float flash = ease(progress / .24f) * (1.f - ease((progress - .27f) / .57f));
    return {34.f * lift, tilt, flash};
}
}
