#pragma once
#include <cstdint>

namespace mkw {
// RMCU Effects::Player::UpdateFromWheelCollision 8069d140..8069d16c:
// type bit 11 AND variant <= 3 selects the water-wheel effect. Variants
// 4..7 share moving-water physics but are dry moving road/asphalt.
inline constexpr bool movingWaterParticles(bool floor,std::uint32_t flags,unsigned variant){
    return floor&&(flags&(1u<<11))&&variant<=3;
}
}
