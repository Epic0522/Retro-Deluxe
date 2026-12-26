#pragma once
#include <array>
#include <cstdint>
namespace mkw {
inline constexpr unsigned FeverItemMode=4;
inline constexpr unsigned ItemSwitchMode=5;
inline constexpr unsigned MeltdownItemMode=6;
inline constexpr bool autoRefillMode(unsigned mode){
    return mode==FeverItemMode||mode==MeltdownItemMode;
}
inline constexpr unsigned SwitchItemCount=20;
inline constexpr std::uint32_t AllSwitchItems=(1u<<SwitchItemCount)-1;
inline constexpr unsigned FeverRescueFrames=180;
inline constexpr std::array<unsigned,5> VsItemModes{0,1,ItemSwitchMode,FeverItemMode,MeltdownItemMode};
inline constexpr std::array<const char*,5> VsItemLabels{"Normal","Aggressive","Item Switch","Fever","Meltdown"};
inline constexpr unsigned vsItemIndex(unsigned mode){
 for(unsigned i=0;i<VsItemModes.size();++i)if(VsItemModes[i]==mode)return i;
 return 0;
}
}
