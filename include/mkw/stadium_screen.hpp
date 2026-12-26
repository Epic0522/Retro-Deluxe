#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
namespace mkw::stadium {
inline bool neoBowserCity(const char* content){return !std::strcmp(content,"rd_dx_114_0");}
inline bool dkMonitorUsesSecondaryUv(const char* content){
 return !std::strcmp(content,"rd_dx_20_1")||!std::strcmp(content,"rd_dx_200_1");
}
inline bool warioStadiumOriginal(const char* content){return !std::strcmp(content,"rd_dx_28_1");}
inline bool courseEnabled(unsigned native,const char* content){return native==18||native==6||native==35||neoBowserCity(content)||dkMonitorUsesSecondaryUv(content);}
inline int objectTexture(unsigned native,const char* content,const char* resource,const char* name){
 if(std::strcmp(resource,name))return -1;
 // Neo's wl_screen1 material binds map0/global5 as its forwarded primary.
 // The live image is GX map3/global1, not a primary-bound shape. Match the
 // actual display polygon, then replace its opaque map3 branch at draw time.
 if(neoBowserCity(content)&&!std::strcmp(resource,"WLscreenGC"))return 5;
 if(dkMonitorUsesSecondaryUv(content)&&!std::strcmp(resource,"dkmonitor"))return 4;
 if(warioStadiumOriginal(content)&&!std::strcmp(resource,"dkmonitor"))return 2;
 if(native==18&&!std::strcmp(resource,"WLscreenGC"))return 0;
 if(native==6&&!std::strcmp(resource,"dkmonitor"))return 3;
 if(native==35&&!std::strcmp(resource,"fks_screen_wii"))return 2;
 return -1;
}
// Retail EFB 608x456: WLscreenGC copies (152,184,304,228).
// On a 400x240 LCD this is (100,184*10/19,200,120).
inline constexpr unsigned CaptureX=100,CaptureY=96,CaptureWidth=200,CaptureHeight=120;
inline constexpr unsigned TextureWidth=128,TextureHeight=256;
struct Uv {float u,v;};
inline constexpr Uv displayUv(float u,float v){return {v*CaptureHeight/TextureWidth,(1.f-u)*CaptureWidth/TextureHeight};}
}
