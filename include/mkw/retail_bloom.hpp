#pragma once
#include <mkw/course_bloom_banks.hpp>
#include <algorithm>
#include <cstdint>
namespace mkw {
// USA805b498c..805b4c08. A retarget keeps the original source/phase;
// completion commits on the following update, not during the last blend.
struct RetailBloomTransition {
 unsigned char from=0,to=0;float phase=0;bool moving=false,finished=false;
 void step(unsigned target,float speed=.05f){
  to=static_cast<unsigned char>(target);
  if(to==from)return;
  if(finished){moving=false;finished=false;from=to;phase=0;return;}
  moving=true;phase+=speed;
  if(phase>1.f){phase=1.f;finished=true;}else finished=false;
 }
};
// USA8021e1c0: float fields interpolate separately; colors truncate per
// channel. Header/discrete flags/output/stage count stay with the source.
inline CourseBloom interpolateBloom(const CourseBloom& a,const CourseBloom& b,float t){
 CourseBloom v=a;t=std::clamp(t,0.f,1.f);
 const auto blend=[&](float x,float y){return x*(1.f-t)+y*t;};
 const auto color=[&](std::uint32_t x,std::uint32_t y){std::uint32_t out=0;
  for(unsigned s:{24u,16u,8u,0u})out|=std::uint32_t(blend(float((x>>s)&255),float((y>>s)&255)))<<s;
  return out;
 };
 v.threshold=blend(a.threshold,b.threshold);v.thresholdColor=color(a.thresholdColor,b.thresholdColor);v.tint=color(a.tint,b.tint);
 for(unsigned i=0;i<2;++i){v.strength[i]=blend(a.strength[i],b.strength[i]);v.intensity[i]=blend(a.intensity[i],b.intensity[i]);v.weight[i]=blend(a.weight[i],b.weight[i]);}
 return v;
}
struct RetailBloomState {
 const CourseBloom* base=nullptr;CourseBloom blended{};RetailBloomTransition transition{};bool numbered=false;
 // Requested nonstock visual policy. Keep authored enabled profiles exactly;
 // courses with no active profile receive a neutral highlight-only baseline.
 CourseBloom requested{};bool forceBloom=false;
 void reset(const char* archive,bool force=false){
  forceBloom=force;requested={archive,.65f,0xffffffffu,0xffffffffu,11,{1.f,2.f},{.25f,.10f},{.35f,.15f},2};
  base=courseBloom(archive);numbered=base&&courseHasBloomBanks(archive);transition={};if(base)blended=*base;
 }
 void step(unsigned bank){
  if(!numbered)return;
  transition.step(bank);
  if(!transition.moving)return;
  const auto* a=courseBloomBank(base->archive,transition.from);const auto* b=courseBloomBank(base->archive,transition.to);
  // Retail leaves the currently applied effect intact if either bank is absent.
  if(a&&b)blended=interpolateBloom(*a,*b,transition.phase);
 }
 const CourseBloom* value()const{const auto* v=numbered?&blended:base;return forceBloom&&(!v||!v->enabled())?&requested:v;}
 bool mayEnable()const{
  if(forceBloom)return true;
  if(base&&base->enabled())return true;
  if(numbered)for(unsigned i=1;i<4;++i)if(const auto* v=courseBloomBank(base->archive,i);v&&v->enabled())return true;
  return false;
 }
};
}
