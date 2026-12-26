#pragma once

#include <mkw/math.hpp>

namespace mkw {
// KartDynamics applies -1.3 gravity and .998 damping each tick.
// Keep the feather above a charged hop even at full charge.
inline constexpr float FeatherJumpVelocity = 48.f;
inline constexpr unsigned FeatherFlightTicks = 96;

inline bool featherInsideBlueBlast(Vec3 separation,float radius) {
    return radius>0.f&&separation.x*separation.x+separation.z*separation.z<radius*radius;
}
}
