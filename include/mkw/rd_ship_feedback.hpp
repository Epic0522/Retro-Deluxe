#pragma once
#include <cstdint>
#include <cstring>
namespace mkw::shipFeedback {
inline constexpr uint32_t MeanWaterGlow=0x40000000u;
// DX8.1 Shipyard ef_prj_glow, 64x64 I8: sum(channel)=251465.
// Replace its spatial highlight by its mean, retaining the authored
// P + lerp(C0,P,wave) equation instead of substituting a white endpoint.
inline uint32_t meanWaterEndpoint(uint32_t base){
 uint32_t result=0;
 for(unsigned i=0;i<3;++i){const unsigned c=(base>>(8*i))&255u;
  const unsigned p=unsigned(float(c)+float(255-c)*(251465.f/(4096.f*255.f))+.5f);
  result|=p<<(8*i);
 }
 return result;
}
template<class Submesh> void applyWater(const char* content,Submesh& s){
 if(std::strcmp(content,"rd_dx_113_1")||s.menuReflection!=11||s.texture!=7||s.secondary!=5||
    (s.constant&0xffffffu)!=0x261a00u)return;
 // Keep reflectionConstant: it indexes this mesh's WIN2 indirect wave field.
 s.reflectionAdd=MeanWaterGlow|meanWaterEndpoint(s.constant);
}
}
