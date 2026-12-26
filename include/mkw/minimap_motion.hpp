#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mkw {

inline constexpr float MapPi = std::numbers::pi_v<float>;

inline float minimapHeading(float x, float z, bool mirror) {
    if (x * x + z * z <= 1e-8f) return 0.f;
    return std::remainder(-MapPi * .5f - std::atan2(z, mirror ? -x : x), 2.f * MapPi);
}

struct MinimapPoint {
    float x, y;
};

// The texture samples the inverse of the same transform used by world markers.
struct MinimapOrientation {
    MinimapOrientation(float angle, bool mirror)
        : cosine(angle == 0.f ? 1.f : std::cos(angle)),
          sine(angle == 0.f ? 0.f : std::sin(angle)), sign(mirror ? -1.f : 1.f) {}

    MinimapPoint worldToMap(float x, float z) const {
        x *= sign;
        return {cosine * x - sine * z, sine * x + cosine * z};
    }

    MinimapPoint mapToWorld(float x, float y) const {
        return {sign * (cosine * x + sine * y), cosine * y - sine * x};
    }

private:
    float cosine, sine, sign;
};

class MinimapMotion {
public:
    void reset(bool overview, bool automatic) {
        duration_ = automatic ? AutoZoomTicks : 12;
        zoom_ = overview ? duration_ : 0;
        turn_ = 0.f;
        overview_ = overview;
        tracking_ = !overview;
    }

    void update(bool overview, bool rotating, float heading, unsigned elapsed) {
        if (!rotating) heading = 0.f;
        if (tracking_ || !rotating) turn_ = heading;
        if (overview_ != overview) {
            // The target was observed at this draw. The preceding ticks still
            // belong to the old target.
            elapsed = 0;
            overview_ = overview;
            tracking_ = false;
        }
        for (; elapsed && !tracking_ && (!overview_ || zoom_ != duration_); --elapsed) {
            if (overview_) {
                if (duration_ == AutoZoomTicks) {
                    turn_ = approach(turn_, 0.f, AutoTurnStep);
                    // The images and markers share a transform while fading.
                    if (std::abs(turn_) > OverviewTurnLimit + 1e-6f) continue;
                    turn_ = std::clamp(turn_, -OverviewTurnLimit, OverviewTurnLimit);
                } else {
                    // Manual touch follows RR's simultaneous turn and zoom.
                    turn_ *= float(duration_ - zoom_ - 1) / float(duration_ - zoom_);
                }
                ++zoom_;
            } else {
                const bool wasZoomed = zoom_ != 0;
                if (wasZoomed) --zoom_;
                if (duration_ == AutoZoomTicks && wasZoomed) continue;
                turn_ = approach(turn_, heading, duration_ == AutoZoomTicks ? AutoTurnStep : ManualTurnStep);
                tracking_ = zoom_ == 0 && turn_ == heading;
            }
        }
    }

    float blend() const { return float(zoom_) / float(duration_); }
    float turn() const { return turn_; }

private:
    static constexpr unsigned AutoZoomTicks = 24;
    static constexpr float AutoTurnStep = MapPi / 90.f;
    static constexpr float ManualTurnStep = MapPi / 12.f;
    static constexpr float OverviewTurnLimit = MapPi / 6.f;

    static float approach(float from, float to, float step) {
        const float delta = std::remainder(to - from, 2.f * MapPi);
        if (std::abs(delta) <= step + 1e-6f) return to;
        return std::remainder(from + std::copysign(step, delta), 2.f * MapPi);
    }

    unsigned duration_ = 12, zoom_ = 0;
    float turn_ = 0.f;
    bool overview_ = false, tracking_ = true;
};

}
