#pragma once
#include <array>
#include <cstdint>

namespace mkw {
// EGG::PostEffectDOF, USA 8021eb28..eb9c. The caller supplies one native
// animation tick. Crossing a bound discards overshoot; this is not modulo.
struct RetailDofWarpPhase {
    float u=0.f,v=0.f;
    void step(float speedU,float speedV) {
        u+=speedU;v+=speedV;
        if(u < -1.f)u=1.f;else if(u > 1.f)u=-1.f;
        if(v < -1.f)v=1.f;else if(v > 1.f)v=-1.f;
    }
};

// 802201bc..20254 truncates each Screen extent to uint16 before calculating
// capturedExtent / screenExtent, and multiplies the authored amplitude last.
inline float nativeDofWarpAmplitude(float amplitude,unsigned captured,float screen) {
    const auto extent=std::uint16_t(std::int32_t(screen));
    const float ratio=float(std::uint16_t(captured))/float(extent);
    return amplitude*ratio;
}

// GXSetIndTexMtx (80171774..718c4): float32*1024, truncate toward zero,
// signed11 coefficient. The native DOF matrix is diagonal, exponent -6.
inline int nativeDofWarpCoefficient(float amplitude) {
    const int packed=std::int32_t(amplitude*1024.f)&2047;
    return packed>=1024?packed-2048:packed;
}
inline std::array<std::uint32_t,3> nativeDofWarpMatrix(float u,float v) {
    constexpr unsigned scale=11; // -6 + GX's exponent bias17
    return {0x06000000u|(std::uint32_t(nativeDofWarpCoefficient(u))&2047)|((scale&3)<<22),
            0x07000000u|((std::uint32_t(nativeDofWarpCoefficient(v))&2047)<<11)|(((scale>>2)&3)<<22),
            0x08000000u|(((scale>>4)&3)<<22)};
}
// GXSetTevIndWarp(0,0,true,false,1): ITF8, biasSTU, no coordinate wrap,
// matrix1, no previous-stage addition or original-LOD selection.
inline constexpr std::uint32_t NativeDofWarpTev=0x10000270u;

// Indirect texture channels are ABG, not RGB: IA8's alpha drives S and
// intensity drives T. Offsets are in 1/128 captured-image texel units.
// An explicit arithmetic shift keeps the negative fixed-point rule portable.
inline int nativeDofWarpShift(int value,unsigned bits) {
    const int divisor=1<<bits;
    return value>=0?value/divisor:-int((std::uint32_t(-value)+divisor-1)/divisor);
}
inline int nativeDofWarpOffset(int coefficient,unsigned sample) {
    return nativeDofWarpShift(nativeDofWarpShift(coefficient*(int(sample)-128),3),6);
}

struct DofWarpSample {unsigned intensity,alpha;};
// GX linear IA8, one 32x32 mip, repeat S/T. Coordinates are already in
// native 1/128-texel units. Half a texel is subtracted before interpolation.
inline DofWarpSample nativeDofWarpSample(const std::uint8_t* ia8,int s,int t) {
    const int x=nativeDofWarpShift(s-64,7),y=nativeDofWarpShift(t-64,7);
    const unsigned fx=unsigned(s-64)&127,fy=unsigned(t-64)&127;
    const auto texel=[&](int tx,int ty,unsigned channel) {
        return unsigned(ia8[((unsigned(ty)&31)*32+(unsigned(tx)&31))*2+channel]);
    };
    const auto sample=[&](unsigned channel) {
        return (texel(x,y,channel)*(128-fx)*(128-fy)+
                texel(x+1,y,channel)*fx*(128-fy)+
                texel(x,y+1,channel)*(128-fx)*fy+
                texel(x+1,y+1,channel)*fx*fy)>>14;
    };
    return {sample(0),sample(1)};
}
}
