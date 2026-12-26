#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <mkw/rd_platform_runtime.hpp>

namespace mkw::rd_glider {
// Native flutter modifies the wing bone's local X basis. The stock
// +90-degree root rotation makes that axis upright Y in our cooked
// mesh, and turns native +Y shear into upright -X shear.
constexpr std::array<float,12> wingDeformation(float flutter,float shear){
    constexpr float pivotY=13.f;
    return {1.f,-shear,0.f,pivotY*shear,
            0.f,1.f+flutter,0.f,-pivotY*flutter,
            0.f,0.f,1.f,0.f};
}

constexpr bool cannonKeepsHover(HoverCoursePolicy policy) {
    return policy==HoverCoursePolicy::EntireCourse||policy==HoverCoursePolicy::Electrodrome;
}

struct Flight {
    float width=0, height=0, flutter=0, shear=0;
    float flutterAmplitude=.2f,flutterBias=0,flutterDegrees=40.f;
    bool open=false;

    void step(bool flying,float steering,float speed) {
        if(flying!=open){
            open=flying;
            transition_=45;
        }
        float impulse=0;
        if(transition_){
            --transition_;
            const float previous=heightVelocity_;
            widthVelocity_=open?(widthVelocity_+.18f*(1.f-width))*.7f:(widthVelocity_-.20f*width)*.5f;
            heightVelocity_=open?(heightVelocity_+.07f*(1.f-height))*.7f:(heightVelocity_-.30f*height)*.4f;
            width+=widthVelocity_;
            height+=heightVelocity_;
            impulse=heightVelocity_-previous;
        }
        if(!visible()){
            if(!open&&!transition_)*this={};
            return;
        }

        // The Wii cannon follows an authored route, so map its speed and
        // steering to the inputs of the original MK7 flutter recurrence.
        steer_+=(steering-steer_)*.2f;
        shear=-2.5f*.08f*steer_;
        const float n=range(std::fabs(steer_),.1f,.5f);
        const float deployment=height;
        activity_=std::max(0.f,(activity_+.05f*n)*.9f*deployment);
        const float effort=range(activity_,.6f,1.8f)+
            std::min(1.f,-6.f*impulse)*deployment+.35f*std::fabs(shear);
        flutterBias=2.f*std::clamp(effort,0.f,1.f);

        const float glideSpeed=std::clamp(speed*(2.f/3.f),0.f,1.1f);
        const float input=glideSpeed+30.f*(glideSpeed-lastSpeed_);
        lastSpeed_=glideSpeed;
        if(input<=.95f){
            const float t=range(input,.8f,.95f);
            flutterAmplitude=std::lerp(std::lerp(.2f,.6f,n*flutterBias),.07f,t);
            flutterDegrees=std::lerp(40.f,60.f,t);
        }else{
            const float t=range(input,.95f,1.1f);
            flutterAmplitude=std::lerp(.07f,.25f,t);
            flutterDegrees=std::lerp(60.f,90.f,t);
        }
        phase_+=flutterDegrees;
        if(phase_>=360.f)phase_-=360.f;
        flutter=flutterBias+flutterAmplitude*std::sin(phase_*.0174532925199f);
    }

    bool visible() const {return height>.01f;}
private:
    static float range(float v,float low,float high){
        return std::clamp((v-low)/(high-low),0.f,1.f);
    }
    float widthVelocity_=0,heightVelocity_=0,phase_=0;
    float steer_=0,activity_=0,lastSpeed_=0;
    unsigned transition_=0;
};
}
