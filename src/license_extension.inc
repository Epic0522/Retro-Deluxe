// Included inside license_save.cpp's private namespace. rdext.dat contains
// keyed extension records; retail cup slots remain exclusively in rksys.dat.
using ExtensionBytes=std::vector<unsigned char>;
using ExtensionSlots=std::array<ExtensionBytes,4>;
constexpr unsigned ExtensionKeySize=CourseKeySize,ExtensionCupKeySize=64;
struct ExtensionCourse {std::string key;std::uint32_t time=0,plays=0;};
struct ExtensionCup {std::string key;std::array<std::uint32_t,4> results{};};
struct ExtensionBattle {std::string key;std::uint32_t plays=0;};
struct ExtensionLicense {
 bool erased=false;
 std::array<unsigned char,8> identity{};
 std::string selected;
 unsigned battleStage=0;
 std::vector<ExtensionCourse> courses;
 std::vector<ExtensionCup> cups;
 std::vector<ExtensionBattle> battles;
};
std::uint32_t extensionChecksum(const unsigned char* data,std::size_t size){
 std::uint32_t c=2166136261u;for(std::size_t i=0;i<size;++i)c=(c^data[i])*16777619u;return c;
}
struct ExtensionReader {
 const ExtensionBytes& data;std::size_t at=0;bool good=true;
 unsigned word(){if(data.size()-at<4){good=false;return 0;}const auto n=be32(data.data()+at);at+=4;return n;}
 std::string key(unsigned size,bool empty=false){
  if(data.size()-at<size){good=false;return {};}
  const auto* p=data.data()+at;at+=size;unsigned n=0;while(n<size&&p[n])++n;
  if(n==size||(!n&&!empty)){good=false;return {};}
  for(unsigned i=0;i<n;++i)if(p[i]<32||p[i]>126)good=false;
  for(unsigned i=n;i<size;++i)if(p[i])good=false;
  return std::string(reinterpret_cast<const char*>(p),n);
 }
};
bool decodeExtension(const ExtensionBytes& bytes,ExtensionLicense& value){
 ExtensionReader r{bytes};const auto state=r.word();
 if(!r.good||bytes.size()-r.at<8||(state!=1&&state!=2))return false;
 std::copy_n(bytes.data()+r.at,8,value.identity.begin());r.at+=8;
 value.erased=state==2;if(value.erased)return r.at==bytes.size();
 value.selected=r.key(ExtensionKeySize);value.battleStage=r.word();
 auto count=r.word();if(!r.good||count>8192)return false;
 std::set<std::string> keys;
 for(unsigned i=0;i<count;++i){ExtensionCourse v;v.key=r.key(ExtensionKeySize);v.time=r.word();v.plays=r.word();
  if(!r.good||!keys.insert(v.key).second)return false;value.courses.push_back(std::move(v));}
 count=r.word();if(!r.good||count>2048)return false;keys.clear();
 for(unsigned i=0;i<count;++i){ExtensionCup v;v.key=r.key(ExtensionCupKeySize);for(auto& n:v.results)n=r.word();
  for(auto n:v.results)if(n&&(!(n&255)||(n&255)>12||(n>>8)>8))return false;
  if(!r.good||!keys.insert(v.key).second)return false;value.cups.push_back(std::move(v));}
 count=r.word();if(!r.good||count>1024)return false;keys.clear();
 for(unsigned i=0;i<count;++i){ExtensionBattle v;v.key=r.key(ExtensionKeySize);v.plays=r.word();
  if(!r.good||!keys.insert(v.key).second)return false;value.battles.push_back(std::move(v));}
 return r.good&&r.at==bytes.size();
}
bool readExtensionSlots(const std::string& path,ExtensionSlots& slots){
 FILE* file=std::fopen(path.c_str(),"rb");if(!file)return false;
 if(std::fseek(file,0,SEEK_END)){std::fclose(file);return false;}
 const auto size=std::ftell(file);
 if(size<36||size>4*1024*1024||std::fseek(file,0,SEEK_SET)){std::fclose(file);return false;}
 ExtensionBytes data(size);bool ok=std::fread(data.data(),1,data.size(),file)==data.size()&&!std::ferror(file);std::fclose(file);
 if(!ok||std::memcmp(data.data(),"RDEXT001",8)||be32(data.data()+8)!=1||be32(data.data()+12)!=4||
    be32(data.data()+data.size()-4)!=extensionChecksum(data.data(),data.size()-4))return false;
 ExtensionSlots candidate;std::size_t at=16;
 for(auto& slot:candidate){
  if(data.size()-4-at<4)return false;const unsigned length=be32(data.data()+at);at+=4;
  if(length>data.size()-4-at)return false;
  slot.assign(data.begin()+at,data.begin()+at+length);at+=length;
  if(length){ExtensionLicense decoded;if(!decodeExtension(slot,decoded))return false;}
 }
 if(at!=data.size()-4)return false;slots=std::move(candidate);return true;
}
bool unsupportedExtension(const std::string& path){
 FILE* file=std::fopen(path.c_str(),"rb");if(!file)return false;
 unsigned char header[16]{};const auto count=std::fread(header,1,sizeof header,file);std::fclose(file);
 return count==sizeof header&&!std::memcmp(header,"RDEXT",5)&&
     (std::memcmp(header,"RDEXT001",8)||be32(header+8)!=1);
}
bool extensionWritable(const char* root){
 const auto path=std::string(root)+"/rdext.dat",backup=path+".bak";
 if(unsupportedExtension(path)||unsupportedExtension(backup))return false;
 ExtensionSlots slots;
 return readExtensionSlots(path,slots)||readExtensionSlots(backup,slots)||(!exists(path)&&!exists(backup));
}
unsigned extensionCourse(const std::string& key){
 for(unsigned i=0;i<CourseCount;++i)if(key==Courses[i].content)return i;
 return CourseCount;
}
bool loadExtension(const char* root,unsigned slot,LicenseSave& save){
 ExtensionSlots slots;const auto path=std::string(root)+"/rdext.dat";
 if(!(readExtensionSlots(path,slots)||readExtensionSlots(path+".bak",slots))||slot>=slots.size()||slots[slot].empty())return false;
 ExtensionLicense data;if(!decodeExtension(slots[slot],data))return false;
 // An initialized slot is authoritative even after erasure/identity changes.
 // It must not resurrect an older companion file for a recreated license.
 if(data.erased||data.identity!=save.miiId)return true;
 for(const auto& row:data.courses){
  const unsigned i=extensionCourse(row.key);if(i>=CourseCount||Courses[i].battle)continue;
  if(row.time&&(!save.times[i]||row.time<save.times[i]))save.times[i]=row.time;
  save.records.courses[i]=std::max(save.records.courses[i],row.plays);
 }
 for(const auto& row:data.cups)for(unsigned cup=0;cup<RaceCupCount;++cup)
  if(retailCupForRd(cup)<0&&row.key==Courses[cup*4].cup)
   for(unsigned cc=0;cc<4;++cc)save.cups[cc*RaceCupCount+cup]=row.results[cc];
 for(const auto& row:data.battles)for(unsigned i=0;i<BattleCourseCount;++i)
  if(row.key==Courses[RaceCourseCount+i].content)save.records.battleStages[i]=row.plays;
 restoreSelectedCourse(data.selected.c_str(),save.settings);
 if(data.battleStage<BattleCourseCount)save.settings.battleStage=data.battleStage;
 return true;
}
void extensionWord(ExtensionBytes& bytes,unsigned n){const auto at=bytes.size();bytes.resize(at+4);put32(bytes.data()+at,n);}
bool extensionKey(ExtensionBytes& bytes,const std::string& key,unsigned size){
 if(key.empty()||key.size()>=size)return false;
 const auto at=bytes.size();bytes.resize(at+size);std::copy(key.begin(),key.end(),bytes.begin()+at);return true;
}
bool encodeExtension(const ExtensionLicense& value,ExtensionBytes& bytes){
 extensionWord(bytes,value.erased?2:1);bytes.insert(bytes.end(),value.identity.begin(),value.identity.end());
 if(value.erased)return true;
 if(!extensionKey(bytes,value.selected,ExtensionKeySize))return false;extensionWord(bytes,value.battleStage);
 extensionWord(bytes,value.courses.size());
 for(const auto& row:value.courses){if(!extensionKey(bytes,row.key,ExtensionKeySize))return false;extensionWord(bytes,row.time);extensionWord(bytes,row.plays);}
 extensionWord(bytes,value.cups.size());
 for(const auto& row:value.cups){if(!extensionKey(bytes,row.key,ExtensionCupKeySize))return false;for(auto n:row.results)extensionWord(bytes,n);}
 extensionWord(bytes,value.battles.size());
 for(const auto& row:value.battles){if(!extensionKey(bytes,row.key,ExtensionKeySize))return false;extensionWord(bytes,row.plays);}
 return true;
}
bool writeExtension(const char* root,unsigned slot,const LicenseSave& save){
 if(slot>=4||!extensionWritable(root))return false;
 const auto path=std::string(root)+"/rdext.dat",backup=path+".bak",temporary=path+".tmp";
 ExtensionSlots slots;const bool primary=readExtensionSlots(path,slots);
 if(!primary&&!readExtensionSlots(backup,slots)&&(exists(path)||exists(backup)))return false;
 ExtensionLicense value;
 // Rebuild only this license's live, nonempty records. Old resource keys,
 // retired variants and duplicate battle rows are not reserved disk slots.
 // The other three license payloads remain byte-for-byte untouched.
 value.erased=!save.occupied;value.identity=save.miiId;
 const unsigned selected=savedCourse(save.settings.course,save.settings.courseVariant);
 value.selected=Courses[selected].content;value.battleStage=save.settings.battleStage;
 for(unsigned i=0;i<CourseCount;++i){
  if(Courses[i].battle||(!save.times[i]&&!save.records.courses[i]))continue;
  const ExtensionCourse row{Courses[i].content,save.times[i],save.records.courses[i]};
  value.courses.push_back(row);
 }
 // Never serialize the mapped eight retail cups into the extension file.
 for(unsigned cup=0;cup<RaceCupCount;++cup)if(retailCupForRd(cup)<0){
  const auto* key=Courses[cup*4].cup;
  ExtensionCup row;row.key=key;for(unsigned cc=0;cc<4;++cc)row.results[cc]=save.cups[cc*RaceCupCount+cup];
  if(std::any_of(row.results.begin(),row.results.end(),[](auto n){return n!=0;}))value.cups.push_back(row);
 }
 for(unsigned i=0;i<BattleCourseCount;++i){
  const auto* key=Courses[RaceCourseCount+i].content;
  ExtensionBattle row{key,save.records.battleStages[i]};
  if(row.plays)value.battles.push_back(row);
 }
 ExtensionBytes payload;if(!encodeExtension(value,payload))return false;slots[slot]=std::move(payload);
 ExtensionBytes bytes{'R','D','E','X','T','0','0','1'};extensionWord(bytes,1);extensionWord(bytes,4);
 for(const auto& data:slots){extensionWord(bytes,data.size());bytes.insert(bytes.end(),data.begin(),data.end());}
 extensionWord(bytes,extensionChecksum(bytes.data(),bytes.size()));
 FILE* file=std::fopen(temporary.c_str(),"wb");if(!file)return false;std::setvbuf(file,nullptr,_IONBF,0);
 bool ok=std::fwrite(bytes.data(),1,bytes.size(),file)==bytes.size();if(std::fflush(file))ok=false;if(std::fclose(file))ok=false;
 if(!ok){std::remove(temporary.c_str());return false;}
 if(primary){if(exists(backup)&&std::remove(backup.c_str()))return false;if(std::rename(path.c_str(),backup.c_str()))return false;}
 else if(exists(path)&&std::remove(path.c_str()))return false;
 if(std::rename(temporary.c_str(),path.c_str()))return false;
 if(!save.occupied&&exists(backup)&&std::remove(backup.c_str()))return false;
 return true;
}
