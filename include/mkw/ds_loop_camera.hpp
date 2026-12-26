#pragma once
#include <mkw/math.hpp>
#include <algorithm>

namespace mkw {
// Source-pinned DS Original ENPT and loop road normals. Evaluate a continuous
// curve for the camera instead of following collision triangle seams.
struct LoopCameraPoint {Vec3 position,up;};
struct LoopCameraFrame {Vec3 forward{0,0,1},up{0,1,0};float weight=0;};
inline constexpr LoopCameraPoint DsLoopFirst[]={
    {{17654.019531250f,14554.540039062f,10022.830078125f},{0.000000000f,1.000000000f,0.000000000f}},
    {{11617.379882812f,9479.941406250f,4010.554931641f},{0.000000000f,1.000000000f,0.000000000f}},
    {{8868.084960938f,9489.332031250f,1256.629028320f},{0.142955109f,0.979350686f,0.142954946f}},
    {{6634.530761719f,11056.019531250f,-1272.974975586f},{0.483493596f,0.730388761f,0.482458442f}},
    {{6111.129882812f,14652.910156250f,-2590.483886719f},{0.707106471f,0.000977226f,0.707106471f}},
    {{7307.944824219f,17929.439453125f,-2116.718017578f},{0.500347257f,-0.706615388f,0.500347257f}},
    {{10344.150390625f,19331.160156250f,-18.457630157f},{-0.001036222f,-0.999998927f,-0.001034705f}},
    {{13093.309570312f,18044.630859375f,1775.619995117f},{-0.452165127f,-0.767401695f,-0.454578131f}},
    {{14244.030273438f,14270.030273438f,2452.075927734f},{-0.704959452f,0.077873774f,-0.704959452f}},
    {{13884.639648438f,11454.830078125f,1566.208984375f},{-0.565345585f,0.598356783f,-0.567761898f}},
    {{11635.019531250f,9527.343750000f,-1190.994995117f},{-0.136550099f,0.981176913f,-0.136550099f}},
    {{7945.816894531f,9884.791015625f,-4923.776855469f},{0.000000000f,1.000000000f,0.000000000f}},
    {{3273.716064453f,13984.679687500f,-9541.879882812f},{0.000000000f,1.000000000f,0.000000000f}},
};
inline constexpr LoopCameraPoint DsLoopSecond[]={
    {{19668.730468750f,11628.110351562f,-12633.959960938f},{0.000000000f,1.000000000f,0.000000000f}},
    {{16519.689453125f,11289.919921875f,-9795.093750000f},{0.000000000f,1.000000000f,0.000000000f}},
    {{14413.580078125f,11166.650390625f,-5165.710937500f},{-0.182483256f,0.966126144f,-0.182483256f}},
    {{13514.910156250f,12065.679687500f,-1535.546997070f},{-0.668560028f,0.325660855f,-0.668560028f}},
    {{11488.730468750f,13942.969726562f,776.167114258f},{-0.702731133f,-0.111076236f,-0.702731133f}},
    {{8619.433593750f,15162.580078125f,948.035827637f},{0.061273288f,-0.996238530f,0.061273288f}},
    {{5094.267089844f,14052.660156250f,1307.464965820f},{0.668559730f,-0.325662136f,0.668559730f}},
    {{3363.938964844f,11891.679687500f,3453.308105469f},{0.604396284f,0.519047499f,0.604396284f}},
    {{2608.547119141f,11189.070312500f,7699.596191406f},{0.061109375f,0.996258616f,0.061109375f}},
    {{1135.520019531f,11533.690429688f,12954.250000000f},{0.000000000f,1.000000000f,0.000000000f}},
    {{-529.043579102f,12087.820312500f,16848.500000000f},{0.000000000f,1.000000000f,0.000000000f}},
};

struct LoopCurveSample {Vec3 position,forward,up,second;};
inline LoopCurveSample sampleLoopCurve(const LoopCameraPoint* points,unsigned edge,float t){
    const auto cubic=[&](Vec3 a,Vec3 b,Vec3 c,Vec3 d){
        const Vec3 linear=(c-a)*.5f;
        const Vec3 quadratic=a-b*2.5f+c*2.f-d*.5f;
        const Vec3 cube=(d-a)*.5f+(b-c)*1.5f;
        return LoopCurveSample{b+linear*t+quadratic*(t*t)+cube*(t*t*t),
            linear+quadratic*(2*t)+cube*(3*t*t),{},quadratic*2.f+cube*(6*t)};
    };
    auto sample=cubic(points[edge-1].position,points[edge].position,
        points[edge+1].position,points[edge+2].position);
    sample.up=cubic(points[edge-1].up,points[edge].up,
        points[edge+1].up,points[edge+2].up).position;
    return sample;
}

inline LoopCameraFrame dsRainbowLoopFrame(Vec3 position,unsigned nearestEnpt){
    const LoopCameraPoint* points=nullptr;
    unsigned count=0;
    // Whole-course 3D route ownership excludes the nearby crossing roads.
    if(nearestEnpt>=22&&nearestEnpt<=33){
        points=DsLoopFirst;count=sizeof(DsLoopFirst)/sizeof(DsLoopFirst[0]);
    }else if(nearestEnpt>=59&&nearestEnpt<=68){
        points=DsLoopSecond;count=sizeof(DsLoopSecond)/sizeof(DsLoopSecond[0]);
    }else return {};
    float bestDistance=3000.f*3000.f,bestT=0;
    unsigned bestEdge=0;
    LoopCurveSample best{};
    for(unsigned edge=1;edge+2<count;++edge){
        float t=0,distance=1e30f;
        for(unsigned step=0;step<=8;++step){
            const float candidate=float(step)/8.f;
            const Vec3 error=sampleLoopCurve(points,edge,candidate).position-position;
            if(dot(error,error)<distance){distance=dot(error,error);t=candidate;}
        }
        for(unsigned iteration=0;iteration<4;++iteration){
            const auto sample=sampleLoopCurve(points,edge,t);
            const Vec3 error=sample.position-position;
            const float divisor=dot(sample.forward,sample.forward)+dot(error,sample.second);
            if(std::fabs(divisor)<.001f)break;
            t=std::clamp(t-dot(error,sample.forward)/divisor,0.f,1.f);
        }
        const auto sample=sampleLoopCurve(points,edge,t);
        const Vec3 error=sample.position-position;
        if(dot(error,error)<bestDistance){
            bestDistance=dot(error,error);bestT=t;bestEdge=edge;best=sample;
        }
    }
    if(!bestEdge)return {};
    const float ramp=bestEdge==1?bestT:bestEdge+3==count?1.f-bestT:1.f;
    // Source road-edge samples extend2186 units from the centre curve.
    // Keep the whole road active, then fade beyond its outer margin.
    const float lateral=std::clamp((3000.f-std::sqrt(bestDistance))/500.f,0.f,1.f);
    const Vec3 forward=normalized(best.forward,{0,0,1});
    return {forward,normalized(tangent(best.up,forward)),
        ramp*ramp*(3.f-2.f*ramp)*lateral*lateral*(3.f-2.f*lateral)};
}
}
