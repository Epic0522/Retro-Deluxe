#include <mkw/retail_dof_warp.hpp>
#include <mkw/course_dof_warp.hpp>
#include <mkw/dof_warp_pixels.hpp>
#include <bit>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <vector>
#include <cmath>
using namespace mkw;
struct PhaseFixture {std::array<unsigned,2> before,speed,after;};
struct WarpMatrixFixture {std::array<float,2> screen;std::array<unsigned,2> captured,amplitude;std::array<unsigned,6> matrix;std::array<unsigned,2> translation;std::array<unsigned,3> bp;};
struct WarpSourceFixture {const char* archive;bool texture;std::array<unsigned,6> values;};
struct WarpPixelFixture {const char* archive;std::array<unsigned,2> phase;unsigned samples[32][4];};
#include "../../build/rd-dof-bti-activation/native-oracle.inc"
#include "../../build/rd-dof-missing-bti/pixels-oracle.inc"
int main(){
 for(const auto& f:PhaseFixtures){
  RetailDofWarpPhase p{std::bit_cast<float>(f.before[0]),std::bit_cast<float>(f.before[1])};
  p.step(std::bit_cast<float>(f.speed[0]),std::bit_cast<float>(f.speed[1]));
  assert(std::bit_cast<unsigned>(p.u)==f.after[0]&&std::bit_cast<unsigned>(p.v)==f.after[1]);
 }
 for(const auto& f:WarpMatrixFixtures){
  const auto u=nativeDofWarpAmplitude(std::bit_cast<float>(f.amplitude[0]),f.captured[0],f.screen[0]);
  const auto v=nativeDofWarpAmplitude(std::bit_cast<float>(f.amplitude[1]),f.captured[1],f.screen[1]);
  assert(std::bit_cast<unsigned>(u)==f.matrix[0]&&std::bit_cast<unsigned>(v)==f.matrix[4]);
  assert(f.matrix[1]==0&&f.matrix[2]==0&&f.matrix[3]==0&&f.matrix[5]==0);
  assert(f.translation[0]==std::bit_cast<unsigned>(.375f)&&f.translation[1]==std::bit_cast<unsigned>(-.625f));
  if(nativeDofWarpMatrix(u,v)!=f.bp)std::fprintf(stderr,"warp matrix BP mismatch\n");
  assert(nativeDofWarpMatrix(u,v)==f.bp);
 }
 assert(NativeDofWarpTev==WarpTevFixture);
 assert(std::size(CourseDofWarps)==17&&sizeof(DofWarpIA8)==2048);
 assert(std::size(WarpExcludedStock)==32);
 for(const auto* archive:WarpExcludedStock)assert(!courseDofWarp(archive));
 for(const auto& f:WarpSourceFixtures){
  const auto* d=courseDofWarp(f.archive);assert(d); // Proposed assignment explicitly enables the five missing bindings.if(!d)continue;
  const std::array<float,6> values={d->speedU,d->speedV,d->amplitudeU,d->amplitudeV,d->scaleU,d->scaleV};
  for(unsigned i=0;i<6;++i)assert(std::bit_cast<unsigned>(values[i])==f.values[i]);
 }
 for(const auto& p:CourseDofWarps)assert(courseDofWarp(p.archive)==&p);
 std::ifstream input("build/rd-dof-bti-activation/sampling-oracle.bin",std::ios::binary);assert(input.good());
 unsigned sampled=0;
 while(input.peek()!=std::char_traits<char>::eof()){
  unsigned char record[10];input.read(reinterpret_cast<char*>(record),sizeof record);assert(input.good());
  const auto decode=[&](unsigned i){return std::bit_cast<int>(unsigned(record[i])|unsigned(record[i+1])<<8|unsigned(record[i+2])<<16|unsigned(record[i+3])<<24);};
  const auto actual=nativeDofWarpSample(DofWarpIA8,decode(0),decode(4));
  assert(actual.intensity==record[8]&&actual.alpha==record[9]);
  const auto repeat=nativeDofWarpSample(DofWarpIA8,decode(0)+4096,decode(4)-8192);
  assert(actual.intensity==repeat.intensity&&actual.alpha==repeat.alpha);++sampled;
 }
 assert(sampled==5341);
 std::vector<DofWarpVertex> pixels(DofWarpPixels);unsigned pixelFrames=0;
 for(const auto& f:WarpPixelFixtures){
  const auto* d=courseDofWarp(f.archive);assert(d);
  buildDofWarpPixels(pixels.data(),*d,std::bit_cast<float>(f.phase[0]),std::bit_cast<float>(f.phase[1]));
  for(unsigned y=0;y<240;++y)for(unsigned x=0;x<400;++x){const auto& v=pixels[y*400+x];assert(v.x==x&&v.y==y&&std::isfinite(v.u)&&std::isfinite(v.v)&&v.u>-.01&&v.u<1.01&&v.v>-.01&&v.v<1.01);}
  for(const auto& s:f.samples){const auto& v=pixels[s[1]*400+s[0]];assert(std::bit_cast<unsigned>(v.u)==s[2]&&std::bit_cast<unsigned>(v.v)==s[3]);}
  ++pixelFrames;
 }
 assert(pixelFrames==85);
 // Algebraic floor is an independent reference for negative shift behavior.
 unsigned offsets=0;
 for(int coefficient=-1024;coefficient<1024;++coefficient)for(unsigned sample=0;sample<256;++sample){
  const auto expected=int(__builtin_floor(double(coefficient)*(int(sample)-128)/512.));
  assert(nativeDofWarpOffset(coefficient,sample)==expected);++offsets;
 }
 std::printf("PASS nativePPC %zu phase steps, %zu matrix/translation cases, TEV BP; %u signed fixed-point offsets; %u independent IA8 samples/repeat,17 proposed profiles (5 new source assignments)\n",std::size(PhaseFixtures),std::size(WarpMatrixFixtures),offsets,sampled);
 std::printf("PASS warp pixels %u frames x96000 valid pixel coordinates,2720 independent affine/IA8/offset samples\n",pixelFrames);
}
