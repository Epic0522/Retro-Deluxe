#include <mkw/license_save.hpp>
#include <mkw/course_catalog.hpp>
#include <mkw/rd_native_save_courses.hpp>
#include <mkw/rd_save_mapping.hpp>
#include <mkw/staff_entry.hpp>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstring>
#include <cstdio>
#include <unistd.h>
using namespace mkw;
namespace fs=std::filesystem;
using Bytes=std::vector<unsigned char>;
Bytes read(const fs::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
unsigned word(const Bytes& b,unsigned p){return unsigned(b[p])<<24|unsigned(b[p+1])<<16|unsigned(b[p+2])<<8|b[p+3];}
void write(const fs::path& p,const Bytes& b){std::ofstream f(p,std::ios::binary);f.write(reinterpret_cast<const char*>(b.data()),b.size());}
int main(int argc,char** argv){
 assert(argc==2);char temp[]="/tmp/rd-mapped-save-XXXXXX";assert(mkdtemp(temp));fs::path root=temp;
 const auto original=read(argv[1]);fs::copy_file(argv[1],root/"rksys.dat");
 std::array<LicenseSave,4> saves;assert(loadLicenseSaves(temp,saves)==LicenseLoad::Loaded);
 constexpr unsigned cups[]={22,23,24,25,14,15,16,17};
 for(unsigned slot=0;slot<4;++slot){
  const unsigned p=8+slot*0x8cc0;const auto& s=saves[slot];
  assert(s.occupied==!std::memcmp(original.data()+p,"RKPD",4));if(!s.occupied)continue;
  assert(std::equal(s.miiId.begin(),s.miiId.end(),original.begin()+p+0x28));
  for(unsigned i=0;i<4;++i)assert(s.unlockFlags[i]==word(original,p+0x30+i*4));
  unsigned imported=0;
  for(unsigned cc=0;cc<4;++cc)for(unsigned cup=0;cup<8;++cup){
   const unsigned raw=p+0x1c0+0x60*(cc*8+cup);const bool done=original[raw+0x52]&128;
   const unsigned grade=original[raw+0x51]&15;
   const unsigned expected=done?((original[raw+0x4f]>>6)+1)|((grade<8?grade+1:0)<<8):0;
   assert(s.cups[cc*51+cups[cup]]==expected);imported+=done;
  }
  for(unsigned cc=0;cc<4;++cc)for(unsigned cup=0;cup<51;++cup){bool native=false;for(auto c:cups)native|=c==cup;if(!native)assert(!s.cups[cc*51+cup]);}
  printf("IMPORTED slot=%u completed-cup-records=%u\n",slot,imported);
  assert(writeLicenseSave(temp,slot,s));assert(read(root/"rksys.dat")==original);
 }
 assert(fs::exists(root/"rdext.dat"));assert(!fs::exists(root/(std::string(RecordNamespace)+"-records-0.dat")));
 // A nonnative cup must not alter one byte of original cup data or ghosts.
 auto extended=saves[0];extended.cupResult(2,0,1,0);extended.times[0]=123456;extended.records.courses[0]=7;
 assert(writeLicenseSave(temp,0,extended));assert(read(root/"rksys.dat")==original);
 LicenseSave loaded;assert(loadLicenseSave(temp,0,loaded)==LicenseLoad::Loaded);
 assert(loaded.cups[2*51]==extended.cups[2*51]&&loaded.times[0]==123456&&loaded.records.courses[0]==7);
 assert(loaded.cups[22]==saves[0].cups[22]);
 // Existing native bytes may change only for their mapped source cup.
 auto partial=saves[1];partial.cupResult(3,17,1,0);assert(writeLicenseSave(temp,1,partial));
 auto updated=read(root/"rksys.dat");const unsigned raw=8+0x8cc0+0x1c0+0x60*31;
 for(unsigned i=0;i<original.size();++i)if(i!=raw+0x4f&&i!=raw+0x51&&i!=raw+0x52&&!(i>=0x27ffc&&i<0x28000))assert(updated[i]==original[i]);
 assert((updated[raw+0x4f]>>6)==0&&(updated[raw+0x52]&128));
 // Mirror and 200cc alias class3; 150cc remains class2.
 LicenseSave modes;modes.occupied=true;modes.cupResult(3,22,3,2);modes.cupResult(4,22,1,1);
 assert((modes.cups[3*51+22]&255)==1&&!modes.cups[2*51+22]);
 // Staff uses exactly the mapped eight cups, not all51 and not SNES slots.
 AwardResults result;result.valid=true;result.mode=0;result.cup=25;result.engineClass=2;result.count=1;result.players[0].human=true;
 LicenseSave staff;staff.occupied=true;for(unsigned cc=0;cc<4;++cc)for(auto cup:cups)staff.cupResult(cc,cup,1,0);
 assert(staffEnding(staff,result)==StaffEnding::True);result.cup=3;assert(staffEnding(staff,result)==StaffEnding::None);
 staff.cups={};staff.cupResult(3,25,3,-1);staff.cupResult(3,17,2,-1);result.cup=25;result.cc200=true;
 assert(staffEnding(staff,result)==StaffEnding::Normal);result.cc200=false;result.mirror=true;assert(staffEnding(staff,result)==StaffEnding::Normal);
 result.mirror=false;assert(staffEnding(staff,result)==StaffEnding::None);
 LicenseSave unlocks;unlocks.occupied=true;unlocks.cupResult(0,22,3,-1);unlocks.cupResult(0,23,3,-1);
 auto notices=unlocks.availableUnlocks();assert(!notices.empty()&&notices[0].condition==0&&notices[0].completionBit==14);
 LicenseSave wrong;wrong.occupied=true;wrong.cupResult(0,0,1,0);wrong.cupResult(0,1,1,0);assert(wrong.availableUnlocks().empty());
 MenuState menu;menu.licenseUnlocks[0]={};menu.selection.replaceMirrorWith200cc=true;assert(!menu.engineUnlocked(3));menu.licenseUnlocks[0][1]|=1u<<20;assert(menu.engineUnlocked(3));
 assert(read(argv[1])==original);fs::remove_all(root);
 puts("PASS desktop full/partial import, eight-cup mapping, retail byte preservation, rdext ownership, Mirror/200cc sharing, mapped unlocks and Staff endings");
}
