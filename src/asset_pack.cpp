#include <mkw/asset_pack.hpp>
#include <3ds.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <string>
#include <cerrno>
#include <limits>
#include <mkw/rd_rain_assets.hpp>

#include <mkw/judge_lamp_assets.hpp>
namespace mkw::pack {
namespace {
struct Entry {std::uint32_t name,offset,size;};
struct Archive {
 std::string path;std::FILE* file=nullptr;
 std::vector<Entry> entries;std::vector<char> names;
 const Entry* find(const char* key)const{
  auto it=std::lower_bound(entries.begin(),entries.end(),key,[&](const Entry& e,const char* k){return std::strcmp(names.data()+e.name,k)<0;});
  return it!=entries.end()&&!std::strcmp(names.data()+it->name,key)?&*it:nullptr;
 }
};
// Only the current course index joins the shared menu and race archives.
struct Archives {
 LightLock lock;bool tried=false;
 std::array<Archive,6> list{{{""},{"menu.pak"},{"race.pak"},{"resources.pak"},
#ifdef MKW_SLOT_BUILD
 {"slots-0.pak"},{"slots-1.pak"}
#else
 {"courses-0.pak"},{"courses-1.pak"}
#endif
 }};
 Archives(){LightLock_Init(&lock);}
};
Archives& archives(){static Archives value;return value;}
std::uint32_t u32(const unsigned char* p){std::uint32_t v;std::memcpy(&v,p,4);return v;}
FILE* fileView(const char* archive,const Entry& entry);
bool load(Archive& a,const Archive* parent0=nullptr,const Archive* parent1=nullptr){
 if(a.path.empty())return false;
 // Complete bundles own their course entries. Old loose update files can
 // remain on an SD card after a normal merge-copy and must not shadow them.
 std::FILE* f=nullptr;
 for(const auto* parent:{parent0,parent1})if(parent&&parent->file){
  if(const auto* entry=parent->find(a.path.c_str())){f=fileView(parent->path.c_str(),*entry);break;}
 }
 if(!f)f=std::fopen(a.path.c_str(),"rb");
 if(!f)return false;
 std::setvbuf(f,nullptr,_IONBF,0);
 unsigned char header[12];
 if(std::fread(header,1,12,f)!=12||std::memcmp(header,"MPK1",4)){std::fclose(f);return false;}
 const std::uint32_t count=u32(header+4),namesBytes=u32(header+8);
 if(!count||count>200000||!namesBytes||namesBytes>(16u<<20)){std::fclose(f);return false;}
 std::vector<unsigned char> table(size_t(count)*12);
 a.names.resize(namesBytes);a.entries.resize(count);
 if(std::fread(table.data(),1,table.size(),f)!=table.size()||std::fread(a.names.data(),1,namesBytes,f)!=namesBytes||a.names.back()!=0){std::fclose(f);a.entries.clear();return false;}
 for(std::uint32_t i=0;i<count;++i){auto& e=a.entries[i];e.name=u32(&table[i*12]);e.offset=u32(&table[i*12+4]);e.size=u32(&table[i*12+8]);
  if(e.name>=namesBytes){std::fclose(f);a.entries.clear();return false;}}
 a.file=f;return true;
}
void initialize(Archives& all){
 if(all.tried)return;all.tried=true;
 // Shared outer directories must exist before opening a nested course. The
 // root archive names bypass the virtual stdio namespace, avoiding recursion.
 for(unsigned i=1;i<all.list.size();++i)load(all.list[i]);
 load(all.list[0],&all.list[4],&all.list[5]);
}
// With the lock held: the archive holding path, or null.
Archive* lookup(Archives& all,const char* path,const Entry** entry){
 initialize(all);
 for(auto& a:all.list)if(a.file)if(const Entry* e=a.find(path)){*entry=e;return &a;}
 return nullptr;
}
}
void open(){auto& all=archives();LightLock_Lock(&all.lock);const Entry* e=nullptr;lookup(all,"",&e);LightLock_Unlock(&all.lock);}
void selectCourse(const char* content){
 auto& all=archives();LightLock_Lock(&all.lock);
 initialize(all);
 auto& course=all.list[0];
 const std::string path=content&&*content?std::string("packs/")+content+".pak":"";
 if(course.path!=path){
  if(course.file)std::fclose(course.file);
  course.file=nullptr;course.entries.clear();course.names.clear();course.path=path;
  if(all.tried)load(course,&all.list[4],&all.list[5]);
 }
 LightLock_Unlock(&all.lock);
}
void close(){
 auto& all=archives();LightLock_Lock(&all.lock);
 for(auto& a:all.list){if(a.file)std::fclose(a.file);a.file=nullptr;a.entries.clear();a.names.clear();}
 all.tried=false;LightLock_Unlock(&all.lock);
}
bool contains(const char* path){auto& all=archives();LightLock_Lock(&all.lock);const Entry* e=nullptr;const bool found=lookup(all,path,&e);LightLock_Unlock(&all.lock);return found;}
long size(const char* path){auto& all=archives();LightLock_Lock(&all.lock);const Entry* e=nullptr;const long result=lookup(all,path,&e)?long(e->size):-1;LightLock_Unlock(&all.lock);return result;}
bool readInto(const char* path,void* destination,size_t bytes){
 auto& all=archives();LightLock_Lock(&all.lock);
 const Entry* e=nullptr;Archive* a=lookup(all,path,&e);
 const bool ok=a&&e->size==bytes&&std::fseek(a->file,long(e->offset),SEEK_SET)==0&&std::fread(destination,1,bytes,a->file)==bytes;
 LightLock_Unlock(&all.lock);return ok;
}
bool readRange(const char* path,size_t offset,void* destination,size_t bytes){
 auto& all=archives();LightLock_Lock(&all.lock);
 const Entry* e=nullptr;Archive* a=lookup(all,path,&e);
 const bool ok=a&&offset<=e->size&&bytes<=e->size-offset&&std::fseek(a->file,long(e->offset+offset),SEEK_SET)==0&&std::fread(destination,1,bytes,a->file)==bytes;
 LightLock_Unlock(&all.lock);return ok;
}
bool read(const char* path,std::vector<uint8_t>& out){
 if(path&&(!std::strncmp(path,"models/jugem_lamp_",18)||!std::strncmp(path,"textures/jugem_lamp_",20))&&readJudgeLamp(path,out))return true;
 if(path&&(!std::strncmp(path,"models/rain_",12)||!std::strncmp(path,"textures/rain_",14))&&rainAsset(path,out))return true;
 auto& all=archives();LightLock_Lock(&all.lock);
 const Entry* entry=nullptr;Archive* archive=lookup(all,path,&entry);
 bool ok=false;
 if(archive){
  out.resize(entry->size);
  ok=std::fseek(archive->file,long(entry->offset),SEEK_SET)==0&&
      std::fread(out.data(),1,out.size(),archive->file)==out.size();
 }
 LightLock_Unlock(&all.lock);return ok;
}
namespace {
struct FileView {FILE* file;long base,size,position=0;};
#ifdef _READ_WRITE_BUFSIZE_TYPE
using ViewReadCount=_READ_WRITE_BUFSIZE_TYPE;
#else
using ViewReadCount=int;
#endif
int viewRead(void* cookie,char* destination,ViewReadCount count){
 auto& v=*static_cast<FileView*>(cookie);if(count<=0||v.position>=v.size)return 0;
 const auto bytes=std::min<std::size_t>(std::size_t(count),std::size_t(v.size-v.position));
 if(std::fseek(v.file,v.base+v.position,SEEK_SET)){errno=EIO;return -1;}
 const auto n=std::fread(destination,1,bytes,v.file);v.position+=long(n);
 if(!n&&std::ferror(v.file)){errno=EIO;return -1;}return int(n);
}
fpos_t viewSeek(void* cookie,fpos_t offset,int whence){
 auto& v=*static_cast<FileView*>(cookie);
 const long base=whence==SEEK_SET?0:whence==SEEK_CUR?v.position:whence==SEEK_END?v.size:-1;
 if(base<0||offset< -fpos_t(base)||offset>fpos_t(std::numeric_limits<long>::max()-base)){errno=EINVAL;return fpos_t(-1);}
 v.position=base+long(offset);return fpos_t(v.position);
}
int viewClose(void* cookie){auto* v=static_cast<FileView*>(cookie);const int result=std::fclose(v->file);delete v;return result;}
FILE* fileView(const char* archive,const Entry& entry){
 if(std::uint64_t(entry.offset)+entry.size>std::uint64_t(std::numeric_limits<long>::max()))return nullptr;
 auto* backing=std::fopen(archive,"rb");if(!backing)return nullptr;
 std::setvbuf(backing,nullptr,_IONBF,0);
 auto* view=new FileView{backing,long(entry.offset),long(entry.size)};
 FILE* file=funopen(view,viewRead,nullptr,viewSeek,viewClose);
 if(!file)viewClose(view);
 return file;
}
}
FILE* openFile(const char* path,const char* mode){
 if(!path||!mode||(std::strcmp(mode,"r")&&std::strcmp(mode,"rb")))return nullptr;
 // Writable save/config paths are deliberately outside this namespace.
 if(const auto* root=std::strstr(path,"/rd-3ds/"))path=root+8;
 while(*path=='/')++path;
 if(std::strncmp(path,"models/",7)&&std::strncmp(path,"textures/",9)&&std::strncmp(path,"Race/",5))return nullptr;
 auto& all=archives();LightLock_Lock(&all.lock);const Entry* unused=nullptr;lookup(all,"",&unused);
 const Archive* source=&all.list[3];
 const auto* entry=source->find(path);
#ifdef MKW_SLOT_BUILD
 // Slot archives and model lists are streamed before opening the nested pack.
 for(unsigned i=4;!entry&&i<all.list.size();++i){
  source=&all.list[i];entry=source->find(path);
 }
#endif
 const Entry copy=entry?*entry:Entry{};LightLock_Unlock(&all.lock);
 if(!entry||std::uint64_t(copy.offset)+copy.size>std::uint64_t(std::numeric_limits<long>::max()))return nullptr;
 return fileView(source->path.c_str(),copy);
}
}
