#pragma once
#include <algorithm>
#include <mkw/math.hpp>

namespace mkw {
struct WaterPropellerState {
    static constexpr unsigned TicksPerSpringSample=3;
    static constexpr unsigned TransitionTicks=30*TicksPerSpringSample;
    static constexpr float Pi=3.14159265359f;

    bool deployed=false;
    unsigned transition=0;
    float scale=0.f, scaleVelocity=0.f, sampleStart=0.f;
    float wheelAngle=0.f;
    float wheelStep=0.f;
    bool oddWheelTurn=false;

    // The wheel wraps at +/-pi. At 1.5x, each full wheel turn contributes
    // an extra half turn to the propeller, in either direction.
    void syncWheel(float rearRoll,float rearStep) {
        // Use the unwrapped motion so a fast wheel can cross more than pi
        // in one tick without being mistaken for reverse rotation.
        const float wrap=wheelAngle+rearStep-rearRoll;
        if(std::fabs(wrap)>Pi){
            int turns=0;
            std::remquo(wrap,2.f*Pi,&turns);
            oddWheelTurn^=turns%2!=0;
        }
        wheelAngle=rearRoll;
        wheelStep=rearStep;
    }

    float rotation() const {return 1.5f*wheelAngle+(oddWheelTurn?Pi:0.f);}

    // Keep MK7's spring samples, but interpolate between them at 60 Hz
    // so the full opening and closing sequences each take three times as long.
    void step(bool underwater, bool suppressed) {
        const bool open=underwater&&!suppressed;
        if(open!=deployed){
            deployed=open;
            transition=TransitionTicks;
        }
        if(transition){
            const unsigned subframe=(TransitionTicks-transition)%TicksPerSpringSample;
            if(subframe==0){
                sampleStart=scale;
                scaleVelocity=open ? (scaleVelocity+.08f*(1.f-scale))*.78f
                                   : (scaleVelocity-.4f*scale)*.35f;
            }
            scale=sampleStart+scaleVelocity*(float(subframe+1)/TicksPerSpringSample);
            --transition;
        }
    }

    bool visible() const {return std::fabs(scale)>=.01f;}
    static bool submerged(float surface, float bodyHeight, float topOfTire, bool driveable) {
        return driveable&&surface>std::max(bodyHeight,topOfTire);
    }
};

}
