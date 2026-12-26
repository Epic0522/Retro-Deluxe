#include <mkw/license_save.hpp>
#include <mkw/course_catalog.hpp>
#include <mkw/rd_save_mapping.hpp>
#include <cassert>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstdio>
#include <unistd.h>
using namespace mkw;namespace fs=std::filesystem;using Bytes=std::vector<unsigned char>;
Bytes read(const fs::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
void write(const fs::path& p,const Bytes& b){std::ofstream f(p,std::ios::binary);f.write(reinterpret_cast<const char*>(b.data()),b.size());}
unsigned word(const Bytes& b,unsigned p){return unsigned(b[p])<<24|unsigned(b[p+1])<<16|unsigned(b[p+2])<<8|b[p+3];}
void put(Bytes& b,unsigned at,unsigned n){for(unsigned i=0;i<4;++i)b[at+i]=n>>(24-i*8);}
unsigned checksum(const Bytes& b){unsigned n=2166136261u;for(unsigned i=0;i<b.size()-4;++i)n=(n^b[i])*16777619u;return n;}
std::string key(const Bytes& b,unsigned at){return reinterpret_cast<const char*>(b.data()+at);}
std::pair<unsigned,unsigned> slot(const Bytes& b,unsigned i){unsigned at=16;for(unsigned n=0;n<i;++n)at+=4+word(b,at);return {at+4,word(b,at)};}
void replaceSlot(Bytes& b,unsigned i,const Bytes& payload){auto [at,size]=slot(b,i);b.erase(b.begin()+at,b.begin()+at+size);b.insert(b.begin()+at,payload.begin(),payload.end());put(b,at-4,payload.size());put(b,b.size()-4,checksum(b));}
unsigned findCourse(const char* s){for(unsigned i=0;i<CourseCount;++i)if(!std::strcmp(Courses[i].content,s))return i;return CourseCount;}
int main(){
 char temp[]="/tmp/rd-extension-XXXXXX";assert(mkdtemp(temp));const fs::path root=temp;
 std::array<LicenseSave,4> saves;
 for(unsigned s=0;s<4;++s){auto& v=saves[s];v.occupied=true;v.settings.license=s;v.nativeMii[0]=3;v.nativeMii[4]=s+1;v.miiId=licenseMiiId(v.nativeMii);
  v.settings.variantMask=s;v.settings.course=119;v.settings.courseVariant=2;v.settings.minimapMode=3;v.settings.minimapOverview=s&1;v.settings.replaceMirrorWith200cc=true;
  for(unsigned i=0;i<CourseCount;++i)if(!Courses[i].battle){v.times[i]=50000+s*1000+i;v.records.courses[i]=1000+s*100+i;}
  for(unsigned cc=0;cc<4;++cc)for(unsigned cup=0;cup<RaceCupCount;++cup)v.cupResult(cc,cup,1+(s+cc+cup)%3,(s+cc)%8);
  for(unsigned i=0;i<40;++i)v.records.battleStages[i]=300+s*100+i;
  assert(writeLicenseSave(temp,s,v));
 }
 auto original=read(root/"rdext.dat");assert(!std::memcmp(original.data(),"RDEXT001",8)&&word(original,8)==1&&word(original,12)==4);
 for(unsigned s=0;s<4;++s){
  LicenseSave v;assert(loadLicenseSave(temp,s,v)==LicenseLoad::Loaded);assert(v.times==saves[s].times&&v.cups==saves[s].cups&&v.records.courses==saves[s].records.courses&&v.records.battleStages==saves[s].records.battleStages);
  assert(v.settings.course==119&&v.settings.courseVariant==2&&v.settings.variantMask==s&&v.settings.minimapMode==3&&v.settings.replaceMirrorWith200cc);
  auto [at,size]=slot(original,s);assert(word(original,at)==1);assert(word(original,at+56)==RaceVersionCount);
  unsigned p=at+60+RaceVersionCount*48;assert(word(original,p)==43);p+=4;
  for(unsigned cup=0;cup<43;++cup,p+=80){const auto name=key(original,p);for(unsigned mapped:{22u,23u,24u,25u,14u,15u,16u,17u})assert(name!=Courses[mapped*4].cup);}
  assert(word(original,p)==40);
 }
 // Reordering on disk must not reorder records in memory.
 auto reordered=original;auto [at,size]=slot(reordered,0);
 for(unsigned i=0;i<48;++i)std::swap(reordered[at+60+i],reordered[at+60+(RaceVersionCount-1)*48+i]);put(reordered,reordered.size()-4,checksum(reordered));write(root/"rdext.dat",reordered);
 LicenseSave loaded;assert(loadLicenseSave(temp,0,loaded)==LicenseLoad::Loaded&&loaded.times==saves[0].times);
 // Re-saving compacts obsolete keys, including removed variants and old
 // duplicate battle rows, while retaining the other license's raw payload.
 Bytes payload(reordered.begin()+at,reordered.begin()+at+size),unknown(48);
 std::memcpy(unknown.data(),"rd_future_999",13);put(unknown,40,32123);put(unknown,44,77);
 payload.insert(payload.begin()+60+RaceVersionCount*48,unknown.begin(),unknown.end());
 std::fill(unknown.begin(),unknown.begin()+40,0);std::memcpy(unknown.data(),"rd_dx_71_1",10);
 payload.insert(payload.begin()+60+(RaceVersionCount+1)*48,unknown.begin(),unknown.end());
 std::fill(unknown.begin(),unknown.begin()+40,0);std::memcpy(unknown.data(),"rd_bt_0_0",9);
 payload.insert(payload.begin()+60+(RaceVersionCount+2)*48,unknown.begin(),unknown.end());
 put(payload,56,(RaceVersionCount+3));replaceSlot(reordered,0,payload);write(root/"rdext.dat",reordered);
 const auto slot1before=slot(reordered,1);Bytes slot1(reordered.begin()+slot1before.first,reordered.begin()+slot1before.first+slot1before.second);
 auto update=saves[0];update.times[0]=12345;assert(writeLicenseSave(temp,0,update));
 auto after=read(root/"rdext.dat");auto [a,n]=slot(after,0);assert(word(after,a+56)==RaceVersionCount);
 for(unsigned i=0;i<RaceVersionCount;++i){const auto name=key(after,a+60+i*48);assert(name!="rd_future_999"&&name!="rd_dx_71_1"&&name!="rd_bt_0_0");}
 const auto slot1after=slot(after,1);assert(Bytes(after.begin()+slot1after.first,after.begin()+slot1after.first+slot1after.second)==slot1);
 assert(loadLicenseSave(temp,0,loaded)==LicenseLoad::Loaded&&loaded.times[0]==12345);
 // Removed saved selections return to the same family's current default.
 auto removedSelection=after;auto [rs,rn]=slot(removedSelection,0);
 std::fill(removedSelection.begin()+rs+12,removedSelection.begin()+rs+52,0);
 std::memcpy(removedSelection.data()+rs+12,"rd_dx_71_1",10);
 put(removedSelection,removedSelection.size()-4,checksum(removedSelection));write(root/"rdext.dat",removedSelection);
 assert(loadLicenseSave(temp,0,loaded)==LicenseLoad::Loaded&&loaded.settings.course==71&&loaded.settings.courseVariant==Courses[71].variant);
 write(root/"rdext.dat",after);
 // All four licenses survive a corrupt primary using the last complete file.
 write(root/"rdext.dat",Bytes{1,2,3});
 for(unsigned s=0;s<4;++s){assert(loadLicenseSave(temp,s,loaded)==LicenseLoad::Loaded);assert(loaded.times==saves[s].times);}
 assert(writeLicenseSave(temp,0,update));assert(loadLicenseSave(temp,0,loaded)==LicenseLoad::Loaded&&loaded.times[0]==12345);
 // Refuse a destructive reset when neither extension copy validates.
 const auto nativeBefore=read(root/"rksys.dat");
 auto changedNative=update;changedNative.cupResult(0,RetailCupToRd[0],1,0);
 write(root/"rdext.dat",Bytes{1,2,3});write(root/"rdext.dat.bak",Bytes{4,5,6});
 assert(!writeLicenseSave(temp,0,changedNative));assert(read(root/"rksys.dat")==nativeBefore);
 assert(read(root/"rdext.dat")==Bytes({1,2,3})&&read(root/"rdext.dat.bak")==Bytes({4,5,6}));
 // An unsupported newer schema cannot be overwritten via a valid old backup.
 auto newer=after;newer[7]='2';put(newer,8,2);put(newer,newer.size()-4,checksum(newer));
 write(root/"rdext.dat",newer);write(root/"rdext.dat.bak",after);
 assert(!writeLicenseSave(temp,0,changedNative));assert(read(root/"rksys.dat")==nativeBefore);
 assert(read(root/"rdext.dat")==newer&&read(root/"rdext.dat.bak")==after);
 write(root/"rdext.dat",after);fs::remove(root/"rdext.dat.bak");
 // A deleted/recreated license cannot recover an old extension record.
 LicenseSave empty;assert(writeLicenseSave(temp,0,empty));auto erased=read(root/"rdext.dat");auto [e,en]=slot(erased,0);assert(word(erased,e)==2&&en==12);
 auto fresh=saves[0];fresh.times={};fresh.cups={};fresh.records={};assert(writeLicenseSave(temp,0,fresh));
 assert(loadLicenseSave(temp,0,loaded)==LicenseLoad::Loaded&&loaded.times==fresh.times&&loaded.cups==fresh.cups);
 auto sparse=read(root/"rdext.dat");auto [sp,sn]=slot(sparse,0);
 assert(word(sparse,sp+56)==0&&word(sparse,sp+60)==0&&word(sparse,sp+64)==0&&sn==68);
 for(unsigned s=1;s<4;++s){assert(loadLicenseSave(temp,s,loaded)==LicenseLoad::Loaded&&loaded.times==saves[s].times&&loaded.cups==saves[s].cups);}
 assert(findCourse("rd_dx_119_2")<CourseCount);
 fs::remove_all(root);
 puts("PASS four-license keyed sparse rdext, 370 race identities/43-cup ownership/40 battle records, variant PBs, removed/future/duplicate battle key compaction, raw sibling preservation, corrupt backup recovery, future-schema/damage refusal before native writes and erasure isolation");
}
