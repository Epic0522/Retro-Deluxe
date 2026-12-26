#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <bit>
#include <cmath>
namespace mkw {
// EGG DrawPathDOF::Calc, USA8021eba0..8021ee1c. Keep separate float
// operations: native rounding at each instruction matters around clipping.
struct DofMaskDepths {float center,near,far;};
inline float nativeDofDepth(float distance,float near,float far){
 const float z=std::min(-distance,-.000001f);
 const float w=-z,span=far-near;
 const float nf=far*near/span;
 const float zn=z*-near/span;
 return std::clamp(1.f+(zn-nf)/w,0.f,1.f);
}
inline DofMaskDepths nativeDofMaskDepths(float focus,float range,float near,float far){
 const float center=nativeDofDepth(focus,near,far);
 const float half=range*.5f;
 const float first=nativeDofDepth(focus-half,near,far);
 const float last=nativeDofDepth(focus+half,near,far);
 return {center,first,std::max(last,first+.000001f)};
}
// Original table construction USA8023743c..802376ec and ColorLerp
// USA80234c58. Near is G/A, far is R. The centre has two zero texels.
inline constexpr uint32_t nativeDofMaskColour(float weight,bool near){
 const auto value=uint32_t(255.f*weight);
 return near?(value<<16)|value:value<<24;
}
inline constexpr uint32_t nativeDofMaskTexel(unsigned curve,unsigned x){
 const bool near=x<32;
 const unsigned index=near?x:63-x;
 float weight=1.f-float(index)/31.f;
 if(curve)weight=weight*weight;
 if(curve==2)weight=weight*weight;
 return nativeDofMaskColour(weight,near);
}
inline constexpr uint32_t nativeDofMask2dTexel(unsigned x,unsigned y){
 const bool near=x<32;
 const unsigned index=near?31-x:x-32;
 const float row=1.f-float(y)/64.f;
 float weight=std::clamp((float(index)/32.f)/row,0.f,1.f);
 weight=weight*weight;weight=weight*weight;
 return nativeDofMaskColour(weight,near);
}
struct DofFogRegisters {
 uint32_t a,b,shift,c;
 std::array<uint32_t,5> bp()const{return {0xee000000u|a,0xef000000u|b,0xf0000000u|shift,0xf1400000u|c,0xf200003fu};}
};
// GXSetFog perspective-linear setup, USA801722b0..8017242c. The unusual
// 8388638 coefficient is in the original SDA2; do not replace it by2^23.
inline DofFogRegisters nativeDofFogRegisters(float start,float end,float near,float far){
 float a=0,b=.5f,c=0;
 if(far!=near&&end!=start){
  const float clip=far-near,width=end-start;
  const float nf=far*near;
  b=far/clip;a=nf/(clip*width);c=start/width;
 }
 unsigned exponent=0;
 while(b>1.f){b*=.5f;++exponent;}
 // Valid perspective cameras have far>near>0 and therefore b>=.5.
 const unsigned shift=exponent+1;
 a/=float(1u<<shift);
 return {(std::bit_cast<uint32_t>(a)>>12)&0xfffffu,uint32_t(8388638.f*b)&0xffffffu,shift,(std::bit_cast<uint32_t>(c)>>12)&0xfffffu};
}
inline unsigned nativeDofFogBlue(const DofFogRegisters& p,uint32_t normalZ){
 const float a=std::bit_cast<float>(p.a<<12),c=std::bit_cast<float>(p.c<<12);
 const float divisor=float(p.b-(normalZ>>p.shift));
 const float fog=std::clamp((a*16777216.f)/divisor-c,0.f,1.f);
 const unsigned factor=unsigned(std::round(fog*256.f));
 return (63u*factor)>>8;
}
// RGB8 blue's low6 bits become alpha after the original switch back to
// RGBA6. CTF_A8 expands that alpha; the mask's indirect matrix maps it to
// the64-texel ramp with a quarter-texel step and7-bit linear interpolation.
inline unsigned nativeDofFarAlpha(unsigned blue,unsigned curve,unsigned alpha){
 const unsigned alpha8=(blue<<2)|(blue>>4);
 const int fixed=int(alpha8*32)-64;
 const int base=fixed>=0?fixed/128:-1;
 const unsigned fraction=unsigned(fixed)&127;
 const auto red=[&](int index){return nativeDofMaskTexel(curve,unsigned(std::clamp(index,0,63)))>>24;};
 const unsigned r=(red(base)*(128-fraction)+red(base+1)*fraction)>>7;
 const unsigned result=(r*(alpha+(alpha>>7))+128)>>8;
 // The alpha-only pass is stored in RGBA6 before the final RGBA8 copy.
 const unsigned a6=result>>2;
 return (a6<<2)|(a6>>4);
}
struct DofMaskPlane {uint32_t normalZ;unsigned alpha;};
struct DofMaskPlanes {std::array<DofMaskPlane,63> planes{};unsigned count=0;};
// The native fog/reinterpret/indirect path has only64 possible values.
// Reproduce its exact steps with read-only depth comparisons, avoiding a
// CPU depth readback or an approximation by a continuous blur ramp.
inline DofMaskPlanes nativeDofMaskPlanes(const DofFogRegisters& fog,unsigned curve,unsigned alpha){
 DofMaskPlanes out;unsigned previous=0;
 for(unsigned blue=1;blue<64;++blue){
  const unsigned value=nativeDofFarAlpha(blue,curve,alpha);
  if(value==previous)continue;
  uint32_t lo=0,hi=0xffffffu;
  while(lo<hi){const uint32_t mid=lo+(hi-lo)/2;if(nativeDofFogBlue(fog,mid)>=blue)hi=mid;else lo=mid+1;}
  if(nativeDofFogBlue(fog,lo)<blue)continue;
  out.planes[out.count++]={lo,value};previous=value;
 }
 return out;
}
}
