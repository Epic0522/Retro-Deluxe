#pragma once

#include <mkw/math.hpp>
#include <mkw/rd_hover_transition.hpp>
#include <array>
#include <cstdint>

namespace mkw {
inline constexpr unsigned HoverGlowTextureSize=32;

inline constexpr auto hoverGlowPixels() {
    constexpr unsigned size=HoverGlowTextureSize;
    std::array<std::uint8_t,size*size*4> pixels{};
    for(unsigned y=0;y<size;++y)for(unsigned x=0;x<size;++x){
        const float u=(2.f*x+1.f)/size-1.f,v=(2.f*y+1.f)/size-1.f;
        const float fade=std::max(0.f,1.f-(u*u+v*v)*1.10f);
        const float soft=fade*fade*fade;
        const float core=soft*soft*fade*fade;
        const unsigned offset=4*(y*size+x);
        pixels[offset]=pixels[offset+1]=pixels[offset+2]=255;
        pixels[offset+3]=std::uint8_t(255.f*(.62f*soft+.38f*core)+.5f);
    }
    return pixels;
}

struct HoverGlowOpacity {
    float ground,wheel;
};

inline constexpr HoverGlowOpacity hoverGlowOpacity(HoverVisualPose pose) {
    const float moving=4.f*pose.tilt*(1.f-pose.tilt);
    return {.57f*pose.tilt+.44f*pose.flash,
            .15f*pose.tilt+std::max(.76f*pose.flash,.56f*moving)};
}

inline constexpr HoverGlowOpacity hoverGlowAtWheel(HoverGlowOpacity opacity,float roadStrength,
        bool cannonFlight) {
    if(cannonFlight)return {0.f,opacity.wheel};
    return {opacity.ground*roadStrength,opacity.wheel*roadStrength};
}

inline constexpr float hoverGlowReach(float radius) {
    return .55f*radius;
}

struct HoverGlowRoad {
    Vec3 point,normal;
    float strength=0.f;
};

// A short floor sphere centred on the upright physics tire's contact edge.
// Its penetration gives the distance along the local suspension up axis.
inline HoverGlowRoad hoverGlowFromProbe(Vec3 edge,Vec3 up,float reach,
        Vec3 normal,float penetration) {
    const float facing=dot(normal,up);
    if(!(reach>0.f&&penetration>0.f&&facing>.55f))return {};
    const float gap=(reach-penetration)/facing;
    const float t=std::clamp(1.f-gap/reach,0.f,1.f);
    return {edge-up*gap,normal,t*t*(3.f-2.f*t)};
}

// Place the camera-facing light just in front of the visible tire surface.
inline Vec3 hoverWheelGlowCenter(Vec3 center,Vec3 towardCamera,
        Vec3 axle,Vec3 tireY,Vec3 tireZ,float bias) {
    const float depth=std::abs(dot(axle,towardCamera))+
        std::hypot(dot(tireY,towardCamera),dot(tireZ,towardCamera));
    return center+towardCamera*(depth+bias);
}
}
