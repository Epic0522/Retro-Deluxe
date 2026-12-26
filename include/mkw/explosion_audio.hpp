#pragma once
#include <cstdint>
#include <atomic>
namespace mkw::snd {
// Dad-requested mix adjustment, over the authored sound/sequence parameters.
// Bob-omb, Blue Shell, shared echo, highway bomb car and Bowser fireball.
inline constexpr bool explosionSound(std::uint32_t id){
 return id==0x105||id==0x106||id==0x109||id==0x210||id==0x2ee;
}
// The scene thread selects the mix. The audio thread reads it for both
// spatial attenuation and final gain (including the non-spatial echo).
inline std::atomic<bool> meltdownMix{false};
// RaceRSARPlayer spin, decide and miss, then global thunder and shock loop.
// Grow (0x116) is shared with Bullet Bill. Thunder Cloud has a separate strike.
inline float rouletteLightningGain(std::uint32_t id){
 if((id>=0xe2&&id<=0xe4)||id==0x114||id==0x117)
  return meltdownMix.load(std::memory_order_relaxed)?.45f:1.f;
 return 1.f;
}
inline bool boostedExplosion(std::uint32_t id){
 return explosionSound(id)&&!meltdownMix.load(std::memory_order_relaxed);
}
inline constexpr float ExplosionGain=1.8f,ExplosionFullDistance=3000.f,ExplosionUnitDistance=4000.f;
inline float explosionGain(std::uint32_t id){
 return !explosionSound(id)?1.f:boostedExplosion(id)?ExplosionGain:.45f;
}
}
