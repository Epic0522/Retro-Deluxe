#pragma once
#include <mkw/driver_foot.hpp>
#include <mkw/visibility.hpp>

namespace mkw {
// Take small floor-only probes under the already framed model. A correction
// is shared by the whole model and only applied when the lower edge contacts
// the road. Keep the authored pose, screen framing and gameplay transform.
inline Vec3 cockpitGroundLift(const Bounds& local,const float* rows,Vec3 groundUp,
                            decltype(&queryDriverFoot) query=queryDriverFoot){
    const Vec3 up=normalized(groundUp);
    const Vec3 side=normalized(cross(up,std::fabs(up.z)<.9f?Vec3{0,0,1}:Vec3{1,0,0}));
    const Vec3 front=cross(side,up);
    const Vec3 axes[]={side,up,front};
    const Vec3 columns[]={{rows[0],rows[4],rows[8]}, {rows[1],rows[5],rows[9]},
                          {rows[2],rows[6],rows[10]}, {rows[3],rows[7],rows[11]}};
    float groundRows[12];
    for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)groundRows[r*4+c]=dot(axes[r],columns[c]);
    const auto bounds=transformBoundsPadded(local,groundRows);
    const Vec3 center=(bounds.minimum+bounds.maximum)*.5f;
    const Vec3 half=bounds.maximum-center;
    constexpr float radius=48.f, margin=8.f;
    const Vec3 base=side*center.x+front*center.z+up*(bounds.minimum.y+radius-margin);
    const Vec3 x=side*(half.x*.8f),z=front*(half.z*.8f);
    float lift=0.f;
    for(const auto offset:{Vec3{},x+z,x-z,-x+z,-x-z}){
        const Vec3 probe=base+offset;
        const auto contact=query(radius,probe,probe);
        const float slope=dot(contact.normal,up);
        if(contact.hit&&slope>.5f)
            lift=std::max(lift,dot(contact.push,contact.normal)/slope);
    }
    return up*std::min(lift,72.f);
}

// A floor probe can miss a narrow seam for a tick. Hold the last support
// briefly, then ease out. Advance once per simulation tick, even with stereo.
class CockpitGroundMotion {
    Vec3 lift_{},support_{};
    unsigned tick_=0,supportTick_=0;
    bool active_=false;
public:
    void reset(){*this={};}
    Vec3 step(Vec3 contact,unsigned tick){
        const unsigned elapsed=active_?tick-tick_:1;
        if(!elapsed)return lift_;
        if(elapsed>8)reset();
        const unsigned frames=active_?elapsed:1;
        active_=true;tick_=tick;
        if(dot(contact,contact)>=dot(support_,support_)||tick-supportTick_>3){
            support_=contact;supportTick_=tick;
        }
        const bool rising=dot(support_,support_)>dot(lift_,lift_);
        const float follow=1.f-std::pow(rising?.38f:.82f,float(frames));
        lift_=lerp(lift_,support_,follow);
        if(dot(lift_,lift_)<.01f&&dot(support_,support_)<.01f)lift_={};
        return lift_;
    }
};
}
