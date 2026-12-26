// Production worker/upload code, deterministic fake hardware and manually
// serviced thread. private->public changes visibility only for this test.
#include <3ds.h>
#include <mkw/renderer.hpp>
#include <mkw/render_metrics.hpp>
#include <mkw/menu_movie.hpp>
#include <atomic>
#include <limits>
#include <string>
#define private public
#include "../../src/menu_movie.cpp"
#undef private
static unsigned texel(unsigned x,unsigned y,unsigned width){unsigned morton=0;for(unsigned b=0;b<3;++b)morton|=((x>>b)&1)<<(2*b)|((y>>b)&1)<<(2*b+1);return((y/8)*(width/8)+x/8)*64+morton;}
int main(int argc,char** argv){
 assert(argc==4);using namespace mkw;auto& worker=Streamer::instance();
 for(unsigned format=0;format<3;++format){
  MenuMovie movie;assert(movie.open(argv[format+1],true));auto impl=worker.streams_.back();assert(worker.service(*impl)&&impl->status==1);assert(worker.service(*impl));movie.upload();assert(movie.ready()&&movie.currentFrame()==0);
  const auto* texture=movie.texture();assert(texture&&texture->gpu.format==unsigned(format==2));const unsigned firstSerial=renderSerial;
  movie.setRows(16,31);movie.request(20);assert(worker.service(*impl));movie.upload();assert(movie.currentFrame()==impl->wantedFrame(20));
  const unsigned first=2,end=4,rowBytes=impl->rowBytes();
  if(format==2){const auto* pixels=static_cast<const std::uint16_t*>(texture->gpu.data);for(unsigned y:{0u,16u,30u,40u})for(unsigned x:{0u,1u,7u,8u,511u}){const auto serial=y>=16&&y<32?renderSerial:firstSerial;assert(pixels[texel(x,y,impl->width)]==std::uint16_t((x*13)^(y*53)^(serial*109)));}}
  else{FILE* f=std::fopen(argv[1],"rb");std::vector<unsigned char> expected((end-first)*rowBytes);assert(!std::fseek(f,64+movie.currentFrame()*impl->frameBytes+first*rowBytes,SEEK_SET));assert(std::fread(expected.data(),1,expected.size(),f)==expected.size());assert(!std::memcmp(static_cast<const unsigned char*>(texture->gpu.data)+first*rowBytes,expected.data(),expected.size()));std::fclose(f);}
  movie.setPaused(true);movie.request(60);assert(!worker.service(*impl));movie.setPaused(false);assert(worker.service(*impl));movie.upload();assert(movie.currentFrame()==impl->wantedFrame(60));
  movie.close();assert(impl->closing);worker.service(*impl);assert(!impl->file&&live.empty()&&!service);worker.streams_.clear();impl.reset();
 }
 std::puts("PASS actual MenuMovie worker/upload GMV1+GMV2+GMV3, first-frame publication, correct nonzero partial-row upload offset/format, pause/resume/frame clock, close and MVD release; fake device, not hardware pixels/FPS");
}
