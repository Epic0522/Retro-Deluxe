// Test the actual production nested-course loader and its virtual FILE.
#include "../../src/asset_pack.cpp"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
int main(int argc,char** argv){
 assert(argc==4);namespace fs=std::filesystem;using namespace mkw::pack;const auto bundle=fs::absolute(argv[1]),source=fs::absolute(argv[2]),index=fs::absolute(argv[3]),old=fs::current_path();
 const auto folder=fs::temp_directory_path()/("rd-courses-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));assert(fs::create_directory(folder));
 for(const char* name:{"courses-0.pak","courses-1.pak"})fs::create_symlink(bundle/name,folder/name);fs::current_path(folder);
 std::ifstream rows(index);std::string line;unsigned count=0;std::uint64_t total=0;unsigned char a[65536],b[65536];
 while(std::getline(rows,line)){
  const auto tab=line.rfind('\t');const auto path=line.substr(0,tab);const auto bytes=std::stoull(line.substr(tab+1));const auto content=fs::path(path).stem().string();selectCourse(content.c_str());
  auto& course=archives().list[0];assert(course.file&&!course.entries.empty());assert(!std::fseek(course.file,0,SEEK_END)&&std::ftell(course.file)==long(bytes));assert(!std::fseek(course.file,0,SEEK_SET));
  FILE* raw=std::fopen((source/path).c_str(),"rb");assert(raw);std::uint64_t at=0;
  while(at<bytes){const auto n=std::min<std::uint64_t>(sizeof a,bytes-at);assert(std::fread(a,1,n,raw)==n&&std::fread(b,1,n,course.file)==n&&!std::memcmp(a,b,n));at+=n;}
  assert(std::fgetc(course.file)==EOF);std::fclose(raw);++count;total+=bytes;
 }
 close();selectCourse("rd_missing_fixture");assert(!archives().list[0].file);close();fs::current_path(old);fs::remove_all(folder);
 std::printf("PASS production nested MPK1 selects all%u courses, every%llu opaque original PAK byte identical, bounded virtual seek/EOF and missing course; no mesh/texture extraction\n",count,(unsigned long long)total);
}
