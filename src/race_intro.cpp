#include <mkw/race_intro.hpp>
#include <game/field/RailInterpolator.hh>
#include <game/field/RailManager.hh>
#include <game/system/CourseMap.hh>
#include <cmath>
#include <cstring>
#include <utility>

namespace mkw {
namespace K=Kinoko;
namespace {
std::uint16_t be16(const std::uint8_t* p){return std::uint16_t(unsigned(p[0])<<8|p[1]);}
std::uint32_t be32(const std::uint8_t* p){return std::uint32_t(p[0])<<24|std::uint32_t(p[1])<<16|std::uint32_t(p[2])<<8|p[3];}
float bef(const std::uint8_t* p){const std::uint32_t v=be32(p);float f;std::memcpy(&f,&v,4);return f;}
Vec3 bev(const std::uint8_t* p){return {bef(p),bef(p+4),bef(p+8)};}
// 0x8088DD44: CAME speeds are hundredths of a unit (or degree) per frame.
constexpr float SpeedScale=.01f;
// 0x8088DD74: the path camera's rail starts at this velocity.
constexpr float InitialRailVelocity=10.f;
constexpr std::size_t EntrySize=0x48;
// RMX Choco Island 2: both rail speeds and the look-at vectors were left
// zero. Identify these three rails by their original KMP starts and times.
bool chocoRail(unsigned route,float time){
 constexpr float starts[]={-6455.f,-32303.f,-3837.f}, durations[]={200.f,294.f,257.f};
 if(route<1||route>3||time!=durations[route-1])return false;
 const auto points=K::Field::RailManager::Instance()->rail(route)->points();
 return points.size()==2&&!points[0].setting[0]&&!points[1].setting[0]&&
        std::abs(points[0].pos.x-starts[route-1])<1.f;
}
Vec3 chocoView(unsigned route,Vec3 eye){
 if(route==1)return {eye.x-4600.f,10000.f,-13600.f};
 if(route==2)return {eye.x+4300.f,10000.f,-13900.f};
 return {-3700.f,10000.f,eye.z+4000.f};
}
}

RaceIntro::RaceIntro()=default;
RaceIntro::~RaceIntro()=default;

bool RaceIntro::load(const void* data,std::size_t size){
 stop();cameras_.clear();opening_=-1;
 const auto* k=static_cast<const std::uint8_t*>(data);
 if(!k||size<0x10||std::memcmp(k,"RKMD",4))return false;
 const unsigned sections=be16(k+8),header=be16(k+0xa);
 if(0x10+std::size_t(sections)*4>size)return false;
 for(unsigned i=0;i<sections;++i){
  const std::size_t at=std::size_t(header)+be32(k+0x10+i*4);
  if(at+8>size||std::memcmp(k+at,"CAME",4))continue;
  const unsigned count=be16(k+at+4);
  if(at+8+count*EntrySize>size)return false;
  for(unsigned c=0;c<count;++c){
   const auto* e=k+at+8+c*EntrySize;Camera cam;
   cam.type=e[0];cam.next=e[1];cam.route=e[3];
   cam.pathSpeed=be16(e+4);cam.fovSpeed=be16(e+6);cam.viewSpeed=be16(e+8);
   cam.position=bev(e+0xc);cam.fovStart=bef(e+0x24);cam.fovEnd=bef(e+0x28);
   cam.viewStart=bev(e+0x2c);cam.viewEnd=bev(e+0x38);cam.time=bef(e+0x44);
   cameras_.push_back(cam);
  }
  // CourseMap caches getCamera(MapdataCameraAccessor::getExtraValue()) as
  // the opening camera: the section header's first extra byte.
  const unsigned first=k[at+6];
  if(first<cameras_.size())opening_=int(first);
  break;
 }
 // Sweet Sweet Canyon Optimized (122_1) has opening CAME and POTI
 // coordinates outside the playable mesh. Keep the original chain and
 // shot durations. Only replace the opening poses, never the shared rails.
 if(opening_==14&&cameras_.size()==25&&cameras_[14].next==12&&cameras_[12].next==13&&
    cameras_[14].route==6&&cameras_[13].route==9&&
    cameras_[14].time==220&&cameras_[12].time==257&&cameras_[13].time==294&&
    std::abs(cameras_[14].position.x-575618.3125f)<1.f&&
    std::abs(cameras_[12].position.z-403979.2f)<1.f){
  auto place=[&](int i,Vec3 from,Vec3 to,Vec3 look,Vec3 end,float fov,float zoom){
   auto& c=cameras_[i];c.localPath=true;c.position=from;c.localEnd=to;
   c.viewStart=look;c.viewEnd=end;c.fovStart=fov;c.fovEnd=zoom;
  };
  place(14,{-17000,32000,-7000},{-10000,31000,4400},{8000,22000,-8000},{11000,21800,-1800},58,58);
  place(12,{23200,27000,36100},{18200,26800,39300},{9300,21600,31500},{7500,22100,30500},55,52);
  place(13,{20000,28300,28800},{19600,22100,23300},{19800,19800,17500},{19700,19800,17200},53,46);
 }
 return opening_>=0;
}

unsigned RaceIntro::frames()const{
 unsigned total=0,guard=0;
 for(int i=opening_;i>=0&&std::size_t(i)<cameras_.size()&&guard<cameras_.size();++guard){
  total+=unsigned(std::ceil(cameras_[i].time));
  const unsigned next=cameras_[i].next;i=next<cameras_.size()?int(next):-1;
 }
 return total;
}

void RaceIntro::start(){
 stop();frame_=0;
 if(opening_<0)return;
 active_=true;shots_=0;begin(opening_);
 // Nothing is shown before the first tick positions the camera; start from
 // the authored placement so an early frame is never undefined.
 const auto& c=cameras_[current_];
 eye_=rail_?Vec3{rail_->curPos().x,rail_->curPos().y,rail_->curPos().z}:c.position;
 target_=rail_&&chocoRail(c.route,c.time)?chocoView(c.route,eye_):c.viewStart;appliedFov_=c.fovStart;
}

std::vector<IntroPathFrame> RaceIntro::previewFrames()const{
 RaceIntro probe;probe.cameras_=cameras_;probe.opening_=opening_;probe.start();
 std::vector<IntroPathFrame> result;if(!probe.active())return result;
 result.push_back({probe.eye(),probe.target(),probe.fov(),probe.shot()});
 while(probe.active()&&result.size()<4096){const int shot=probe.shot();probe.step();result.push_back({probe.eye(),probe.target(),probe.fov(),shot});}
 return result;
}

void RaceIntro::stop(){rail_.reset();active_=false;current_=-1;}

// Director camera switch (PAL 0x805AD924) and the shot's state init.
void RaceIntro::begin(int index){
 current_=index;elapsed_=0;
 const auto& c=cameras_[index];
 fov_=c.fovStart;
 // 0x805ADA28 / 0x805ADB40: the view point restarts at viewStart.
 const Vec3 delta=c.viewEnd-c.viewStart;
 viewDistance_=std::sqrt(delta.z*delta.z+delta.x*delta.x+delta.y*delta.y);
 viewOffset_={};
 rail_.reset();
 if(c.localPath||c.type!=5)return;
 // 0x805ADB40: the route's interpolator (created with speed 0 by RailManager),
 // restarted at its first point, velocity 10, stopping at the path's end.
 auto* map=K::System::CourseMap::Instance();auto* rails=K::Field::RailManager::Instance();
 if(!map||!rails||c.route>=map->getPointInfoCount()||rails->rail(c.route)->pointCount()<2)return;
 if(map->getPointInfo(c.route)->setting(0))rail_.reset(new K::Field::RailSmoothInterpolator(0.f,c.route));
 else rail_.reset(new K::Field::RailLinearInterpolator(0.f,c.route));
 rail_->init(0.f,0);rail_->setCurrVel(InitialRailVelocity);rail_->setStopAtEnd(true);
}

void RaceIntro::step(){
 if(!active_)return;
 ++frame_;
 const auto& c=cameras_[current_];
 // Shot position. Type 5 (0x805ADCB0): velocity is the route points' first
 // setting, lerped by segment progress, then the rail advances. Type 4
 // (0x805ADAE4) holds its authored position.
 if(c.localPath){
  const float t=(elapsed_+1.f)/c.time;
  eye_=c.position+(c.localEnd-c.position)*t;
  target_=c.viewStart+(c.viewEnd-c.viewStart)*t;
  appliedFov_=c.fovStart+(c.fovEnd-c.fovStart)*t;
 }else{
  if(rail_){
   const auto points=K::Field::RailManager::Instance()->rail(c.route)->points();
   const auto speed=[&](int i){return i>=0&&std::size_t(i)<points.size()?float(points[i].setting[0]):0.f;};
   const float from=speed(rail_->curPointIdx()),to=speed(rail_->nextPointIdx());
   float velocity=from+(to-from)*rail_->segmentT();
   if(chocoRail(c.route,c.time))velocity=(points[1].pos-points[0].pos).length()/c.time;
   rail_->setCurrVel(velocity);
   rail_->calc();
   const auto& p=rail_->curPos();eye_={p.x,p.y,p.z};
  }else eye_=c.position;
  // FOV (0x805A9D50): steps toward fovEnd, clamped to the authored range.
  if(c.fovSpeed){
   float low=c.fovStart,high=c.fovEnd,sign=1.f;
   if(high<low){sign=-1.f;std::swap(low,high);}
   const float next=fov_+SpeedScale*sign*float(c.fovSpeed);
   fov_=next<low?low:next>high?high:next;
  }else fov_=c.fovStart;
  appliedFov_=fov_;
  // View point (0x805AA9FC): moves from viewStart toward viewEnd, stopping there.
  if(c.viewSpeed){
   if(0.f<viewDistance_){
    const Vec3 delta=c.viewEnd-c.viewStart;Vec3 dir=delta;
    const float len=std::sqrt(dir.x*dir.x+dir.y*dir.y+dir.z*dir.z);
    if(len>0.f)dir=dir*(1.f/len);
    const float step=SpeedScale*float(c.viewSpeed);
    viewOffset_={viewOffset_.x+step*dir.x,viewOffset_.y+step*dir.y,viewOffset_.z+step*dir.z};
    const float moved=std::sqrt(viewOffset_.z*viewOffset_.z+viewOffset_.x*viewOffset_.x+viewOffset_.y*viewOffset_.y);
    if(viewDistance_<moved)viewOffset_=delta;
   }
   target_=c.viewStart+viewOffset_;
  }else target_=c.viewStart;
  if(rail_&&chocoRail(c.route,c.time))target_=chocoView(c.route,eye_);
 }
 // Director (0x805AD5C8): each shot lasts `time` frames, then `next` starts;
 // the last shot ends the preview. A malformed loop still ends.
 elapsed_+=1.f;
 if(c.time<=elapsed_){
  if(c.next<cameras_.size()&&++shots_<64)begin(c.next);
  else stop();
 }
}
}
