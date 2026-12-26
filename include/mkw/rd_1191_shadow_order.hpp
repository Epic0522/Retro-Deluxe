#pragma once
#include <cstdint>
#include <cstring>
namespace mkw::rr1191ShadowOrder {
// Source-pinned depth-writing translucent road shapes; retain authored
// blend/depth but submit before native volume shadows. The content key and
// exact original index ranges keep this policy out of stock/other variants.
inline bool earlyRoad(const char* content,uint32_t indexCount,uint32_t first,uint32_t count,uint32_t flags){
 constexpr uint32_t stateMask=(1u<<31)|(1u<<24)|(1u<<23)|64u|2u;
 constexpr uint32_t wanted=(1u<<31)|(1u<<24)|(1u<<23)|2u;
 if(!content||(flags&stateMask)!=wanted)return false;
 if(!std::strcmp(content,"rd_dx_87_1")&&indexCount==6114){
  // Original DrawOpa arrow/road shapes. Cooked alpha blending must still
  // precede the opponents' shared stencil-shadow resolve.
  return (first==4128&&count==1164)||(first>=5292&&first+count<=6114);
 }
 return !std::strcmp(content,"rd_dx_119_1")&&indexCount==31803&&
        ((first==24225&&count==7206)||(first==31431&&count==372));
}
inline bool selected(const char* content,uint32_t indexCount,uint32_t first,uint32_t count,uint32_t flags,uint32_t lighting,bool transparent,bool overlay){
 if(earlyRoad(content,indexCount,first,count,flags))return transparent&&overlay;
 const bool authoredEarly=lighting&((1u<<26)|(1u<<27));
 if(authoredEarly)return transparent&&overlay;
 const bool sourceOverlay=lighting&((1u<<23)|(1u<<25));
 return bool(flags&2)==transparent&&(!transparent||sourceOverlay==overlay);
}
}
