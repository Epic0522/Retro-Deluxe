#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <mkw/title_logo_assets.hpp>

namespace mkw::titleMusic {
// Overtune: 142 BPM. Both 128-beat passes are in one stream. The loop
// resumes at 4032 ms, so accents use positions in the file, not page age.
inline constexpr int bpm=142, openingBeat=4, glowAttackMs=35;
inline constexpr int beatMs(int beat){return (beat*60000+bpm/2)/bpm;}
// Open the picture with the first glow attack, over one sixteenth note.
inline constexpr float tubePower(int ms){
 constexpr int start=beatMs(openingBeat)-glowAttackMs;
 constexpr int duration=(15000+bpm/2)/bpm;
 return std::clamp(float(ms-start)/duration,0.f,1.f);
}
inline float promptFrame(int ms) {
 return float((ms*1LL*bpm)%60000)/2000.f; // original 30-frame pulse peaks at frame zero
}
inline float glow(int ms) {
 if(ms<0)return 0;
 // Opening hit, drum breaks, and the second pass's cannon break.
 for(int beat:{openingBeat,68,100,164,196,228}){
  const int age=ms-beatMs(beat);
  if(age>=-glowAttackMs&&age<900){
   if(age<0)return float(age+glowAttackMs)/glowAttackMs;
   const float t=std::max(0.f,float(age-55)/845.f);
   return 1.f-t*t*(3.f-2.f*t);
  }
 }
 return 0;
}
// Reserve the unused rows below the main mark in the existing 512px atlas.
// Each subtitle state gets its own halo. The regular colour art is untouched.
struct Cell {int x,y,w,h;};
inline Cell haloCell(int index){
 return index<0 ? Cell{200,468,200,42} : Cell{(index%14)*36,394+(index/14)*38,36,38};
}
inline constexpr float scale=.225f;
inline void prepareHalos(std::uint32_t* pixels){
 auto at=[&](int x,int y)->std::uint32_t&{
  const unsigned local=(x&1)|((y&1)<<1)|((x&2)<<1)|((y&2)<<2)|((x&4)<<2)|((y&4)<<3);
  return pixels[((y/8)*64+x/8)*64+local];
 };
 // Half-resolution coverage and two separable tent filters. Compute only
 // when the title texture loads, never during a pulse or a movie frame.
 auto make=[&](int index,float w,float h,const std::array<float,4>& uv){
  const Cell c=haloCell(index);
  const float sx=(uv[2]-uv[0])*512.f/(scale*w),sy=(uv[3]-uv[1])*512.f/(scale*h);
  const int left=int(uv[0]*512),top=int(uv[1]*512),right=int(uv[2]*512),bottom=int(uv[3]*512);
  for(int y=0;y<c.h;++y)for(int x=0;x<c.w;++x){
   const int u=left+int(std::floor((x*2+1-c.w+w*scale*.5f)*sx));
   const int v=top+int(std::floor((y*2+1-c.h+h*scale*.5f)*sy));
   unsigned sum=0;
   for(int j=v-1;j<=v+1;++j)for(int i=u-1;i<=u+1;++i)
    if(i>=left&&i<right&&j>=top&&j<bottom)sum+=at(i,j)&255;
   at(c.x+x,c.y+y)=sum/9;
  }
  // Use the spare RGB channels as scratch until the final RGBA write.
  auto blur=[&](int radius,int src,int dst,bool vertical){
   const int div=(radius+1)*(radius+1);
   for(int y=0;y<c.h;++y)for(int x=0;x<c.w;++x){
    int sum=0;
    for(int k=-radius;k<=radius;++k){
     const int i=x+(vertical?0:k),j=y+(vertical?k:0);
     if(i>=0&&i<c.w&&j>=0&&j<c.h)
      sum+=((at(c.x+i,c.y+j)>>src)&255)*(radius+1-std::abs(k));
    }
    at(c.x+x,c.y+y)|=std::uint32_t((sum+div/2)/div)<<dst;
   }
  };
  blur(1,0,8,false);blur(1,8,16,true);
  blur(5,16,24,false);
  for(int y=0;y<c.h;++y)for(int x=0;x<c.w;++x)at(c.x+x,c.y+y)&=0xffffff00u;
  blur(5,24,0,true);
  for(int y=0;y<c.h;++y)for(int x=0;x<c.w;++x){
   auto& p=at(c.x+x,c.y+y);
   const unsigned alpha=std::min<std::uint32_t>(255u,((p>>16)&255)*2+(p&255)*3/2);
   p=0xfff1cd00u|alpha;
  }
 };
 make(-1,UiTitleMainBox[2],UiTitleMainBox[3],UiTitleMainUv);
 for(unsigned i=0;i<std::size(UiTitleLetters);++i){
  const auto& l=UiTitleLetters[i];
  for(int j=0;j<3;++j)make(int(i)*3+j,l.w,l.h,l.uv[j]);
 }
}
}
