#pragma once
#include <cmath>
#include <cstdint>
#include <mkw/retail_lighting.hpp>
namespace mkw::waterSunProjection {
// Authored, source-pinned water only; never apply to generic mode34.
inline constexpr uint32_t Marker=0x53554e31u;
// Treat the selected directional light as an infinitely distant sun and
// reflect its direction about a horizontal water plane. This is a requested
// visual approximation: the source PROJECTION map names no light.
inline bool offset(const CourseLighting* course,const float view[3][3],const float projection[4][4],float horizontalSign,const float srt[6],float out[6]){
 for(int i=0;i<6;++i)out[i]=srt[i];
 if(!course)return false;
 for(const auto& l:course->lights){
  if(!(l.flags&1)||l.space!=0||l.type!=1)continue;
  const float x=l.direction[0],y=l.direction[1],z=l.direction[2];
  const float n=std::sqrt(x*x+y*y+z*z);
  if(!(n>1e-6f)||y/n>=-.25f)continue;
  // Incoming light is (x,y,z); viewer-to-reflection direction is
  // (-x,y,-z), mirrored about the horizontal surface normal.
  const float world[3]={-x/n,y/n,-z/n};float eye[4]={0,0,0,0};
  for(int r=0;r<3;++r)for(int c=0;c<3;++c)eye[r]+=view[r][c]*world[c];
  float clip[4]={};for(int r=0;r<4;++r)for(int c=0;c<4;++c)clip[r]+=projection[r][c]*eye[c];
  if(!(clip[3]>1e-5f)){out[2]+=64.f;out[5]+=64.f;return true;}
  const float u=.5f*(horizontalSign*clip[1]/clip[3]+1.f);
  const float t=.5f*(-clip[0]/clip[3]+1.f);
  out[2]+=.5f-(srt[0]*u+srt[1]*t+srt[2]);
  out[5]+=.5f-(srt[3]*u+srt[4]*t+srt[5]);
  return true;
 }
 return false;
}
}
