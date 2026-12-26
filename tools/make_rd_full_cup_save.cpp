// Generate a separate full-GP-cup profile with the production save writer.
// Never modify the source profile, invent TT times or create empty licenses.
#include <mkw/license_save.hpp>
#include <mkw/rd_save_mapping.hpp>
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <cstring>
using namespace mkw;namespace fs=std::filesystem;
int main(int argc,char** argv){
 assert(argc==3);const auto source=fs::absolute(argv[1]),out=fs::absolute(argv[2]);assert(source!=out&&!fs::exists(out));fs::create_directories(out);
 for(const auto& e:fs::directory_iterator(source))if(e.is_regular_file()){
  const auto name=e.path().filename().string();
  if(e.path().extension()==".dat"||e.path().extension()==".3dsmii")fs::copy_file(e.path(),out/e.path().filename());
 }
 std::array<LicenseSave,4> before,after;assert(loadLicenseSaves(out.c_str(),before)==LicenseLoad::Loaded);
 unsigned occupied=0,results=0;
 for(unsigned slot=0;slot<4;++slot){auto full=before[slot];if(!full.occupied)continue;++occupied;
  for(unsigned cc=0;cc<4;++cc)for(unsigned cup=0;cup<RaceCupCount;++cup)full.cupResult(cc,cup,1,0); // grade0 = original three stars
  full.refreshUnlocks();assert(writeLicenseSave(out.c_str(),slot,full));
 }
 assert(loadLicenseSaves(out.c_str(),after)==LicenseLoad::Loaded);
 for(unsigned slot=0;slot<4;++slot){const auto& a=after[slot];const auto& b=before[slot];assert(a.occupied==b.occupied);if(!a.occupied)continue;
  assert(a.name==b.name&&a.miiId==b.miiId&&a.nativeMii==b.nativeMii&&a.times==b.times);
  assert(a.records.courses==b.records.courses&&a.records.battleStages==b.records.battleStages);
  for(auto c:a.cups){assert(c==0x101u);++results;}
 }
 printf("PASS production full-cup save: %u occupied licenses x51 cups x4 shared classes =%u gold+three-star results; original identities/Mii/PBs/course/battle counts retained; no new TT times or licenses\n",occupied,results);
}
