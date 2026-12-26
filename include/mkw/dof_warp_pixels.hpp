#pragma once
#include <mkw/retail_dof_warp.hpp>
#include <mkw/course_dof_warp.hpp>
namespace mkw {
struct DofWarpVertex {std::int16_t x,y;float u,v;};
static_assert(sizeof(DofWarpVertex)==12);
inline constexpr unsigned DofWarpWidth=400,DofWarpHeight=240;
inline constexpr unsigned DofWarpPixels=DofWarpWidth*DofWarpHeight;
// PICA has no fragment-dependent texture read. Supply one sample per actual
// output pixel, then emit a one-pixel quad with constant UV on all corners.
// GX filtering, signed offsets and authored noise are preserved in this CPU
// model; PICA raster precision/filtering and frame cost need target acceptance.
inline void buildDofWarpPixels(DofWarpVertex* out,const CourseDofWarp& p,float phaseU,float phaseV){
    std::array<int,DofWarpWidth> s,baseS;
    std::array<int,DofWarpHeight> t,baseT;
    for(unsigned x=0;x<DofWarpWidth;++x){
        const float u=(float(x)+.5f)/float(DofWarpWidth),scaled=u*p.scaleU;
        s[x]=int((scaled+phaseU)*4096.f);baseS[x]=int(u*(304.f*128.f));
    }
    for(unsigned y=0;y<DofWarpHeight;++y){
        const float v=(float(y)+.5f)/float(DofWarpHeight),scaled=v*p.scaleV;
        t[y]=int((scaled+phaseV)*4096.f);baseT[y]=int(v*(228.f*128.f));
    }
    const int cu=nativeDofWarpCoefficient(nativeDofWarpAmplitude(p.amplitudeU,304,608));
    const int cv=nativeDofWarpCoefficient(nativeDofWarpAmplitude(p.amplitudeV,228,456));
    for(unsigned y=0;y<DofWarpHeight;++y)for(unsigned x=0;x<DofWarpWidth;++x){
        const auto sample=nativeDofWarpSample(DofWarpIA8,s[x],t[y]);
        const int ds=nativeDofWarpOffset(cu,sample.alpha),dt=nativeDofWarpOffset(cv,sample.intensity);
        *out++={std::int16_t(x),std::int16_t(y),1.f-float(baseT[y]+dt)/(228.f*128.f),1.f-float(baseS[x]+ds)/(304.f*128.f)};
    }
}
}
