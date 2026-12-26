#pragma once
#include <algorithm>
#include <cmath>
namespace mkw {
struct MapCoverage {float u0=0,v0=0,u1=1,v1=1;};
struct OverviewFrame {float scale,cx,cz;};
// Fit the visible white/grey route, not the transparent map-model camera
// margins. Preserve acceptable framing; make only a material (>8%) zoom.
inline OverviewFrame fitOverview(float x0,float z0,float x1,float z1,
                                MapCoverage visible,float width,float height){
 const float w=x1-x0,h=z1-z0;
 OverviewFrame out{std::max(w/width,h/height),(x0+x1)*.5f,(z0+z1)*.5f};
 if(!(w>0&&h>0&&width>24&&height>24&&visible.u1>visible.u0&&visible.v1>visible.v0))return out;
 const float loX=x0+w*visible.u0,hiX=x0+w*visible.u1;
 const float loZ=z0+h*visible.v0,hiZ=z0+h*visible.v1;
 // Twelve pixels per side protect racer portraits and the start marker;
 // the caller already excludes the timer's top strip from height.
 const float fitted=std::max((hiX-loX)/(width-24.f),(hiZ-loZ)/(height-24.f));
 if(fitted>0&&out.scale/fitted>1.08f)out.scale=fitted;
 const float centerX=(loX+hiX)*.5f,centerZ=(loZ+hiZ)*.5f;
 if(std::abs(centerX-out.cx)>out.scale*4.f)out.cx=centerX;
 if(std::abs(centerZ-out.cz)>out.scale*4.f)out.cz=centerZ;
 return out;
}
}
