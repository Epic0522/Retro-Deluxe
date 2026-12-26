#pragma once
#include <mkw/display_layout.hpp>
#include <mkw/race_camera.hpp>
#include <mkw/visibility.hpp>

namespace mkw {
// Positive Z points into the screen. This basis follows cockpit pitch and roll.
struct CockpitFrame {
    Vec3 eye,right,up,forward;
    float horizontal,vertical;

    explicit CockpitFrame(const RaceCameraView& view)
        : eye(view.eye),forward(normalized(view.target-view.eye,{0,0,1})) {
        right=normalized(cross(forward,view.up),{1,0,0});
        up=cross(right,forward);
        vertical=std::tan(view.fov*.00872664626f);
        horizontal=vertical*display::Aspect;
    }

    Bounds project(const Bounds& local,const float* rows) const {
        const Vec3 origin{rows[3],rows[7],rows[11]};
        const Vec3 x{rows[0],rows[4],rows[8]},y{rows[1],rows[5],rows[9]},z{rows[2],rows[6],rows[10]};
        const Vec3 offset=origin-eye;
        const float cameraRows[]={dot(right,x),dot(right,y),dot(right,z),dot(right,offset),
            dot(up,x),dot(up,y),dot(up,z),dot(up,offset),
            dot(forward,x),dot(forward,y),dot(forward,z),dot(forward,offset)};
        return transformBoundsPadded(local,cameraRows);
    }

    Vec3 translate(Vec3 cameraOffset) const {
        return right*cameraOffset.x+up*cameraOffset.y+forward*cameraOffset.z;
    }
};

// Keep the original animated model geometry, translating its projected
// bounds into the cockpit view. The upper-edge cues show only their tips.
inline Vec3 cockpitItemOffset(const CockpitFrame& frame,const Bounds& bounds,bool edge,float verticalCenter=0.f){
    const Vec3 center=(bounds.minimum+bounds.maximum)*.5f;
    const Vec3 radius=bounds.maximum-center;
    const float depth=std::max({420.f,radius.x/(frame.horizontal*.29f),radius.y/(frame.vertical*.37f)});
    const float midDepth=depth+radius.z;
    const float y=edge?frame.vertical*midDepth-bounds.minimum.y-.42f*radius.y:
                       verticalCenter*frame.vertical*midDepth-center.y;
    return frame.translate({-center.x,y,depth-bounds.minimum.z});
}
}
