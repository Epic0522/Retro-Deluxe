#pragma once
#include <mkw/item_mode.hpp>
#include <mkw/sound_ids.hpp>
#include <atomic>

namespace mkw::snd {
// Set at race load. The course volume manager and the final voice mixer
// read the same policy, including the spatial copies of these two sounds.
inline std::atomic<bool> overlayPowerThemes{false};
inline void setPowerThemeMode(unsigned itemMode,bool battle){
 overlayPowerThemes.store(!battle&&autoRefillMode(itemMode),std::memory_order_relaxed);
}
inline float powerCourseVolume(){
 return overlayPowerThemes.load(std::memory_order_relaxed)?1.f:.01f;
}
inline float powerThemeGain(std::uint32_t sound){
 if(sound!=id::SE_ITM_STAR_STATE&&sound!=id::SE_ITM_BIG_KINOKO_STATE)return 1.f;
 return overlayPowerThemes.load(std::memory_order_relaxed)?.60f:1.f;
}
// Local play retains normal nearby kart sounds. While watching another
// kart, its Star/Mega are on the global slot and its Bullet on the kart.
inline constexpr bool audibleBullet(unsigned viewed,unsigned kart){
 return viewed==0||kart==viewed;
}
}
