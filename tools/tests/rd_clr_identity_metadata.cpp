#include <mkw/object_bank.hpp>
#include <mkw/asset_pack.hpp>
#include <cassert>
#include <cstdio>
#include <vector>
namespace mkw::pack {long size(const char*){return -1;}bool readInto(const char*,void*,std::size_t){return false;}}
int main(int argc,char** argv){
 assert(argc==2);mkw::ObjectBank bank;assert(bank.load(argv[1]));
 for(const char* name:{"pocha","pocha_Or"}){
  const int clip=bank.color(name);assert(clip>=0&&bank.colorFrames(clip)==51);
  std::vector<mkw::SubmeshOverride> out(bank.shapeCount());out[0].flags=~0u;
  // Same success return path as AwardModel::setColorFrame, without a fake tint.
  assert(bank.material(-1,0,-1,0,clip,23,out.data(),out.size()));
  for(const auto& item:out)assert(item.flags==0);
  assert(!bank.material(-1,0,-1,0,-1,23,out.data(),out.size()));
  assert(!bank.material(-1,0,-1,0,999,23,out.data(),out.size()));
  const int pat=bank.pattern("pat"),srt=bank.scroll("srt");assert(pat>=0&&srt>=0);
  assert(bank.material(pat,1,srt,1,clip,23,out.data(),out.size()));
  assert((out[0].flags&mkw::SubmeshOverride::Texture)&&(out[0].flags&mkw::SubmeshOverride::Uv));
  assert(out[0].texture[0]==3&&out[0].uv[2]==.25f);
 }
 const int clip=bank.color("pochaYogan");assert(clip>=0&&bank.colorFrames(clip)==51);
 std::vector<mkw::SubmeshOverride> values(bank.shapeCount());
 for(float frame:{0.f,1.f,50.f,100.f}){
  assert(bank.material(-1,0,-1,0,clip,frame,values.data(),values.size()));
  for(unsigned i=0;i<2;++i){assert(values[i].flags&mkw::SubmeshOverride::TevColor);assert(((values[i].flags&mkw::SubmeshOverride::TevStageMask)>>mkw::SubmeshOverride::TevStageShift)==(i?0u:2u));}
  assert(values[0].constant==4282065968u&&values[1].constant==4284755496u);
 }
 std::puts("PASS empty CLR query/material success, invalid clips, PAT/SRT, two nonempty TEV tracks");
}
