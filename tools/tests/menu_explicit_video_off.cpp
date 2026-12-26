// Exercise both production MenuMovie capability policy and MenuRenderer.
// The SRV fake deliberately reports a false positive, as the real Azahar
// unimplemented registration query did. Explicit off must not call it at all.
#include <mkw/menu_movie.hpp>
#include <mkw/menu_vehicle_icons.hpp>
#include <mkw/asset_pack.hpp>
#include <cassert>
#include <filesystem>
#include <chrono>
#include <cstdio>
#include "../../src/menu_movie.cpp"
#include "../../src/menu_renderer.cpp"
namespace mkw {
AssetLoader::AssetLoader(){}AssetLoader& AssetLoader::instance(){static AssetLoader s;return s;}
void AssetLoader::submit(const std::shared_ptr<AssetJob>& j,AssetPriority){j->run();j->state_.store(AssetJob::Done);}unsigned AssetLoader::pending()const{return 0;}
bool MenuVehicleIcons::draw(Renderer&,const UiQuad&)const{return false;}
namespace pack{bool contains(const char*){return false;}}
}
int main(){using namespace mkw;namespace fs=std::filesystem;const auto original=fs::current_path();const auto temp=fs::temp_directory_path()/("rd-explicit-off-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));fs::create_directories(temp/"sdmc:");fs::current_path(temp);
 FILE* f=std::fopen("sdmc:/rd-emulator-no-videos.flag","wb");assert(f);std::fputs("Azahar videos off\n",f);std::fclose(f);
 assert(isNew&&mvdRegistered);assert(!MenuMovie::hardwareVideoAvailable());assert(!registrationQueries&&!aptQueries&&!initializations&&!allocations);
 Renderer gpu;unsigned cases=0;
 {MenuRenderer menu;assert(!menu.videosEnabled());
 for(unsigned i=0;i<std::size(UiMovieRegions);++i){UiQuad q;q.movie=i;q.sprite=~0u;std::vector<UiQuad> quads{q};assert(menu.prepare(quads));menu.request(quads,AssetPriority::Urgent);menu.streamMovies(quads,123);menu.uploadMovies();assert(menu.updateMovies(123)&&menu.ready(quads)&&!menu.needsPrepare(quads)&&menu.moviesFinished()&&!menu.hasMovies());menu.release();++cases;}
 UiQuad q;q.movie=~0u;q.sprite=0;std::vector<UiQuad> quads{q};assert(!menu.ready(quads));menu.request(quads,AssetPriority::Urgent);menu.update(gpu);assert(menu.ready(quads));}
 assert(!registrationQueries&&!aptQueries&&!initializations&&!allocations&&live.empty());
 fs::remove("sdmc:/rd-emulator-no-videos.flag");isNew=false;mvdRegistered=false;assert(MenuMovie::hardwareVideoAvailable()&&!registrationQueries&&!aptQueries);
 fs::current_path(original);fs::remove_all(temp);
 printf("PASS combined production MenuMovie+MenuRenderer all%u regions: explicit emulator flag opens zero video streams, readiness/Intro finish/normal textures retained; absent flag enables native ETC1 even without New3DS/MVD, with zero APT/SRV/MVD calls. Fake GPU, target playback pending.\n",cases);
}
