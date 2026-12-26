#pragma once
#include <mkw/stadium_screen.hpp>
#include <algorithm>
#include <limits>
namespace mkw::stadium {
// The screenshot's three large boards are course/ID175/mt_dummy, whose
// forwarded primary is TV_dots/global27. WLscreenGC is a different object.
// Derive the capture UV transform from the loaded, source-authored panel
// coordinates; do not keep its animated TV-dot tiling or guess a unit square.
template<class Model> bool bindNeoCoursePanel(Model& model,const char* content){
 if(!neoBowserCity(content))return false;
 unsigned count=0;float loU=std::numeric_limits<float>::max(),loV=loU,hiU=-loU,hiV=-loU;
 for(const auto& s:model.submeshes)if(s.texture==27){
  count+=s.count;
  for(unsigned k=s.first;k<s.first+s.count;++k){
   const auto& v=model.vertices[model.indices[k]];
   loU=std::min(loU,v.uv[0]);hiU=std::max(hiU,v.uv[0]);
   loV=std::min(loV,v.uv[1]);hiV=std::max(hiV,v.uv[1]);
  }
 }
 if(count!=18||!(hiU>loU&&hiV>loV))return false;
 model.stadiumTexture=27;model.stadiumCoursePanel=true;
 const float du=float(CaptureHeight)/TextureWidth/(hiU-loU);
 const float dv=-float(CaptureWidth)/TextureHeight/(hiV-loV);
 model.stadiumPanelUv[0]=du;model.stadiumPanelUv[1]=0;model.stadiumPanelUv[2]=-loU*du;
 model.stadiumPanelUv[3]=0;model.stadiumPanelUv[4]=dv;model.stadiumPanelUv[5]=float(CaptureWidth)/TextureHeight-loV*dv;
 return true;
}
}
