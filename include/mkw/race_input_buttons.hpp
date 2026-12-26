#pragma once
namespace mkw {
// A held drift needs throttle even during braking, just like manual A+B+R.
inline constexpr bool raceThrottle(bool automatic,bool physicalA,bool brake,bool hop){
 return automatic?(!brake||hop):physicalA;
}
// Retail R supplies brake+drift actions. 200cc brake drifting and straight
// Charge Jump input distinguish a physical B press from R's legacy brake.
inline constexpr unsigned raceInputButtons(bool accelerate,bool brake,bool item,bool hop,bool separateBrake){
 return (accelerate?1u:0u)|(brake?2u:0u)|(item?4u:0u)|
  (hop?(accelerate?(separateBrake?8u:10u):2u):0u);
}
}
