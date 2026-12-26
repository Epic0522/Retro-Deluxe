#include <mkw/asset_pack.hpp>
#include <cassert>
#include <cstdlib>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
int main(int argc,char** argv){
 assert(argc==4);namespace fs=std::filesystem;const fs::path pack=fs::absolute(argv[1]),source=fs::absolute(argv[2]),index=fs::absolute(argv[3]);
 const auto folder=fs::temp_directory_path()/("rd-resources-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));assert(fs::create_directory(folder));const auto old=fs::current_path();fs::create_symlink(pack,fs::path(folder)/"resources.pak");fs::current_path(folder);mkw::pack::open();
 std::ifstream lines(index);std::string line,first;unsigned files=0;std::uint64_t bytes=0;std::vector<unsigned char> data;unsigned char buffer[65536];
 while(std::getline(lines,line)){
  const auto tab=line.rfind('\t');assert(tab!=std::string::npos);const auto name=line.substr(0,tab);const auto size=std::stoull(line.substr(tab+1));if(first.empty()&&size)first=name;
  assert(mkw::pack::contains(name.c_str())&&mkw::pack::size(name.c_str())==long(size));assert(mkw::pack::read(name.c_str(),data)&&data.size()==size);
  FILE* raw=std::fopen((source/name).c_str(),"rb");assert(raw);std::size_t at=0;
  while(at<size){const auto n=std::min(sizeof buffer,std::size_t(size-at));assert(std::fread(buffer,1,n,raw)==n&&!std::memcmp(buffer,data.data()+at,n));at+=n;}assert(std::fgetc(raw)==EOF);std::fclose(raw);
  FILE* view=mkw::pack::openFile(name.c_str(),"rb");assert(view);assert(!std::fseek(view,0,SEEK_END)&&std::ftell(view)==long(size));assert(!std::fseek(view,0,SEEK_SET));
  for(std::size_t offset:{std::size_t(0),std::size_t(size/2),std::size_t(size)}){
   const auto n=std::min<std::size_t>(sizeof buffer,size-offset);assert(!std::fseek(view,long(offset),SEEK_SET));assert(std::fread(buffer,1,n,view)==n&&(!n||!std::memcmp(buffer,data.data()+offset,n)));
  }
  assert(!std::fseek(view,long(size),SEEK_SET)&&std::fgetc(view)==EOF);std::fclose(view);bytes+=size;++files;
 }
 FILE* held=mkw::pack::openFile(first.c_str(),"r");assert(held);mkw::pack::close();assert(std::fgetc(held)!=EOF);std::fclose(held);
 mkw::pack::open();const std::string absolute="sdmc:/3ds/rd-3ds/"+first;held=mkw::pack::openFile(absolute.c_str(),"rb");assert(held);std::fclose(held);
 for(const char* name:{"rksys.dat","rdext.dat","license-options-0.dat","movies/x.gmv","audio/x.brstm"})assert(!mkw::pack::openFile(name,"rb"));
 for(const char* mode:{"w","wb","r+","ab"})assert(!mkw::pack::openFile(first.c_str(),mode));
 mkw::pack::close();fs::current_path(old);fs::remove_all(folder);
 std::printf("PASS production MPK1 all%u entries/%llu bytes match loose sources; stdio seek/EOF/ranges, absolute-path view, independent FILE lifetime after shared close; saves/write/audio/movie paths excluded\n",files,(unsigned long long)bytes);
}
