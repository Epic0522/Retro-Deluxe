#pragma once

#include "mkw/math.hpp"

#include <algorithm>

namespace mkw {
inline constexpr unsigned MaxChargeJumpTicks = 128;
inline constexpr unsigned ChargeJumpFlightTicks = 56;
inline constexpr unsigned ChargeJumpLandingBuffer = 16;
inline constexpr unsigned ChargeJumpWallWindow = 36;
inline constexpr float ChargeJumpLift = 3.4f;
inline constexpr float ChargeJumpForward = 7.f;
inline constexpr float ChargeJumpSideSlope = .267949192f; // tan(15 degrees)
inline constexpr unsigned ChargeJumpBounceSpacingTicks = 5;
inline constexpr float ChargeJumpAirSteer = .027f;
inline constexpr float ChargeJumpBounceLift = 2.65f;
inline constexpr float ChargeJumpBounceForward = 12.f;
inline constexpr float ChargeJumpBounceSeparation = 6.f;
inline constexpr float ChargePoleMaxClearanceRadius = 500.f;
inline constexpr float ChargePoleMaxSide = 520.f;

inline constexpr bool compactChargePoleFootprint(float width, float length) {
    return width >= 8.f && length <= ChargePoleMaxSide && length <= std::max(96.f, 2.5f * width);
}

inline constexpr unsigned ChargeBounceSpinTicks = 24;

inline constexpr float chargeBounceSpinTurns(unsigned elapsed) {
    const float t = float(std::min(elapsed, ChargeBounceSpinTicks)) / ChargeBounceSpinTicks;
    return t * t * (3.f - 2.f * t);
}
// The two halves share a horizontal tangent at the approach, widest point, and exit.
inline float chargePoleOffset(float distance, float approach, float departure, float offset) {
    const float t = std::clamp(distance < 0.f ? 1.f + distance / approach :
            1.f - distance / departure, 0.f, 1.f);
    return offset * t * t * (3.f - 2.f * t);
}

inline constexpr unsigned WallRideLevelTicks = 44;
inline constexpr unsigned WallRideSlideTicks = 28;
inline constexpr unsigned WallRideTicks = WallRideLevelTicks + WallRideSlideTicks;
inline constexpr unsigned WallHopTicks = 56;
inline constexpr float WallHopLift = 2.35f;

inline constexpr float WallHopUpImpulse = 7.f;

inline constexpr float wallRideFallSpeed(unsigned remaining) {
    if (remaining >= WallRideSlideTicks) return 0.f;
    const float progress = float(WallRideSlideTicks - remaining) / WallRideSlideTicks;
    return -9.f * progress * progress;
}

inline float wallRideVerticalSpeed(float stick, float wallSide, unsigned remaining, float previous) {
    constexpr float MaxSlideSpeed = 26.f;
    const float alongWall = stick * (wallSide < 0.f ? -1.f : 1.f);
    const float passive = wallRideFallSpeed(remaining);
    const float target = MaxSlideSpeed * alongWall + passive * (1.f - std::abs(alongWall));
    return std::lerp(previous, target, .30f);
}

inline Vec3 horizontalWallHeading(Vec3 normal, Vec3 forward) {
    const Vec3 tangent = normalized(cross({0,1,0},normal),{0,0,1});
    return dot(tangent,forward) < 0.f ? -tangent : tangent;
}

inline constexpr bool chargeJumpStraight(float steering) {
    // The input lattice already has a calibrated center dead zone. Its
    // first nonzero direction belongs to the normal Wii drift.
    return steering == 0.f;
}

inline constexpr unsigned chargeJumpTier(unsigned ticks) {
    return ticks >= MaxChargeJumpTicks ? 4 : ticks >= 90 ? 3 : ticks >= 54 ? 2 : 0;
}

struct ChargeJumpRelease {
    unsigned tier = 0;
    float steer = 0.f;
};

struct ChargeJump {
    unsigned ticks = 0;
    unsigned landingWait = 0;
    float releaseSteer = 0.f;
    bool preparing = false;
    bool heldThroughHop = false;

    bool beginHop(bool canStart, float steer) {
        if (!canStart || ticks || landingWait || preparing || !chargeJumpStraight(steer)) return false;
        preparing = heldThroughHop = true;
        return true;
    }

    void stepHop(bool landed, bool held, bool allowed) {
        heldThroughHop &= held && allowed;
        if (!landed) return;
        preparing = false;
        ticks = heldThroughHop ? 1 : 0;
    }

    ChargeJumpRelease step(bool allowed, bool held, bool grounded, float steer) {
        if (!allowed) {
            *this = {};
            return {};
        }

        if (landingWait) {
            if (grounded && !held) {
                const ChargeJumpRelease release{chargeJumpTier(ticks), releaseSteer};
                *this = {};
                return release;
            }
            if (held || !--landingWait) *this = {};
            return {};
        }

        if (!held) {
            const unsigned tier = chargeJumpTier(ticks);
            if (tier && !grounded) {
                landingWait = ChargeJumpLandingBuffer;
                releaseSteer = steer;
                return {};
            }
            *this = {};
            return {tier, steer};
        }

        if (grounded && ticks && ticks < MaxChargeJumpTicks) {
            ++ticks;
        }
        return {};
    }
};

inline constexpr bool chargeJumpWallEntry(float normalY, float approachDot, float gap,
        float maxGap) {
    return normalY >= -.35f && normalY <= .35f && approachDot < -.15f && gap <= maxGap;
}
}
