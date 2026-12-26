#include <mkw/license_save.hpp>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstdio>
#include <unistd.h>
using namespace mkw;namespace fs=std::filesystem;
std::vector<unsigned char> read(const fs::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
unsigned word(const std::vector<unsigned char>& b,unsigned p){return unsigned(b[p])<<24|unsigned(b[p+1])<<16|unsigned(b[p+2])<<8|b[p+3];}
std::vector<unsigned char> slot(const std::vector<unsigned char>& b,unsigned i){unsigned p=16;for(unsigned s=0;s<i;++s)p+=4+word(b,p);return {b.begin()+p+4,b.begin()+p+4+word(b,p)};}
int main(){
 for(unsigned erased=0;erased<4;++erased){char temp[]="/tmp/rd-erase-slot-XXXXXX";assert(mkdtemp(temp));std::array<LicenseSave,4> before;
  for(unsigned s=0;s<4;++s){auto& v=before[s];v.occupied=true;v.settings.license=s;v.nativeMii[0]=3;v.nativeMii[4]=s+1;v.miiId=licenseMiiId(v.nativeMii);v.times[17]=10000+s;v.times[300]=20000+s;v.cupResult(0,0,1,0);v.cupResult(3,50,2,1);v.records.battleStages[2]=s+5;assert(writeLicenseSave(temp,s,v));}
  const auto extensionBefore=read(fs::path(temp)/"rdext.dat");LicenseSave empty;empty.settings.license=erased;assert(writeLicenseSave(temp,erased,empty));const auto extensionAfter=read(fs::path(temp)/"rdext.dat");const auto tombstone=slot(extensionAfter,erased);assert(tombstone.size()==12&&word(tombstone,0)==2);assert(!fs::exists(fs::path(temp)/"rdext.dat.bak"));
  for(unsigned s=0;s<4;++s){LicenseSave v;assert(loadLicenseSave(temp,s,v)==LicenseLoad::Loaded);if(s==erased){assert(!v.occupied);continue;}assert(slot(extensionBefore,s)==slot(extensionAfter,s));assert(v.cups==before[s].cups&&v.times==before[s].times&&v.records.battleStages==before[s].records.battleStages);}
  auto fresh=before[erased];fresh.times={};fresh.cups={};fresh.records={};assert(writeLicenseSave(temp,erased,fresh));LicenseSave recreated;assert(loadLicenseSave(temp,erased,recreated)==LicenseLoad::Loaded&&recreated.occupied&&recreated.times==fresh.times&&recreated.cups==fresh.cups&&recreated.records.battleStages==fresh.records.battleStages);
  fs::remove_all(temp);
 }
 puts("PASS all4 main/extension slot erasures: corresponding keyed payload removed, sibling payload bytes preserved, old backup removed, same-identity recreation never resurrects PBs/cups/battle records");
}
