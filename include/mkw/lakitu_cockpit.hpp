#pragma once
#include <mkw/cockpit_framing.hpp>

namespace mkw {
// Pose envelopes measured from the prepared Wii body, rod and sign banks,
// with the whole attachment chain sampled through each authored clip.
inline constexpr Bounds LakituSignalEnvelope{{-74,-97,-55},{133,160,171}};
inline constexpr Bounds LakituReverseEnvelope{{-60,-157,-49},{144,140,147}};
inline constexpr Bounds LakituLapEnvelope{{-98,-162,-54},{124,138,214}};
inline constexpr Bounds LakituFinalEnvelope{{-140,-166,-54},{165,138,214}};
inline float lakituFlightEase(float t){
    t=std::clamp(t,0.f,1.f);
    return t*t*(3.f-2.f*t);
}
struct LakituCockpitFrame : CockpitFrame {
    using CockpitFrame::CockpitFrame;

    float boardYaw(Vec3 authoredFront,float lateral,float weight) const {
        const Vec3 facing=(forward+right*(lateral*horizontal))*-1.f;
        const Vec3 from{authoredFront.x,0.f,authoredFront.z};
        const Vec3 to{facing.x,0.f,facing.z};
        return std::atan2(cross(from,to).y,dot(from,to))*weight;
    }

    Vec3 offset(const Bounds& bounds,float lateral,float weight,float verticalCenter=.30f,float flight=0.f) const {
        const Vec3 center=(bounds.minimum+bounds.maximum)*.5f;
        const Vec3 radius=bounds.maximum-center;
        // Fit the closest edge inside an upper-screen window, with headroom
        // for handheld stereo and room below for the cockpit.
        const float heightLimit=std::min(.48f,.91f-verticalCenter);
        const float depth=std::max({420.f,radius.x/(horizontal*.37f),radius.y/(vertical*heightLimit)});
        const float farDepth=depth+2.f*radius.z;
        return translate({lateral*(1.f+.35f*flight)*horizontal*depth-center.x,
            verticalCenter*vertical*depth-center.y+1.5f*vertical*farDepth*flight,
            depth-bounds.minimum.z})*weight;
    }
};
}
