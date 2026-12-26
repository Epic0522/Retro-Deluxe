#pragma once
#include <algorithm>
#include <cstdint>

namespace mkw {
constexpr float objectDrawDistance(const std::uint8_t* flow) {
    if(!flow)return 0;
    const unsigned mode=unsigned(flow[2])<<8|flow[3];
    const int distance=std::int16_t(unsigned(flow[6])<<8|flow[7]);
    switch(mode){
    case 1:case 2:case 8:case 9:case 10:case 11:
        return float(std::max(distance,0))*10.f;
    default:
        return 0.f;
    }
}
constexpr float objectDrawDistanceScale(float fovy) {
    return std::clamp(fovy,1.f,55.f)/55.f;
}
}
