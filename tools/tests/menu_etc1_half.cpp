// Production reader/worker/upload and actual delivered half-rate movies.
// The device/texture/thread are fake; pixels, FPS and HOME need target tests.
#include <3ds.h>
#include <mkw/renderer.hpp>
#include <mkw/render_metrics.hpp>
#include <mkw/menu_movie.hpp>
#include <mkw/menu_cup_preview.hpp>
#include <filesystem>
#include <fstream>
#include <atomic>
#include <limits>
#include <string>
#define private public
#include "../../src/menu_movie.cpp"
#undef private
int main(int argc,char** argv){
 assert(argc==2);using namespace mkw;namespace fs=std::filesystem;
 const auto root=fs::absolute(argv[1]);auto& worker=Streamer::instance();unsigned movies=0,frames=0;
 assert(MenuMovie::hardwareVideoAvailable());assert(!registrationQueries&&!aptQueries&&!initializations);
 for(const auto& path:fs::directory_iterator(root))if(path.path().extension()==".gmv"&&path.path().filename().string().front()!='.'){
  MenuMovie movie;assert(movie.open(path.path().c_str(),true));auto impl=worker.streams_.back();
  assert(worker.service(*impl)&&impl->status==1&&!impl->h264&&!impl->codec.compressed);
  assert(impl->width<=512&&impl->height<=512&&movie.framesPerSecond()<31);
  FILE* original=std::fopen(path.path().c_str(),"rb");assert(original);
  const unsigned tileRows=impl->height/8,rowBytes=impl->rowBytes();
  for(unsigned frame=0;frame<impl->count;++frame){
   const uint64_t ticks=(uint64_t(frame)*impl->denominator*60+impl->numerator-1)/impl->numerator;
   if(frame)movie.setRows((1+frame%(tileRows-1))*8,(2+frame%(tileRows-1))*8);
   movie.request(ticks);assert(impl->wantedFrame(ticks)==frame&&worker.service(*impl));
   const auto first=impl->stagedFirst,rows=impl->stagedRows;
   movie.upload();assert(movie.ready()&&movie.currentFrame()==frame&&movie.texture()->gpu.format==0);
   std::vector<unsigned char> expected(rows*rowBytes);
   assert(!std::fseek(original,64+frame*impl->frameBytes+first*rowBytes,SEEK_SET));
   assert(std::fread(expected.data(),1,expected.size(),original)==expected.size());
   assert(!std::memcmp(static_cast<unsigned char*>(movie.texture()->gpu.data)+first*rowBytes,expected.data(),expected.size()));
   ++frames;
  }
  movie.setPaused(true);movie.request(0);assert(!worker.service(*impl));movie.setPaused(false);assert(worker.service(*impl));movie.upload();assert(movie.currentFrame()==0);
  std::fclose(original);movie.close();worker.service(*impl);assert(!impl->file);worker.streams_.clear();impl.reset();++movies;
 }
 assert(movies==102&&!registrationQueries&&!aptQueries&&!initializations&&live.empty());
 for(unsigned frame=0;frame<240;++frame){assert(uiCupPreviewSourceFrame(frame,29.97f)==frame*2);assert(uiCupPreviewSourceFrame(frame*2,59.94f)==frame*2);assert(uiCupPreviewChapter(UiPage::BattleCup,uiCupPreviewSourceFrame(frame,29.97f))==int(frame/60));}
 printf("PASS %u actual GMV1 movies/%u frames: production worker, frame clock, native ETC1/partial-row upload bytes, pause/resume/loop/close; zero APT/SRV/MVD calls; original/half-FPS chapter mapping. Fake GPU, no physical playback claim.\n",movies,frames);
}
