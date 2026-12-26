// Actual MenuRenderer policy: unavailable MVD must cause no movie opens or
// readiness waits, while ordinary required textures continue to gate loading.
#include <mkw/menu_movie.hpp>
#include <mkw/menu_vehicle_icons.hpp>
#include <mkw/asset_pack.hpp>
#include <cassert>
#include <cstdio>
#include "../../src/menu_renderer.cpp"
namespace mkw {
static bool videoAvailable=false;static unsigned movieOpens=0;
struct MenuMovie::Impl{};
MenuMovie::MenuMovie(){}MenuMovie::~MenuMovie(){}
bool MenuMovie::hardwareVideoAvailable(){return videoAvailable;}
bool MenuMovie::open(const char*,bool){++movieOpens;return true;}
void MenuMovie::close(){}void MenuMovie::request(std::uint64_t){}void MenuMovie::setPaused(bool){}void MenuMovie::setRows(unsigned,unsigned){}void MenuMovie::upload(){}
bool MenuMovie::uploadBlocking(std::uint64_t){return true;}const Texture* MenuMovie::texture()const{return nullptr;}
bool MenuMovie::ready()const{return true;}bool MenuMovie::failed()const{return false;}bool MenuMovie::finished()const{return false;}unsigned MenuMovie::currentFrame()const{return 0;}
AssetLoader::AssetLoader(){}AssetLoader& AssetLoader::instance(){static AssetLoader s;return s;}
void AssetLoader::submit(const std::shared_ptr<AssetJob>& j,AssetPriority){j->run();j->state_.store(AssetJob::Done);}unsigned AssetLoader::pending()const{return 0;}
bool MenuVehicleIcons::draw(Renderer&,const UiQuad&)const{return false;}
namespace pack{bool contains(const char*){return false;}}
}
int main(){using namespace mkw;Renderer gpu;
 unsigned streamsChecked=0;
 for(bool available:{false,true}){
  videoAvailable=available;MenuRenderer menu;assert(menu.videosEnabled()==available);
  for(unsigned i=0;i<std::size(UiMovieRegions);++i){
   UiQuad q;q.movie=i;q.sprite=~0u;std::vector<UiQuad> quads{q};const auto before=movieOpens;
   assert(menu.prepare(quads));menu.request(quads,AssetPriority::Urgent);menu.streamMovies(quads,123,true);menu.uploadMovies();assert(menu.updateMovies(123));
   assert(menu.ready(quads)&&!menu.needsPrepare(quads));assert(menu.hasMovies()==available);assert(menu.moviesFinished()==!available);
   if(!available)assert(movieOpens==before);++streamsChecked;
   menu.release();
  }
  UiQuad required;required.sprite=0;required.movie=~0u;std::vector<UiQuad> quads{required};assert(!menu.ready(quads));menu.request(quads,AssetPriority::Urgent);assert(!menu.ready(quads));menu.update(gpu);assert(menu.ready(quads));
 }
 printf("PASS actual MenuRenderer %u region/policy cases: no-MVD opens zero videos, waits on zero movies, completes intro; present-MVD retains movies; non-video texture readiness preserved. Fake GPU, no emulator acceptance.\n",streamsChecked);
}
