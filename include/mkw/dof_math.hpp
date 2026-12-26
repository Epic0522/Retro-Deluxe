#pragma once
#include <mkw/course_dof.hpp>
#include <cmath>
namespace mkw {
struct DofDepthProjection {float zz,zw,wz,ww;};
inline float dofReverseDepth(const DofDepthProjection& p,float distance){
 const float z=p.zz*-distance+p.zw,w=p.wz*-distance+p.ww;
 return w>0?-z/w:-1.f;
}
inline bool dofPlaneVisible(float reverseDepth){return std::isfinite(reverseDepth)&&reverseDepth>=0&&reverseDepth<=1;}
inline unsigned dofTapCoefficient(const CourseDof& d){return unsigned(.5f+255.f/float(d.taps));}
inline float dofTapRadius(const CourseDof& d,unsigned pixels,unsigned originalPixels){return d.strength*2.f*float(pixels)/float(originalPixels);}
inline bool dofNeedsResources(const CourseDof& d){return d.farAlpha&&d.farPlane()>0;}
}
