#include <mkw/intro_clearance.hpp>
#include <mkw/display_layout.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdint>
namespace mkw {
bool IntroClearancePath::load(const void* data,std::size_t size){
 if(!data||size<12)return false;
 const auto* bytes=static_cast<const unsigned char*>(data);std::uint32_t version,count;
 std::memcpy(&version,bytes+4,4);std::memcpy(&count,bytes+8,4);
 if(std::memcmp(bytes,"ICAM",4)||version!=1||!count||count>4096||size!=12+std::size_t(count)*24)return false;
 std::vector<Vec3> eyes(count),targets(count);
 for(unsigned i=0;i<count;++i){
  std::memcpy(&eyes[i],bytes+12+i*24,12);std::memcpy(&targets[i],bytes+24+i*24,12);
  for(float value:{eyes[i].x,eyes[i].y,eyes[i].z,targets[i].x,targets[i].y,targets[i].z})if(!std::isfinite(value))return false;
 }
 offsets_=std::move(eyes);targetOffsets_=std::move(targets);residual_=0;return true;
}
Vec3 IntroClearancePath::correction(const IntroPathFrame& f,Vec3 offset,Query query,void* context,float margin){
 if(!query)return {};
 constexpr float near=100.f;
 const float tangent=std::tan(std::clamp(f.fov,1.f,170.f)*.00872664626f);
 const float halfHeight=near*tangent*display::IntroHeight/display::Height,halfWidth=near*tangent*display::Aspect;
 const auto forward=normalized(f.target-f.eye-offset,{0,0,-1}),right=normalized(cross(forward,f.up),{1,0,0}),up=cross(right,forward);
 const auto center=f.eye+offset+forward*near-up*(near*tangent*(display::IntroHeight-display::Height)/display::Height);
 const float w=halfWidth,h=halfHeight*2.f/3.f,radius=.5f*std::sqrt(w*w+h*h)+margin;
 Vec3 deepest{};float depth=0;
 for(unsigned row=0;row<3;++row)for(unsigned col=0;col<2;++col){
  const auto p=center+right*((float(col)+.5f)*w-halfWidth)+up*((float(row)+.5f)*h-halfHeight);Vec3 push{};
  if(query(context,radius,p,push)&&dot(push,push)>depth){deepest=push;depth=dot(push,push);}
 }
 return deepest;
}
void IntroClearancePath::build(const std::vector<IntroPathFrame>& frames,Query query,void* context,SightQuery sight,float maxDistance,const IntroClearancePath* placement){
 offsets_.assign(frames.size(),{});targetOffsets_.assign(frames.size(),{});residual_=0;
 for(unsigned begin=0;begin<frames.size();){
  unsigned end=begin+1;while(end<frames.size()&&frames[end].shot==frames[begin].shot)++end;
  // Native rails already stop at their endpoints. A whole-shot cubic fit
  // overshot stationary tails, then returned to the same final position.
  std::vector<IntroPathFrame> shot(frames.begin()+begin,frames.begin()+end);
  const auto clear=[&](Vec3 translation){
   for(const auto& f:shot){const auto p=correction(f,translation,query,context,2.f);if(dot(p,p)>.0025f||(sight&&sight(context,f.eye+translation,f.target)))return false;}
   return true;
  };
  // Legacy ICAM curves preserve native endpoints. Their first eye offset
  // is the rigid placement, while interior offsets include the old fit.
  Vec3 translation=placement&&placement->frames()==frames.size()?placement->offset(begin):Vec3{};
  if(query&&!clear(translation)){
   // One rigid placement for the entire shot. Even offline repeated local
   // push-outs made visible bends/reversals; no frame now gets its own escape direction.
   Vec3 projected=translation;
   for(unsigned pass=0;pass<24;++pass){
    Vec3 deepest{};
    for(const auto& f:shot){const auto p=correction(f,projected,query,context,2.f);if(dot(p,p)>dot(deepest,deepest))deepest=p;}
    if(dot(deepest,deepest)<=.0025f)break;
    projected+=deepest;
   }
   bool found=clear(projected);float best=found?length(projected):1e30f;if(found)translation=projected;
   const auto forward=normalized(shot.front().target-shot.front().eye,{0,0,-1});
   const auto side=normalized(cross(forward,{0,1,0}),{1,0,0}),back=normalized(Vec3{-forward.x,0,-forward.z},{0,0,1});
   const Vec3 directions[]={{0,1,0},side,side*-1.f,back,back*-1.f,
     normalized(Vec3{0,1,0}+side),normalized(Vec3{0,1,0}-side),normalized(Vec3{0,1,0}+back)};
   for(float distance=16.f;distance<=maxDistance&&distance<best;distance*=2.f){
    for(auto direction:directions){const auto candidate=direction*distance;
     if(clear(candidate)){translation=candidate;best=distance;found=true;break;}}
   }
   // If no whole-shot placement clears the geometry, retain the bounded
   // whole-shot projection and report residuals. Never add a live correction.
   if(!found)translation=length(projected)<=8192.f?projected:Vec3{};
  }
  for(unsigned i=begin;i<end;++i){
   offsets_[i]=translation;
   targetOffsets_[i]={};
   const auto p=correction(shot[i-begin],translation,query,context);
   if(dot(p,p)>.01f||(sight&&sight(context,shot[i-begin].eye+translation,shot[i-begin].target)))++residual_;
  }
  begin=end;
 }
}
}
