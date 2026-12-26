#include <algorithm>
#include <bit>
#include <mkw/dof_math.hpp>
#include <mkw/course_dof_warp.hpp>
#include <mkw/course_catalog.hpp>
#include <mkw/rd_native_save_courses.hpp>
#include <cassert>
#include <bit>
#include <cstdio>
using namespace mkw;
#ifndef RD_EXPECTED_DOF
#define RD_EXPECTED_DOF 394
#endif
struct NativeDof {const char* archive;unsigned mode,flags,alpha,taps,focus,range,strength;};
struct NativePlane {const char* archive;float cameraFar;unsigned planeBits,alpha,active;};
#include "../../build/rd-dof/native-oracle.inc"
int main(){
 unsigned active=0,pending=0;
 for(const auto& n:NativeDofs){
  const auto* d=courseDof(n.archive);
  if((n.mode!=1&&n.mode!=2)||((n.flags&2)&&!courseDofWarp(n.archive))){assert(!d);++pending;continue;}
  const auto runtimeFlags=n.flags|(courseDofWarp(n.archive)?2u:0u);
  ++active;assert(d&&d->mode==n.mode&&d->flags==runtimeFlags&&d->farAlpha==n.alpha&&d->taps==n.taps);
  assert(std::bit_cast<unsigned>(d->focus)==n.focus&&std::bit_cast<unsigned>(d->range)==n.range&&std::bit_cast<unsigned>(d->strength)==n.strength);
  assert(dofTapCoefficient(*d)==unsigned(.5f+255.f/n.taps));
 }
 assert(active==RD_EXPECTED_DOF&&pending==394-RD_EXPECTED_DOF&&std::size(CourseDofs)==RD_EXPECTED_DOF);
 for(auto c:NativeSaveCourses)assert(!courseDof(Courses[c].archive));
 unsigned planes=0;
 for(const auto& n:NativePlanes){
  const auto* d=courseDof(n.archive);if(!d)continue;++planes;
  assert(std::bit_cast<unsigned>(d->farPlane())==n.planeBits&&d->farAlpha==n.alpha);
  assert(bool(n.active)==(d->farPlane()<=n.cameraFar&&d->farAlpha));
  const float near=100.f,far=n.cameraFar;
  const DofDepthProjection p={-near/(far-near),-near*far/(far-near),-1,0};
  const auto threshold=dofReverseDepth(p,d->farPlane());
  if(d->farPlane()>near)assert(dofPlaneVisible(threshold)==bool(n.active));
  for(float distance:{101.f,1000.f,10000.f,50000.f,400000.f}){
   const auto z=dofReverseDepth(p,distance);
   assert((threshold>=z)==(d->farPlane()<=distance));
  }
 }
 assert(!dofPlaneVisible(-.01f)&&!dofPlaneVisible(1.01f));
 assert(!dofPlaneVisible(NAN));assert(dofReverseDepth({0,0,0,0},10)<0);
 std::printf("PASS native PPC fields394, bound profiles=%u/pending-indirect=%u, mode2 far-plane fixtures%u, reverse-Z equivalence and32 stock excluded\n",active,pending,planes);
}
