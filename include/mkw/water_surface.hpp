#pragma once
#include <mkw/asset_pack.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>
namespace mkw {
// Presentation only. Source-pinned, per-course triangles and ENPH-connected
// route segments; the data is loaded for the current course, not globally.
class WaterSurface {
 struct Point {float x,y,z;};
 struct Triangle {Point a,b,c;};
 struct Segment {Point a,b;};
 std::vector<Triangle> triangles_;
 std::vector<Segment> segments_;
 bool squeakyCleanBath_=false;
 float contactMargin_=0.f;
 // Optional bound for a specific authored water layer, in addition to the
 // ordinary route/depth checks. The other layers keep their original limit.
 struct DeepLayer {float low=1.f,high=0.f,maxDepth=0.f;};
 DeepLayer deepLayer_{};
 void clear(){std::vector<Triangle>().swap(triangles_);std::vector<Segment>().swap(segments_);squeakyCleanBath_=false;contactMargin_=0.f;deepLayer_={};}
public:
 bool decode(const std::vector<uint8_t>& bytes,const char* content=""){
  clear();
  if(bytes.size()<12||std::memcmp(bytes.data(),"WTR1",4))return false;
  uint32_t nt=0,ns=0;std::memcpy(&nt,bytes.data()+4,4);std::memcpy(&ns,bytes.data()+8,4);
  if(nt>12000||ns>4096||bytes.size()!=12+size_t(nt)*36+size_t(ns)*24)return false;
  std::vector<Triangle> t(nt);std::vector<Segment> s(ns);
  std::memcpy(t.data(),bytes.data()+12,size_t(nt)*36);
  std::memcpy(s.data(),bytes.data()+12+size_t(nt)*36,size_t(ns)*24);
  auto valid=[](const Point& p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);};
  for(auto& v:t)if(!valid(v.a)||!valid(v.b)||!valid(v.c))return false;
  for(auto& v:s)if(!valid(v.a)||!valid(v.b))return false;
  triangles_=std::move(t);segments_=std::move(s);
  squeakyCleanBath_=std::strcmp(content,"rd_dx_147_0")==0;
  // These authored SW2 water meshes coincide with, or sit just below,
  // the driveable floor. Use the measured contact band for wheel sampling.
  if(!std::strcmp(content,"rd_dx_149_2")||!std::strcmp(content,"rd_dx_204_0"))contactMargin_=128.f;
  else if(!std::strcmp(content,"rd_dx_159_0"))contactMargin_=32.f;
  else if(!std::strcmp(content,"rd_dx_205_0"))contactMargin_=192.f;
  else if(!std::strcmp(content,"rd_dx_208_1"))contactMargin_=106.f;
  if(!std::strcmp(content,"rd_dx_121_0"))
   deepLayer_={23387.f,23389.f,5056.f}; // Water Park: main pool, 4917 measured.
  else if(!std::strcmp(content,"rd_dx_129_0")||!std::strcmp(content,"rd_dx_129_1"))
   deepLayer_={6779.f,6780.f,5000.f}; // Dolphin Shoals: 4816 measured at the eel-side floor.
  else if(!std::strcmp(content,"rd_dx_41_2"))
   deepLayer_={19615.f,19617.f,9568.f}; // Boo Lake MK8DX: lake bottom, 9336 measured.
  else if(!std::strcmp(content,"rd_dx_176_0")||!std::strcmp(content,"rd_dx_176_1")||
          !std::strcmp(content,"rd_dx_176_2")||!std::strcmp(content,"rd_dx_176_3"))
   deepLayer_={10796.f,10798.f,9472.f}; // The four Cove routes share the dive plane.
  else if(!std::strcmp(content,"rd_dx_106_1"))
   deepLayer_={15184.f,15186.f,3008.f}; // Cheep Cheep Lagoon: alternate basin.
  else if(!std::strcmp(content,"rd_dx_146_0"))
   deepLayer_={16556.f,17239.f,2784.f}; // Yoshi's Island: authored wavy surface.
  return true;
 }
 bool load(const char* content){
  clear();char path[128];std::snprintf(path,sizeof path,"models/%s_water.bin",content);
  std::vector<uint8_t> bytes;
  if(!pack::read(path,bytes)){
   if(FILE* f=std::fopen(path,"rb")){
    std::fseek(f,0,SEEK_END);long n=std::ftell(f);std::rewind(f);
    if(n>0&&n<1024*1024){bytes.resize(size_t(n));if(std::fread(bytes.data(),1,bytes.size(),f)!=bytes.size())bytes.clear();}
    std::fclose(f);
   }
  }
  return decode(bytes,content);
 }
 bool hasWater() const {return !triangles_.empty();}
 bool below(float x,float y,float z,float& height,float maxDepth=2600.f,
            bool wheelContact=true,float minimumSurface=-std::numeric_limits<float>::infinity()) const {
  // The bath's authored surface is at 10216 and its route runs through
  // solid floor over 8300 units below it. Other layers keep the normal band.
  const bool bathColumn=squeakyCleanBath_&&x>=-49930.f&&x<=-11300.f&&
                       z>=-55905.f&&z<=-31078.f&&y>=900.f&&y<10218.f;
  bool nearRoute=false,nearBathRoute=false;
  for(const auto& s:segments_){const float dx=s.b.x-s.a.x,dz=s.b.z-s.a.z,den=dx*dx+dz*dz;if(den<=0)continue;
   const float t=std::clamp(((x-s.a.x)*dx+(z-s.a.z)*dz)/den,0.f,1.f);
   const float px=s.a.x+dx*t,pz=s.a.z+dz*t,py=s.a.y+(s.b.y-s.a.y)*t;
   if((x-px)*(x-px)+(z-pz)*(z-pz)>4000.f*4000.f)continue;
   const float routeGap=std::fabs(y-py);
   if(routeGap<=1500.f){nearRoute=true;break;}
   // Keep the same bath column wet from the surface down to the floor.
   nearBathRoute|=bathColumn&&py>=900.f&&py<10218.f;
  }
  if(!nearRoute&&!nearBathRoute)return false;
  bool found=false;float closest=0;
  for(const auto& t:triangles_){const auto&a=t.a;const auto&b=t.b;const auto&c=t.c;
   const float den=(b.z-c.z)*(a.x-c.x)+(c.x-b.x)*(a.z-c.z);if(std::fabs(den)<1e-4f)continue;
   const float u=((b.z-c.z)*(x-c.x)+(c.x-b.x)*(z-c.z))/den;
   const float v=((c.z-a.z)*(x-c.x)+(a.x-c.x)*(z-c.z))/den;
   if(u< -1e-5f||v< -1e-5f||u+v>1.f+1e-5f)continue;
   const float h=u*a.y+v*b.y+(1-u-v)*c.y;
   const bool inBath=bathColumn&&std::fabs(h-10216.f)<2.f;
   const bool withinDepth=inBath||(nearRoute&&(y>=h-maxDepth||
       (h>=deepLayer_.low&&h<=deepLayer_.high&&y>=h-deepLayer_.maxDepth)));
   if(h>minimumSurface&&y<h+(wheelContact?contactMargin_:0.f)&&withinDepth&&(!found||h<closest)){found=true;closest=h;}
  }
  if(found)height=closest;return found;
 }
 // A source pocha's Y is not a world-wide water volume. Require an actual
 // local water triangle at this wheel and the same authored water layer.
 bool belowPocha(float x,float y,float z,float expectedHeight,float& height,float maxDepth=2600.f) const {
  float surface=0;
  if(!(y<expectedHeight)||!below(x,y,z,surface,maxDepth)||std::fabs(surface-expectedHeight)>256.f)return false;
  height=surface;return true;
 }
};
}
