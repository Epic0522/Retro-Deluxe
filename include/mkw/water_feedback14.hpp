#pragma once
#include <mkw/water_feedback14_data.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
namespace mkw {
// Bounded presentation-only approximation for DS Wario Stadium's identified
// water mesh. KMP route proximity prevents a lower unrelated floor/tunnel at
// the same X/Z from acquiring the water effect. Never changes kart physics.
inline bool feedback14VisualWater(const char* content,float x,float y,float z,float& height){
 using namespace water_feedback14_data;
 if(std::strcmp(content,"rd_dx_84_0"))return false;
 bool nearRoute=false;
 for(unsigned i=1;i<sizeof(route)/sizeof(route[0]);++i){
  const auto& a=route[i-1];const auto& b=route[i];
  const float dx=b.x-a.x,dz=b.z-a.z,den=dx*dx+dz*dz;
  if(den<=0)continue;
  const float t=std::clamp(((x-a.x)*dx+(z-a.z)*dz)/den,0.f,1.f);
  const float px=a.x+dx*t,pz=a.z+dz*t,py=a.y+(b.y-a.y)*t;
  if((x-px)*(x-px)+(z-pz)*(z-pz)<=4000.f*4000.f&&std::fabs(y-py)<=1500.f){nearRoute=true;break;}
 }
 if(!nearRoute)return false;
 for(const auto& tri:triangles){
  const auto& a=tri[0];const auto& b=tri[1];const auto& c=tri[2];
  const float den=(b.z-c.z)*(a.x-c.x)+(c.x-b.x)*(a.z-c.z);
  if(std::fabs(den)<1e-4f)continue;
  const float u=((b.z-c.z)*(x-c.x)+(c.x-b.x)*(z-c.z))/den;
  const float v=((c.z-a.z)*(x-c.x)+(a.x-c.x)*(z-c.z))/den;
  if(u< -1e-5f||v< -1e-5f||u+v>1.f+1e-5f)continue;
  const float h=u*a.y+v*b.y+(1-u-v)*c.y;
  if(y<h&&y>=h-2600.f){height=h;return true;}
 }
 return false;
}
inline bool feedback14OriginalCourse(const char* content){
 static constexpr const char* stock[]={"rd_dx_6_0","rd_dx_9_0","rd_dx_27_0","rd_dx_29_0","rd_dx_31_0","rd_dx_32_0","rd_dx_37_0","rd_dx_51_0","rd_dx_57_0","rd_dx_61_0","rd_dx_63_0","rd_dx_67_0","rd_dx_73_0","rd_dx_76_0","rd_dx_77_0","rd_dx_85_0","rd_dx_88_0","rd_dx_89_0","rd_dx_90_0","rd_dx_91_0","rd_dx_92_0","rd_dx_93_0","rd_dx_94_0","rd_dx_95_0","rd_dx_96_0","rd_dx_97_0","rd_dx_98_0","rd_dx_99_0","rd_dx_100_0","rd_dx_101_0","rd_dx_102_0","rd_dx_103_0"};
 for(const char* key:stock)if(!std::strcmp(content,key))return true;
 return false;
}
inline bool feedback14NativeWater(const char* content,bool hasPsea,bool diving,bool hasPocha,float pochaHeight,float rearHeight){
 if(feedback14OriginalCourse(content))return false;
 return hasPsea?diving:(hasPocha&&rearHeight<pochaHeight);
}
// Source-pinned Shipyard roads reach 7114 units below the authored water.
// Lagoon uses this deeper band. Daisy MK7 aquarium reaches3467 below6120;
// its separate4096 band leaves other courses at their existing depth.
inline float feedback14WaterDepth(const char* content){
 return !std::strcmp(content,"rd_dx_113_1")||!std::strcmp(content,"rd_dx_106_0")?8000.f:
        // Plant Slide's covered pipe sits 4660 units below the WaterDive
        // plane; the two variants retain the same original route elevations.
        !std::strcmp(content,"rd_dx_112_0")||!std::strcmp(content,"rd_dx_112_1")?6050.f:
        !std::strcmp(content,"rd_dx_62_2")?4096.f:2600.f;
}
struct Feedback14WaterEdge {
 bool previous=false;
 bool update(bool submerged){const bool entered=submerged&&!previous;previous=submerged;return entered;}
};
}
