#include <mkw/intro_motion.hpp>
// Offline scene sampling uses the same KMP camera rails and object simulation
// as the game. Karts provide native scene state but have no rendered assets.
#include <mkw/race_intro.hpp>
#include "preview-host/scene_objects.hpp"
#include <game/field/CollisionDirector.hh>
#include <mkw/race_grid.hpp>
#include <mkw/coin_battle_runtime.hpp>
#include <game/field/ObjectDirector.hh>
#include <game/field/ObjectDrivableDirector.hh>
#include <game/system/CourseMap.hh>
#include <game/system/RaceConfig.hh>
#include <game/kart/KartObjectManager.hh>
#include <egg/core/ExpHeap.hh>
#include <egg/core/SceneManager.hh>
#include <host/SceneCreatorDynamic.hh>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <vector>
namespace mkw {unsigned CoinBattleRuntime::targetCount()const{return 0;}bool CoinBattleRuntime::targetPosition(unsigned,Vec3&)const{return false;}void CoinBattleRuntime::failedRegistration(unsigned)const{}}
using namespace Kinoko;
static const char* archive;
static unsigned slot;
static bool battlePreview=false;
static mkw::RaceGrid grid;
static bool validBattleOverview(const std::vector<char>& data,bool requireMissing){
 const auto* p=reinterpret_cast<const unsigned char*>(data.data());const auto size=data.size();
 auto u16=[&](size_t i){return unsigned(p[i])<<8|p[i+1];};
 auto u32=[&](size_t i){return unsigned(p[i])<<24|unsigned(p[i+1])<<16|unsigned(p[i+2])<<8|p[i+3];};
 if(size<16||std::memcmp(p,"RKMD",4)||u32(4)!=size)return false;
 const unsigned count=u16(8),header=u16(10);if(!count||16+size_t(count)*4>size||header<16+size_t(count)*4||header>size)return false;
 bool found=false;size_t last=header;
 for(unsigned i=0;i<count;++i){
  const size_t at=size_t(header)+u32(16+i*4),end=i+1<count?size_t(header)+u32(16+(i+1)*4):size;
  if(at<last||at>size||end>size||end<at||end-at<8)return false;last=end;
  if(!std::memcmp(p+at,"CAME",4)){
   if(found||(requireMissing&&p[at+6]!=255)||size_t(u16(at+4))*72>end-at-8)return false;found=true;
  }
 }
 return found;
}
static void configure(System::RaceConfig* config,void*){
 auto& scene=config->raceScenario();scene.course=static_cast<Course>(slot);scene.courseArchive=archive;
 scene.engineClass=2;scene.gameMode=battlePreview?System::RaceConfig::Scenario::GameMode::Battle:System::RaceConfig::Scenario::GameMode::Versus;
 grid.configure(*config,0,1);
}
int main(int argc,char** argv){
 assert(argc==6||argc==7||argc==8||argc==13);const bool fallback=argc==13;
 const bool siblingCamera=argc==8&&std::string(argv[6])=="--camera-kmp";
 if(argc==8&&!siblingCamera)return 2;
 const bool mapSnapshot=argc==7&&std::string(argv[6])=="--map-snapshot";
 if(argc==7&&!mapSnapshot)return 2;
 const bool overview=fallback&&std::string(argv[6])=="--battle-overview";
 if(fallback&&!overview&&std::string(argv[6])!="--battle-fallback")return 2;
 mkw::Vec3 fallbackEye{},fallbackTarget{};
 if(fallback){float* values[]={&fallbackEye.x,&fallbackEye.y,&fallbackEye.z,&fallbackTarget.x,&fallbackTarget.y,&fallbackTarget.z};
  for(unsigned i=0;i<6;++i){char* end=nullptr;*values[i]=std::strtof(argv[7+i],&end);if(!end||*end||!std::isfinite(*values[i]))return 2;}}
 archive=argv[1];slot=std::strtoul(argv[2],nullptr,10);
 // Keep accepted map snapshots unchanged; menu films use the battle mode
 // that owns these ten retail slots and their object presence conditions.
 battlePreview=!mapSnapshot&&slot>=32&&slot<=41;
 std::ifstream input(argv[3],std::ios::binary);std::vector<char> kmp{std::istreambuf_iterator<char>(input),{}};
 if(fallback&&(!battlePreview||!validBattleOverview(kmp,!overview)))return 2;
 auto* memory=std::malloc(MEMORY_SPACE_SIZE);auto* heap=EGG::ExpHeap::create(memory,MEMORY_SPACE_SIZE,DEFAULT_OPT);
 heap->becomeCurrentHeap();EGG::SceneManager::SetRootHeap(heap);
 System::RaceConfig::RegisterInitCallback(configure,nullptr);Host::SceneCreatorDynamic creator;
 EGG::SceneManager scenes(&creator);scenes.changeScene(0);
 std::vector<char> cameraKmp;
 if(siblingCamera){std::ifstream camera(argv[7],std::ios::binary);cameraKmp={std::istreambuf_iterator<char>(camera),{}};if(cameraKmp.empty())return 2;}
 mkw::RaceIntro intro;const auto& opening=siblingCamera?cameraKmp:kmp;
 const bool hasIntro=intro.load(opening.data(),opening.size());
 if(!mapSnapshot&&((fallback&&hasIntro&&!overview)||(!fallback&&(!hasIntro||!intro.frames()))))return 2;
 std::string content=argv[1];content=content.substr(content.find_last_of('/')+1);content.resize(content.size()-4);
 preview::loadObjects(slot,content.c_str(),mapSnapshot);
 if(mapSnapshot){
  FILE* output=std::fopen(argv[4],"wb");assert(output);
  std::fwrite("PVO2",1,4,output);preview::writeModels(output);
  // Tick zero is reproducible. The near-vertical view is only for presenters
  // that require a view basis; map rasterization uses the existing XZ frame.
  preview::frameObjects(0,{0,1000000,1},{0,0,0},output,true);
  assert(!std::ferror(output));std::fclose(output);return 0;
 }
 mkw::IntroMeshClearance scenery;preview::addScenery(scenery);
 // Offline moving-object envelopes supplement the static scenery planner.
 std::ifstream envelopes(std::string(argv[4])+".obstacles",std::ios::binary);
 mkw::Vec3 triangle[3];
 while(envelopes.read(reinterpret_cast<char*>(triangle),sizeof(triangle)))scenery.add(triangle[0],triangle[1],triangle[2]);
 scenery.build();
 auto query=[](void* context,float radius,mkw::Vec3 center,mkw::Vec3& out){
  EGG::Vector3f push;bool wall=false;
  bool hit=Field::CollisionDirector::Instance()->checkCameraSphere(radius,{center.x,center.y,center.z},{center.x,center.y,center.z},push,wall);
  out={push.x,push.y,push.z};mkw::Vec3 visible;
  if(static_cast<mkw::IntroMeshClearance*>(context)->correction(radius,center,visible)){if(mkw::dot(visible,visible)>mkw::dot(out,out))out=visible;hit=true;}
  return hit;
 };
 mkw::IntroClearancePath clearance;
 mkw::IntroMotionPath motion;
 auto sight=[](void* context,mkw::Vec3 eye,mkw::Vec3 target){return static_cast<mkw::IntroMeshClearance*>(context)->occludes(eye,target);};
 if(!fallback){
  const auto path=intro.previewFrames();clearance.build(path,query,&scenery,(content=="rd_dx_64_0"||content=="rd_dx_13_0"||content=="rd_dx_50_0")?sight:nullptr,65536.f);
  std::printf("Camera path frames=%u unresolved=%u\n",clearance.frames(),clearance.residual());
  if(clearance.residual())return 2;
  const std::string cache=std::string(argv[4])+".icam";
  FILE* planned=std::fopen(cache.c_str(),"wb");assert(planned);std::fwrite("ICAM",1,4,planned);
  const unsigned version=1,count=clearance.frames();std::fwrite(&version,4,1,planned);std::fwrite(&count,4,1,planned);
  for(unsigned i=0;i<count;++i){const auto eye=clearance.offset(i),target=clearance.targetOffset(i);std::fwrite(&eye,4,3,planned);std::fwrite(&target,4,3,planned);}std::fclose(planned);
  motion.build(intro.previewFrames(),clearance);
  std::printf("Motion speed-limited frames=%u\n",motion.changed());
  intro.start();
 }
 const auto* map=System::CourseMap::Instance();
 std::vector<const Field::ObjectBase*> objects(map->getGeoObjCount());
 std::map<const System::MapdataGeoObj*,unsigned> indices;
 for(unsigned i=0;i<objects.size();++i)indices[map->getGeoObj(i)]=i;
 auto assign=[&](const auto& list){for(const auto* object:list)if(auto it=indices.find(object->mapObj());it!=indices.end())objects[it->second]=object;};
 assign(Field::ObjectDirector::Instance()->objects());assign(Field::ObjectDrivableDirector::Instance()->objects());
 FILE* output=std::fopen(argv[4],"wb");assert(output);
 const unsigned step=std::strtoul(argv[5],nullptr,10),ticks=fallback?480:intro.frames();if(!step)return 2;const unsigned frames=(ticks+step-1)/step;
 FILE* objectOutput=std::fopen((std::string(argv[4])+".objects").c_str(),"wb");assert(objectOutput);
 std::fwrite("PVO2",1,4,objectOutput);preview::writeModels(objectOutput);
 std::fwrite("PVS1",1,4,output);for(unsigned value:{frames,unsigned(objects.size()),step})std::fwrite(&value,4,1,output);
 for(unsigned tick=0;tick<ticks;++tick){
  auto eye=fallback?fallbackEye:motion.at(intro.frame()).eye;
  const auto target=fallback?fallbackTarget:motion.at(intro.frame()).target;
  if(fallback){
   // This arena has no authored opening camera. Only its offline menu film
   // uses an eight-second overview orbit derived from its KMP arena points.
   const auto d=fallbackEye-fallbackTarget;const float a=float(tick)*6.28318530718f/480.f,c=std::cos(a),s=std::sin(a);
   eye.x=target.x+d.x*c-d.z*s;eye.z=target.z+d.x*s+d.z*c;
  }
  preview::frameObjects(tick,eye,target,tick%step==0?objectOutput:nullptr);
  if(tick%step==0){
   const float camera[]={eye.x,eye.y,eye.z,target.x,target.y,target.z,fallback?55.f:motion.at(intro.frame()).fov};std::fwrite(camera,4,7,output);
   for(unsigned i=0;i<objects.size();++i){
    const auto* geo=map->getGeoObj(i);EGG::Matrix34f placement;
    placement.makeRT(geo->rot()*0.01745329238474369f,geo->pos());
    const auto& matrix=objects[i]?objects[i]->transform():placement;const auto scale=objects[i]?objects[i]->scale():geo->scale();
    const float factors[]={scale.x,scale.y,scale.z,1};float rows[12];
    for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)rows[r*4+c]=matrix[r,c]*factors[c];
    std::fwrite(rows,4,12,output);
   }
  }
  scenes.calc();if(!fallback)intro.step();
 }
 assert(!std::ferror(output));std::fclose(output);std::fclose(objectOutput);if(!fallback)intro.stop();
 std::printf("Sampled %u source camera ticks, %u frames, %zu placements\n",ticks,frames,objects.size());
}
