#include <mkw/license_save.hpp>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <cstring>
#include <unistd.h>
using namespace mkw;
void legacyOptions(const std::filesystem::path&p,char version){
 std::array<unsigned char,24>b{};{std::ifstream f(p,std::ios::binary);f.read((char*)b.data(),24);assert(f.gcount()==24);}
 b[7]=version;b[17]&=1;b[19]&=15;unsigned crc=~0u;for(unsigned i=0;i<20;++i){crc^=b[i];for(unsigned j=0;j<8;++j)crc=(crc>>1)^((crc&1)?0xedb88320u:0u);}crc=~crc;for(unsigned i=0;i<4;++i)b[20+i]=crc>>(24-8*i);
 std::ofstream f(p,std::ios::binary);f.write((char*)b.data(),24);
}
int main(){
 char dir[]="/tmp/rd-minimap-save-XXXXXX";assert(mkdtemp(dir));
 for(unsigned mode=0;mode<4;++mode)for(bool view:{false,true}){
  LicenseSave s;s.occupied=true;s.settings.license=0;s.nativeMii[0]=3;s.nativeMii[4]=1;s.miiId=licenseMiiId(s.nativeMii);s.settings.minimapMode=mode;s.settings.minimapOverview=view;s.settings.variantMask=5;s.settings.replaceMirrorWith200cc=true;
  assert(writeLicenseSave(dir,0,s));LicenseSave loaded;assert(loadLicenseSave(dir,0,loaded)==LicenseLoad::Loaded);assert(loaded.settings.minimapMode==mode&&loaded.settings.minimapOverview==view&&loaded.settings.variantMask==5&&loaded.settings.replaceMirrorWith200cc);
 }
 const auto p=std::filesystem::path(dir)/"license-options-0.dat";assert(std::filesystem::file_size(p)==28);
 for(char version:{'2','1'}){legacyOptions(p,version);LicenseSave s;assert(loadLicenseSave(dir,0,s)==LicenseLoad::Loaded);assert(s.settings.minimapMode==2&&!s.settings.minimapOverview);if(version=='2')assert(s.settings.variantMask==5&&s.settings.replaceMirrorWith200cc);}
 std::filesystem::remove_all(dir);puts("PASS eight minimap control/view roundtrips, 28-byte identity/CRC options, MKWO0001/0002 migration defaults Manual/local and preserved existing choices");
}
