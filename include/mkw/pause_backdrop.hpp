#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace mkw::pauseBackdrop {
inline constexpr int ScreenWidth=400,ScreenHeight=240;
inline constexpr int Width=ScreenWidth/2,Height=ScreenHeight/2;
inline constexpr int TextureWidth=256,TextureHeight=128;
inline constexpr std::size_t FrameBytes=ScreenWidth*ScreenHeight*3;
inline constexpr std::size_t ScratchBytes=2*Width*Height*3;
inline constexpr std::size_t TextureBytes=TextureWidth*TextureHeight*4;

// Box-filter the 2x downsample, then run a separable binomial blur once.
// The padded texels duplicate the edge for bilinear samples at the LCD border.
inline void blur(const std::uint8_t* frame,std::uint8_t* scratch,std::uint8_t* rgba){
 auto* horizontal=scratch+Width*Height*3;
 for(int y=0;y<Height;++y)for(int x=0;x<Width;++x){
  const auto* in=frame+3*(2*y*ScreenWidth+2*x);
  auto* out=scratch+3*(y*Width+x);
  for(int c=0;c<3;++c)out[c]=(in[c]+in[c+3]+in[c+3*ScreenWidth]+in[c+3*ScreenWidth+3]+2)/4;
 }
 constexpr int weights[]={1,4,6,4,1};
 constexpr int stride=2;
 for(int y=0;y<Height;++y)for(int x=0;x<Width;++x){
  unsigned sum[3]{};
  for(int tap=0;tap<5;++tap){
   const auto* in=scratch+3*(y*Width+std::clamp(x+(tap-2)*stride,0,Width-1));
   for(int c=0;c<3;++c)sum[c]+=in[c]*weights[tap];
  }
  for(int c=0;c<3;++c)horizontal[3*(y*Width+x)+c]=(sum[c]+8)/16;
 }
 for(int y=0;y<Height;++y){
  auto* row=rgba+4*(y*TextureWidth);
  for(int x=0;x<Width;++x){
   unsigned sum[3]{};
   for(int tap=0;tap<5;++tap){
    const auto* in=horizontal+3*(std::clamp(y+(tap-2)*stride,0,Height-1)*Width+x);
    for(int c=0;c<3;++c)sum[c]+=in[c]*weights[tap];
   }
   for(int c=0;c<3;++c)row[4*x+c]=(sum[c]+8)/16;
   row[4*x+3]=255;
  }
  for(int x=Width;x<TextureWidth;++x)std::copy_n(row+4*(Width-1),4,row+4*x);
 }
 const auto* last=rgba+4*(Height-1)*TextureWidth;
 for(int y=Height;y<TextureHeight;++y)std::copy_n(last,4*TextureWidth,rgba+4*y*TextureWidth);
}
}
