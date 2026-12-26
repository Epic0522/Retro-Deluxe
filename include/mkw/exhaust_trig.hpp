#pragma once

#include <mkw/vehicle_exhaust.hpp>
#include <cmath>
#include <mkw/math.hpp>

namespace mkw {

// The body can flatten without shortening the wheelbase.
inline Vec3 pipeOrigin(Vec3 center,Vec3 right,Vec3 up,Vec3 forward,Vec3 scale,const float* p){
    return center+right*(p[0]*scale.x)+up*(p[1]*scale.y)+forward*(p[2]*scale.z);
}

struct ExhaustTrig { float sp, cp, sy, cy; };

// The two callers historically convert degrees in different orders.
// Keep their float rounding and use the runtime libm, including signed zero.
template<bool Player>
inline const ExhaustTrig& exhaustTrig(unsigned vehicle, unsigned pipe) {
    static const auto table = [] {
        std::array<std::array<ExhaustTrig, 4>, VehicleExhausts.size()> values{};
        constexpr float ToRadians = 0.01745329251994329577f;
        for (unsigned v = 0; v < VehicleExhausts.size(); ++v) {
            const auto& exhaust = VehicleExhausts[v];
            for (unsigned p = 0; p < exhaust.count; ++p) {
                const float* angles = exhaust.pipes[p];
                const volatile float pitch = Player ? angles[3] * float(M_PI) / 180.f : angles[3] * ToRadians;
                const volatile float yaw = Player ? angles[4] * float(M_PI) / 180.f : angles[4] * ToRadians;
                const float a = pitch, b = yaw;
                values[v][p] = {std::sin(a), std::cos(a), std::sin(b), std::cos(b)};
            }
        }
        return values;
    }();
    return table[vehicle][pipe];
}

} // namespace mkw
