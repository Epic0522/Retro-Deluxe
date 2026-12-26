#include <mkw/menu_movie.hpp>
#include <mkw/renderer.hpp>
#include <mkw/render_metrics.hpp>
#include <mkw/movie_codec.hpp>
#include <mkw/movie_h264.hpp>
#include <3ds.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

// Official LZ4 is vendored in this existing translation unit so all current
// source-list based builders include the decoder. Unused compressor routines
// are removed by the production function-section linker GC.
#include "../vendor/lz4/lz4.c"

namespace mkw {
namespace {
unsigned u16(const unsigned char* p){return unsigned(p[0])|(unsigned(p[1])<<8);}
std::uint32_t u32(const unsigned char* p){return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
bool powerOfTwo(unsigned n){return n>=8&&n<=1024&&(n&(n-1))==0;}
// ETC1 data is stored in 8x8 texel tiles, one tile row after another from the
// top image row (tex3ds layout). A run of tile rows is one contiguous span.
constexpr unsigned TileSize=8;
}

struct MenuMovie::Impl {
 LightLock lock;
 // Main thread -> stream thread.
 std::string path;bool loop=true,paused=false,prepareOnly=false;std::atomic<bool> closing{false};
 std::uint64_t wantedTicks=0;
 unsigned rowFirst=0,rowEnd=~0u; // tile rows
 // Stream thread -> main thread (published by status).
 std::atomic<int> status{0}; // 0 opening, 1 open, -1 failed
 std::FILE* file=nullptr;
 Texture image;
 std::uint32_t count=0,numerator=0,denominator=0,frameBytes=0,offset=0,width=0,height=0;
 // Single staging buffer owned by the stream thread while Reading and by the
 // main thread while Ready.
 enum Stage {Free,Reading,Ready};
 int stage=Free;
 std::vector<unsigned char> staging;
 moviecodec::Header codec;std::vector<unsigned char> compressedBlock;
 movieh264::Header avc;bool h264=false;std::vector<unsigned char> accessUnit;
 movieh264::Frame firstAccess{};bool firstAccessReady=false;
 std::uint32_t stagedFrame=0;unsigned stagedFirst=0,stagedRows=0;
 std::uint32_t lastFrame=std::numeric_limits<std::uint32_t>::max();unsigned lastFirst=0,lastEnd=0;
 bool fullFrame=false;
 // Main thread only.
 bool hasFrame=false;std::uint32_t current=std::numeric_limits<std::uint32_t>::max();
 Impl(){LightLock_Init(&lock);}
 ~Impl(){if(file)std::fclose(file);}
 std::uint64_t frameFor(std::uint64_t ticks)const{
  const std::uint64_t denominatorTicks=std::uint64_t(denominator)*60;
  const std::uint64_t whole=ticks/denominatorTicks,remainder=ticks%denominatorTicks;
  const std::uint64_t max=std::numeric_limits<std::uint64_t>::max();
  const std::uint64_t part=(remainder*numerator)/denominatorTicks;
  return whole>max/numerator?max:whole*numerator>max-part?max:whole*numerator+part;
 }
 std::uint32_t wantedFrame(std::uint64_t ticks)const{
  const std::uint64_t frame=frameFor(ticks);
  return loop?std::uint32_t(frame%count):frame>=count?count-1:std::uint32_t(frame);
 }
 unsigned rowBytes()const{return width/TileSize*(h264?128:32);} // 4bpp: 8x8 tile = 32 bytes
};

namespace {
#include "menu_movie_h264.inc"
class Streamer {
public:
 static Streamer& instance(){static Streamer value;return value;}
 void add(const std::shared_ptr<MenuMovie::Impl>& stream){
  LightLock_Lock(&lock_);streams_.push_back(stream);
  if(!thread_){s32 priority=0x30;svcGetThreadPriority(&priority,CUR_THREAD_HANDLE);
   // Between the main thread and the general asset loader: frames stay
   // timely while page textures load, and it never preempts frame work.
   thread_=threadCreate(entry,this,32*1024,std::clamp<int>(priority+1,0x18,0x3f),-2,false);}
  if(!thread_)stream->status.store(-1,std::memory_order_release);
  LightLock_Unlock(&lock_);wake();
 }
 void wake(){LightEvent_Signal(&event_);}
 ~Streamer(){
  aptUnhook(&aptHook_);
  if(!thread_)return;
  LightLock_Lock(&lock_);for(auto& s:streams_)s->closing.store(true);LightLock_Unlock(&lock_);
  stopping_.store(true);wake();threadJoin(thread_,std::numeric_limits<std::uint64_t>::max());threadFree(thread_);
 }
private:
 Streamer(){
  LightLock_Init(&lock_);LightEvent_Init(&event_,RESET_ONESHOT);LightEvent_Init(&parked_,RESET_STICKY);
  aptHook(&aptHook_,aptEvent,this);
 }
 static void aptEvent(APT_HookType type,void* context){
  auto& self=*static_cast<Streamer*>(context);
  unsigned pause=0,resume=0;
  if(type==APTHOOK_ONSUSPEND)pause=1;
  else if(type==APTHOOK_ONSLEEP)pause=2;
  else if(type==APTHOOK_ONRESTORE)resume=1;
  else if(type==APTHOOK_ONWAKEUP)resume=2;
  else return;
  if(pause){
   self.pauseReasons_.fetch_or(pause,std::memory_order_release);self.wake();
   // Finish in-flight work and release video file handles before HOME opens
   // its own shared data. The acknowledgement also covers asynchronous open.
   if(self.thread_)LightEvent_Wait(&self.parked_);
  }else{
   LightEvent_Clear(&self.parked_);
   self.pauseReasons_.fetch_and(~resume,std::memory_order_release);self.wake();
  }
 }
 static void entry(void* self){static_cast<Streamer*>(self)->loop();}
 void suspendStreams(){
  decoder_.suspend();
  LightLock_Lock(&lock_);auto list=streams_;LightLock_Unlock(&lock_);
  for(auto& stream:list){
   LightLock_Lock(&stream->lock);
   std::FILE* file=stream->file;stream->file=nullptr;
   LightLock_Unlock(&stream->lock);
   if(file)std::fclose(file);
  }
 }
 void loop(){
  while(!stopping_.load()){
   if(pauseReasons_.load(std::memory_order_acquire)){
    suspendStreams();LightEvent_Signal(&parked_);LightEvent_Wait(&event_);continue;
   }
   LightLock_Lock(&lock_);auto list=streams_;LightLock_Unlock(&lock_);
   bool worked=false;
   for(auto& stream:list){
    if(pauseReasons_.load(std::memory_order_acquire))break;
    worked|=service(*stream);
   }
   LightLock_Lock(&lock_);
   streams_.erase(std::remove_if(streams_.begin(),streams_.end(),[](const auto& s){return s->closing&&!s->file;}),streams_.end());
   LightLock_Unlock(&lock_);
   if(!worked&&!pauseReasons_.load(std::memory_order_acquire))LightEvent_Wait(&event_);
   // This worker outranks AssetLoader on the same core. Several active
   // previews must not consume every idle slice while a page is loading.
   else svcSleepThread(1000000);
  }
  LightLock_Lock(&lock_);auto remaining=std::move(streams_);LightLock_Unlock(&lock_);
  for(auto& s:remaining){decoder_.release(s.get());if(s->file){std::fclose(s->file);s->file=nullptr;}}
 }
 static bool open(MenuMovie::Impl& s,const std::string& path,bool prepareOnly){
  std::FILE* file=std::fopen(path.c_str(),"rb");if(!file)return false;
  std::setvbuf(file,nullptr,_IONBF,0);
  moviecodec::Header header;
  unsigned char magic[4];if(std::fread(magic,1,4,file)!=4){std::fclose(file);return false;}
  s.h264=!std::memcmp(magic,"GMV3",4);
  if(s.h264){if(!movieh264::readHeader(file,s.avc)){std::fclose(file);return false;}header=s.avc.video;}
  else if(!moviecodec::readHeader(file,header)){std::fclose(file);return false;}
  const bool imageReady=s.h264?s.image.initMovieRgb565(header.width,header.height):s.image.initMovieEtc1(header.width,header.height);
  if(!imageReady){std::fclose(file);return false;}
  s.staging.resize(header.frameBytes);
  if(header.compressed)s.compressedBlock.reserve(header.width*32);
  if(s.h264&&prepareOnly)
   s.firstAccessReady=movieh264::readFrame(file,s.avc,0,s.firstAccess,s.accessUnit);
  s.codec=header;s.file=file;s.width=header.width;s.height=header.height;s.count=header.count;
  s.numerator=header.numerator;s.denominator=header.denominator;s.frameBytes=header.frameBytes;s.offset=header.offset;
  return true;
 }
 // Returns true if it performed file work.
 bool service(MenuMovie::Impl& s){
  LightLock_Lock(&s.lock);
  if(s.closing){
   decoder_.release(&s);std::FILE* file=s.file;s.file=nullptr;LightLock_Unlock(&s.lock);
   if(file){std::fclose(file);return true;}
   return false;
  }
  if(s.status.load()==0){
   const std::string path=s.path;const bool prepareOnly=s.prepareOnly;LightLock_Unlock(&s.lock);
   const bool ok=open(s,path,prepareOnly);
   s.status.store(ok?1:-1,std::memory_order_release);return true;
  }
  if(s.status.load()!=1||(s.prepareOnly&&(s.h264||s.fullFrame))||s.stage!=MenuMovie::Impl::Free){
   LightLock_Unlock(&s.lock);return false;
  }
  const std::uint32_t frame=s.wantedFrame(s.wantedTicks);
  // A paused preload may seek once to its predicted entry frame. Repeated
  // requests for that same frame stay asleep, including row-range changes.
  if(s.paused&&s.fullFrame&&frame==s.lastFrame){LightLock_Unlock(&s.lock);return false;}
  const unsigned rows=s.height/TileSize;
  unsigned first=s.fullFrame?std::min(s.rowFirst,rows):0,end=s.fullFrame?std::min(s.rowEnd,rows):rows;
  if(first>=end){LightLock_Unlock(&s.lock);return false;}
  if(frame==s.lastFrame&&first>=s.lastFirst&&end<=s.lastEnd){LightLock_Unlock(&s.lock);return false;}
  s.stage=MenuMovie::Impl::Reading;LightLock_Unlock(&s.lock);
  // APT suspension keeps the texture, staging data and playback clock. Open
  // only the descriptor when another frame is needed, without recreating GPU
  // resources or restarting the video. Both codecs seek by absolute frame.
  if(!s.file){s.file=std::fopen(s.path.c_str(),"rb");if(s.file)std::setvbuf(s.file,nullptr,_IONBF,0);}
  const bool ok=s.file&&(s.h264?decoder_.decode(s,frame,first,end):moviecodec::readRows(s.file,s.codec,frame,first,end,s.staging.data(),s.staging.size(),s.compressedBlock));
  LightLock_Lock(&s.lock);
  if(ok){s.stagedFrame=frame;s.stagedFirst=first;s.stagedRows=end-first;s.stage=MenuMovie::Impl::Ready;
   s.lastFrame=frame;s.lastFirst=first;s.lastEnd=end;s.fullFrame=true;}
  else {s.stage=MenuMovie::Impl::Free;s.status.store(-1,std::memory_order_release);}
  // A failed frame is terminal for this stream. Retrying it in a busy loop
  // starves lower-priority page loads and can hold the confirmation forever.
  LightLock_Unlock(&s.lock);
  return true;
 }
 MvdMovieDecoder decoder_;
 std::atomic<bool> stopping_{false};
 std::atomic<unsigned> pauseReasons_{0};
 aptHookCookie aptHook_{};
 Thread thread_=nullptr;
 LightLock lock_;LightEvent event_,parked_;
 std::vector<std::shared_ptr<MenuMovie::Impl>> streams_;
};
}

bool MenuMovie::hardwareVideoAvailable(){
 // Active delivery uses native ETC1, which needs neither New3DS nor MVD.
 // Retain Dad's explicit emulator-off policy without probing any service.
 if(FILE* disabled=std::fopen("sdmc:/rd-emulator-no-videos.flag","rb")){
  std::fclose(disabled);return false;
 }
 return true;
}
MenuMovie::MenuMovie(){}
MenuMovie::~MenuMovie(){close();}
void MenuMovie::close(){
 if(!impl_)return;
 // The stream thread closes the file and drops its reference; the texture is
 // released with the last reference. Owners retire MenuMovie objects through
 // Renderer::retire, so a frame still sampling the texture has completed.
 LightLock_Lock(&impl_->lock);impl_->closing=true;LightLock_Unlock(&impl_->lock);
 Streamer::instance().wake();impl_.reset();
}
bool MenuMovie::open(const char* path,bool loop,std::uint64_t initialTicks,bool prepareOnly){
 close();impl_=std::make_shared<Impl>();impl_->path=path;impl_->loop=loop;impl_->wantedTicks=initialTicks;
 impl_->prepareOnly=prepareOnly;
 Streamer::instance().add(impl_);return true;
}
void MenuMovie::startDecoding(){
 if(!impl_)return;
 LightLock_Lock(&impl_->lock);const bool changed=impl_->prepareOnly;impl_->prepareOnly=false;LightLock_Unlock(&impl_->lock);
 if(changed)Streamer::instance().wake();
}
void MenuMovie::request(std::uint64_t ticks){
 if(!impl_)return;
 LightLock_Lock(&impl_->lock);const bool changed=impl_->wantedTicks!=ticks;impl_->wantedTicks=ticks;LightLock_Unlock(&impl_->lock);
 if(changed)Streamer::instance().wake();
}
void MenuMovie::setPaused(bool paused){
 if(!impl_)return;
 LightLock_Lock(&impl_->lock);const bool changed=impl_->paused!=paused;impl_->paused=paused;LightLock_Unlock(&impl_->lock);
 if(changed)Streamer::instance().wake();
}
void MenuMovie::setRows(unsigned first,unsigned end){
 if(!impl_)return;
 const unsigned tileFirst=first/TileSize,tileEnd=(end+TileSize-1)/TileSize;
 LightLock_Lock(&impl_->lock);const bool changed=impl_->rowFirst!=tileFirst||impl_->rowEnd!=tileEnd;
 impl_->rowFirst=tileFirst;impl_->rowEnd=tileEnd;LightLock_Unlock(&impl_->lock);
 if(changed)Streamer::instance().wake();
}
void MenuMovie::upload(){
 if(!impl_||impl_->status.load(std::memory_order_acquire)!=1)return;
 auto& s=*impl_;
 LightLock_Lock(&s.lock);const bool ready=s.stage==Impl::Ready;LightLock_Unlock(&s.lock);
 if(!ready)return;
 const unsigned rowBytes=s.rowBytes();
 auto* destination=static_cast<unsigned char*>(s.image.gpu.data)+s.stagedFirst*rowBytes;
 std::memcpy(destination,s.staging.data()+s.stagedFirst*rowBytes,s.stagedRows*rowBytes);
 flushGpuData(destination,s.stagedRows*rowBytes);
 s.current=s.stagedFrame;s.hasFrame=true;
 LightLock_Lock(&s.lock);s.stage=Impl::Free;LightLock_Unlock(&s.lock);
 Streamer::instance().wake();
}
bool MenuMovie::uploadBlocking(std::uint64_t ticks){
 if(!impl_)return false;
 request(ticks);
 for(unsigned attempt=0;attempt<4000;++attempt){
  if(failed())return false;
  upload();
  if(impl_->hasFrame&&impl_->current==impl_->wantedFrame(ticks))return true;
  svcSleepThread(1000000);
 }
 return false;
}
const Texture* MenuMovie::texture()const{return impl_&&impl_->hasFrame?&impl_->image:nullptr;}
bool MenuMovie::ready()const{return impl_&&impl_->hasFrame;}
bool MenuMovie::failed()const{return impl_&&impl_->status.load(std::memory_order_acquire)<0;}
bool MenuMovie::finished()const{
 if(!impl_||impl_->status.load(std::memory_order_acquire)!=1||impl_->loop)return false;
 LightLock_Lock(&impl_->lock);const auto ticks=impl_->wantedTicks;LightLock_Unlock(&impl_->lock);
 return impl_->frameFor(ticks)>=impl_->count;
}
unsigned MenuMovie::currentFrame()const{return impl_?impl_->current:0;}
unsigned MenuMovie::frameCount()const{return impl_&&impl_->status.load()==1?impl_->count:0;}
unsigned MenuMovie::height()const{return impl_&&impl_->status.load()==1?impl_->height:0;}
float MenuMovie::framesPerSecond()const{return impl_&&impl_->status.load()==1&&impl_->denominator?float(impl_->numerator)/float(impl_->denominator):0;}
}
