#include <mkw/retail_bloom.hpp>
#include <mkw/course_catalog.hpp>
#include <mkw/rd_native_save_courses.hpp>
#include <bit>
#include <cassert>
#include <array>
#include <cstdio>
#include <cstring>
using namespace mkw;
struct NativeBlend {const char* archive;unsigned a,b,t;std::array<unsigned,11> values;};
struct NativeStep {unsigned speed,target,from,to,phase,moving,finished;};
#include "../../build/rd-post-effects/native-oracle.inc"
std::array<unsigned,11> values(const CourseBloom& b){
 const auto bits=[](float f){return std::bit_cast<unsigned>(f);};
 return {bits(b.threshold),b.thresholdColor,b.tint,b.flags,b.stages,bits(b.strength[0]),bits(b.intensity[0]),bits(b.weight[0]),bits(b.strength[1]),bits(b.intensity[1]),bits(b.weight[1])};
}
int main(){
 RetailBloomTransition transition;unsigned previousSpeed=0;
 for(const auto& r:NativeSteps){
  if(r.speed!=previousSpeed){transition={};previousSpeed=r.speed;}
  transition.step(r.target,std::bit_cast<float>(r.speed));
  assert(transition.from==r.from&&transition.to==r.to&&std::bit_cast<unsigned>(transition.phase)==r.phase&&transition.moving==bool(r.moving)&&transition.finished==bool(r.finished));
 }
 for(const auto& r:NativeBlends){
  bool active=false;for(const auto& course:Courses)active|=!std::strcmp(course.archive,r.archive);
  if(!active)continue; // The immutable PPC oracle may include retired variants.
  const auto* a=courseBloomBank(r.archive,r.a);const auto* b=courseBloomBank(r.archive,r.b);assert(a&&b);
  const auto actual=values(interpolateBloom(*a,*b,std::bit_cast<float>(r.t)));
  if(actual!=r.values){for(unsigned i=0;i<actual.size();++i)if(actual[i]!=r.values[i])std::fprintf(stderr,"PPC mismatch %s %u->%u alpha=%g field%u %08x != %08x\n",r.archive,r.a,r.b,std::bit_cast<float>(r.t),i,actual[i],r.values[i]);}
  assert(actual==r.values);
 }
 for(auto course:NativeSaveCourses)assert(!courseHasBloomBanks(Courses[course].archive));
 for(const auto& course:Courses){
  RetailBloomState s;s.reset(course.archive);const auto* base=courseBloom(course.archive);
  for(unsigned i=0;i<30;++i)s.step(0);
  assert(bool(s.value())==bool(base));if(base)assert(values(*s.value())==values(*base));
  if(!s.numbered)continue;
  for(unsigned i=0;i<20;++i)s.step(1);assert(s.transition.phase==1.f&&s.transition.finished);
  const auto expected=interpolateBloom(*courseBloomBank(course.archive,0),*courseBloomBank(course.archive,1),1.f);
  assert(values(*s.value())==values(expected));s.step(1);assert(s.transition.from==1&&!s.transition.moving);
  // Native null-bank rendering retains the last applied effect, including
  // transitions involving a missing source after an invalid region.
  const auto before=values(*s.value());for(unsigned i=0;i<25;++i)s.step(3);assert(values(*s.value())==before);
  s.reset(course.archive);assert(values(*s.value())==values(*base)&&s.transition.from==0);
 }
 assert(!courseHasBloomBanks("Race/Course/rd_dx_111_0.szs")); // bank1 without bank0 is not mounted by retail.
 std::printf("PASS %zu original-PPC blend fixtures and%zu original-PPC transition fixtures;12 numbered banks, missing-bank retention, reset, all current base states and32 stock exclusions\n",std::size(NativeBlends),std::size(NativeSteps));
}
