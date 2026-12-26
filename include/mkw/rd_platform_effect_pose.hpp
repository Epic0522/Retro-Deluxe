#pragma once

#include <algorithm>
#include <mkw/math.hpp>

namespace mkw {
inline Vec3 driftCaptionVelocity(Vec3 bodyRight,Vec3 bodyUp,Vec3 bodyForward,Vec3 kartVelocity,
        float pitchDegrees,float yawDegrees,float scale){
    constexpr float DegToRad=3.14159265358979323846f/180.f;
    const float pitch=pitchDegrees*DegToRad,yaw=yawDegrees*DegToRad;
    // The reverse of the exhaust flame frame's +Z points out of the pipe.
    const Vec3 nozzle=bodyUp*std::sin(pitch)-
        (bodyRight*std::sin(yaw)+bodyForward*std::cos(yaw))*std::cos(pitch);
    // MK64 func_800643A8 tracks the car in XZ and advances 1.2 rearward/
    // .5 upward per 30 Hz tick. Retain most of the launch momentum so the
    // word peels off the pipe while staying in the Wii chase camera.
    return tangent(kartVelocity,bodyUp)*.8f+(nozzle*9.f+bodyUp*3.75f)*scale;
}
inline constexpr unsigned DriftCaptionTicks=20;
inline constexpr bool driftCaptionCharged(unsigned stage){return stage>=2;}
inline constexpr float driftCaptionScale(float age){return .72f+.18f*age;}
inline constexpr float driftCaptionAlpha(float age){return std::clamp(1.18f-.118f*age,0.f,1.f);}

struct SpinCaptionPose {
    Vec3 center,right;
    float width,height;
};

inline SpinCaptionPose platformSpinCaption(Vec3 headTop,float unit,unsigned ticks,bool left) {
    const float scale=std::min(1.5f,.2f+.04f*ticks);
    const float yaw=(left?1.f:-1.f)*float(ticks&131071u)*(4732.f*3.14159265358979323846f/65536.f);
    const float height=4.f*unit*scale;
    return {headTop+Vec3{0,height*.5f+.75f*unit,0},{std::cos(yaw),0,std::sin(yaw)},8.f*unit*scale,height};
}

inline constexpr unsigned BlastCaptionTicks=38;

struct BlastCaptionPose {
    Vec3 center;
    float width,height,alpha,arch;
};

inline BlastCaptionPose platformBlastCaption(Vec3 center,float halfWidth,float halfHeight,
        float halfDepth,Vec3 up,Vec3 towardCamera,unsigned age,bool blue) {
    const float t=std::min(age/7.f,1.f);
    const float expansion=t*(2.f-t);
    const float overshoot=std::max(0.f,1.f-std::abs(float(age)-7.f)/9.f);
    const float width=halfWidth*(.85f+1.07f*expansion+.34f*overshoot);
    const float height=width*(blue?.23f:.27f);
    const float bounce=std::sin(float(age)*.9f)*height*.18f*(1.f-std::min(age/26.f,1.f));
    center+=up*(halfHeight*.55f+bounce)+towardCamera*(halfDepth*.99f+3.f);
    const float alpha=std::min(age/3.f,1.f)*std::clamp((float(BlastCaptionTicks)-age)/11.f,0.f,1.f);
    return {center,width,height,alpha,height*(.47f+.25f*expansion)};
}

}
