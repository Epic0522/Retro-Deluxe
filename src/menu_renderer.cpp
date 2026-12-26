#include <mkw/menu_movie_chapters.hpp>
#include <mkw/rd_snes_special.hpp>
#include <mkw/title_music.hpp>
#include <mkw/menu_cup_preview.hpp>
#include <mkw/menu_renderer.hpp>
#include <mkw/menu_background_motion.hpp>
#include <mkw/menu_assets.hpp>
#include <mkw/rd_license_switch_art.hpp>
#include <mkw/rd_switch_menu_ink.hpp>
#include <mkw/rd_arcade_menu_ink.hpp>
#include <mkw/menu_index.hpp>
#include <mkw/menu_movie.hpp>
#include <mkw/menu_movie_assets.hpp>
#include <mkw/menu_vehicle_icons.hpp>
#include <mkw/renderer.hpp>
#include <mkw/asset_pack.hpp>
#include <algorithm>
#include <bitset>
#include <cstdio>
#include <vector>
#include <cmath>
#include <cstring>
#include <string>
namespace mkw {
namespace {
// Keep the original button and its smaller heading resident independently
// during transitions. Only the header uses the filtered BRFNT run.
#include <mkw/menu_header_ink.inc>
constexpr unsigned SpriteCount=std::size(UiSprites);
constexpr unsigned SlotCount=SpriteCount+std::size(HeaderInks);
const UiSpriteInfo& slotInfo(unsigned i){
 return i<SpriteCount?UiSprites[i]:HeaderInks[i-SpriteCount].sprite;
}
unsigned spriteSlot(const UiQuad& q){
 if(q.menu.role!=UiMenuRole::Title||q.sprite>=SpriteCount)return q.sprite;
 const auto& src=UiSprites[q.sprite];
 if(src.style||src.font||!*src.text)return q.sprite;
 for(unsigned i=0;i<std::size(HeaderInks);++i)
  if(!std::strcmp(src.text,HeaderInks[i].sprite.text))return SpriteCount+i;
 return q.sprite;
}
using Residency=std::bitset<SlotCount>;
using Streams=std::array<bool,std::size(UiMovieStreams)>;
Residency neededSprites(const std::vector<UiQuad>& quads){
 Residency needed{};
 // Runtime values can change without changing page/cursor residency keys.
 // Keep every brightness digit resident even on the synchronous/recovery path.
 const bool options=std::any_of(quads.begin(),quads.end(),[](const auto& q){return q.menu.page==UiPage::LicenseSettings;});
 if(options)for(unsigned i=0;i<SpriteCount;++i){const char* key=UiSprites[i].key;
  if(!std::strcmp(key,"name_glyph_0025")||(!std::strncmp(key,"name_glyph_003",14)&&key[14]>='0'&&key[14]<='9'&&!key[15]))needed[i]=true;
 }
 for(const auto& q:quads)if(q.vehicleIcon>=12&&q.movie>=std::size(UiMovieRegions)&&q.sprite<SpriteCount)needed[spriteSlot(q)]=true;
 // A later scroll column can use all three trophies. Keep them resident
 // with the shared grid atlas, even if the first visible cells are empty.
 const bool scrollingLicense=std::any_of(quads.begin(),quads.end(),[](const auto& q){
  return q.sprite<std::size(UiSprites)&&!std::strcmp(UiSprites[q.sprite].key,"license_scroll");
 });
 if(scrollingLicense)for(unsigned i=0;i<SpriteCount;++i)
  if(!std::strncmp(UiSprites[i].key,"license_trophy_",15)||!std::strcmp(slotInfo(i).path,LicenseSwitchTexturePath))needed[i]=true;
 // Cup pages share small 64x64 emblems. Prepare the complete active cup
 // catalog with the first page so later turns never wait for emblem I/O.
 const bool raceCups=std::any_of(quads.begin(),quads.end(),[](const auto& q){return q.menu.page==UiPage::Cup||q.menu.page==UiPage::Course;});
 const bool battleCups=std::any_of(quads.begin(),quads.end(),[](const auto& q){return q.menu.page==UiPage::BattleCup||q.menu.page==UiPage::BattleStage;});
 if(raceCups||battleCups){
  static const auto emblems=[]{
   std::array<Residency,2> result{};
   for(unsigned i=0;i<std::size(UiSprites);++i){
    unsigned cup=0;
    if(!std::strncmp(UiSprites[i].key,"rd_cup_icon_",12)&&std::sscanf(UiSprites[i].key+12,"%u",&cup)==1)
     result[cup>=RaceCupCount][i]=true;
   }
   return result;
  }();
  if(raceCups)needed|=emblems[0];
  if(battleCups)needed|=emblems[1];
 }
 // composeMenu(preload=true) already emits every atlas a page can draw,
 // including later animation frames. Do not add all atlases of a base panel:
 // some authored strips are clipped for this control/page placement, and
 // retaining them costs a megabyte in the pause menu without a visible quad.
 return needed;
}
Streams neededStreams(const std::vector<UiQuad>& quads,bool enabled,bool includePreload=true){
 Streams needed{};if(!enabled)return needed;
 bool mode=false;
 for(const auto& q:quads)if(q.movie<std::size(UiMovieRegions)&&(includePreload||!q.moviePreload)){
  needed[UiMovieRegions[q.movie].stream]=true;
  mode=mode||q.menu.page==UiPage::Mode;
 }
 if(mode){
  // Keep both sources resident so the five rows can switch together.
  static const unsigned atlas=UiMovieRegions[uiFindMovieRegion("mode_movie_0")].stream;
  needed[atlas]=needed[UiFreeRoamMovieStream]=true;
 }
 return needed;
}
std::uint64_t initialMovieTicks(const std::vector<UiQuad>& quads,unsigned stream){
 for(const auto& q:quads)if(q.titleWall&&q.movie<std::size(UiMovieRegions)&&UiMovieRegions[q.movie].stream==stream)return q.movieTicks;
 return 0;
}
bool loops(unsigned stream){
 for(const auto& r:UiMovieRegions)if(r.stream==stream&&!std::strcmp(r.key,"intro_movie"))return false;
 return true;
}
// Keep this much LINEAR memory free for models, movies and render buffers.
// During a race the pause menu shares LINEAR memory with the course.
constexpr std::uint32_t LinearReserve=3u<<20,CacheCapacity=24u<<20;
#include <mkw/rd_optimized_ink.inc>
#include <mkw/rd_meltdown_ink.inc>
bool loadMenuTexture(Texture& texture,const char* path){
 if(!std::strncmp(path,"embedded/header/",16)){
  for(const auto& ink:HeaderInks)
   if(!std::strcmp(path,ink.sprite.path))return texture.loadMemory(ink.bytes,ink.size);
  return false;
 }
 if(!std::strcmp(path,"textures/ui_rule_value_325e111f0fcf34f0.t3x"))return texture.loadMemory(MeltdownMeltdownInk,sizeof(MeltdownMeltdownInk));
 if(!std::strcmp(path,"textures/ui_footer_rd_8a8de823d5ed3e12.t3x"))return texture.loadMemory(MeltdownQuestionInk,sizeof(MeltdownQuestionInk));
 if(!std::strcmp(path,"textures/ui_rd_variant_Optimized.t3x"))return texture.loadMemory(OptimizedInk,sizeof(OptimizedInk));
 if(!std::strcmp(path,"textures/ui_rd_variant_OptimizedRoute.t3x"))return texture.loadMemory(OptimizedRouteInk,sizeof(OptimizedRouteInk));

 if(!std::strcmp(path,LicenseSwitchTexturePath))
  return texture.loadMemory(LicenseSwitchTextureData,sizeof(LicenseSwitchTextureData));
 if(!std::strncmp(path,"textures/ui_rd_switch_menu_",27))
  for(const auto& ink:RdSwitchMenuInk)if(!std::strcmp(path,ink.path))
   return texture.loadMemory(ink.data,ink.size);
 if(!std::strncmp(path,"textures/ui_rd_arcade_menu_",27))
  for(const auto& ink:RdArcadeMenuInk)if(!std::strcmp(path,ink.path))
   return texture.loadMemory(ink.data,ink.size);
 if(!texture.load(path))return false;
 if(!std::strcmp(path,"textures/ui_rd_title_atlas.t3x") && texture.gpu.fmt==GPU_RGBA8 &&
    texture.gpu.width==512 && texture.gpu.height==512){
  titleMusic::prepareHalos(static_cast<std::uint32_t*>(texture.gpu.data));
  C3D_TexFlush(&texture.gpu);
 }
 constexpr char prefix[]="textures/ui_rd_cup_";
 constexpr auto digit=sizeof(prefix)-1;
 if(!std::strncmp(path,prefix,digit)&&path[digit]>='0'&&path[digit]<='4'&&
    !std::strcmp(path+digit+1,".t3x")&&texture.gpu.fmt==GPU_RGBA8&&
    texture.gpu.width==64&&texture.gpu.height==64){
  drawSnesCup(static_cast<std::uint32_t*>(texture.gpu.data),path[digit]-'0');
  C3D_TexFlush(&texture.gpu);
 }
 return true;
}
struct TextureJob final:AssetJob {
 const char* path;std::unique_ptr<Texture> texture;
 explicit TextureJob(const char* p):path(p){label=p;}
 const char* detail()const override{return timing;}
 void run()override{
  // Texture::load reads from the open menu.pak when present (one seek+read).
  const auto start=svcGetSystemTick();
  auto t=std::make_unique<Texture>();if(loadMenuTexture(*t,path))texture=std::move(t);

#ifndef MKW_RELEASE
  std::snprintf(timing,sizeof timing,"%s %.1f ms",pack::contains(path)?"pack":"file",float((svcGetSystemTick()-start)*1000.0/SYSCLOCK_ARM11));
#endif

 }
 char timing[96]{};
};
}
struct MenuRenderer::Impl {
 const bool moviesEnabled=MenuMovie::hardwareVideoAvailable();
 std::array<std::unique_ptr<Texture>,4> portraits;
 struct Slot {std::unique_ptr<Texture> texture;std::shared_ptr<TextureJob> job;std::uint32_t used=0,lastRetry=0;unsigned failures=0;};
 std::array<Slot,SlotCount> slots;
 std::array<std::unique_ptr<MenuMovie>,std::size(UiMovieStreams)> movies;
 std::array<std::uint64_t,std::size(UiMovieStreams)> movieStarted{};
 Streams moviePlaying{};
 unsigned lastModeMovie=std::size(UiMovieRegions);
 std::array<std::uint64_t,std::size(UiMovieStreams)> movieRevealed{};
 Residency pinned{},pinning{};Streams streamsPinned{},streamsPinning{};
 struct TextReveal {UiPage page;unsigned cupPage;std::uint32_t seen=0;std::uint64_t first=0;float alpha=0;bool animate=false;};
 std::vector<TextReveal> textReveals;
 std::uint32_t frame=1,bytes=0;
 // Synchronous (prepare) bookkeeping.
 Residency wanted{};Streams streams{};
 // loaded[i]==bool(slots[i].texture): install/remove are the only writers.
 Residency loaded{};
 void install(unsigned i,std::unique_ptr<Texture> texture){bytes+=texture->bytes();slots[i].texture=std::move(texture);loaded[i]=bool(slots[i].texture);}
 std::unique_ptr<Texture> remove(unsigned i){auto& s=slots[i];if(s.texture)bytes-=s.texture->bytes();loaded[i]=false;return std::move(s.texture);}
 void openStream(unsigned i,std::uint64_t initialTicks=0,bool prepareOnly=false){
  if(!moviesEnabled)return;
  if(movies[i]){if(!prepareOnly)movies[i]->startDecoding();return;}
  movies[i]=std::make_unique<MenuMovie>();movies[i]->open(UiMovieStreams[i].path,loops(i),initialTicks,prepareOnly);
  movieStarted[i]=svcGetSystemTick();moviePlaying[i]=false;movieRevealed[i]=0;
 }
 std::uint64_t movieTime(unsigned i,std::uint64_t pageTicks)const{
  const auto ticks=std::strncmp(UiMovieStreams[i].path,"movies/rd_",10)?pageTicks:
   (svcGetSystemTick()-movieStarted[i])*60/SYSCLOCK_ARM11;
  return uiMenuMovieTicks(i,ticks);
 }
};
MenuRenderer::MenuRenderer():impl_(std::make_unique<Impl>()){}
MenuRenderer::~MenuRenderer()=default;
void MenuRenderer::request(const std::vector<UiQuad>& resident,AssetPriority priority){
 auto& s=*impl_;const auto needed=neededSprites(resident);
 for(unsigned i=0;i<needed.size();++i){if(!needed[i])continue;
  auto& slot=s.slots[i];slot.used=s.frame;
  if(slot.texture)continue;
  // Failed speculative loads must not permanently remove a later visible
  // caption. Leave room for current-page resources, and retry visible failures
  // once a second after the initial attempts (also handles recovered memory).
  if(priority==AssetPriority::Prefetch&&(slot.failures||linearSpaceFree()<LinearReserve))continue;
  if(slot.failures>=3&&s.frame-slot.lastRetry<60)continue;
  slot.lastRetry=s.frame;
  if(!slot.job||(slot.job->done()&&slot.job->cancelled()))slot.job=std::make_shared<TextureJob>(slotInfo(i).path);
  if(!slot.job->done())AssetLoader::instance().submit(slot.job,priority);
 }
 if(priority==AssetPriority::Prefetch)return;
 s.pinning|=needed;
 const auto streams=neededStreams(resident,s.moviesEnabled);
 for(unsigned i=0;i<streams.size();++i)if(streams[i]){s.streamsPinning[i]=true;s.openStream(i,initialMovieTicks(resident,i));}
}
void MenuRenderer::prewarmCupMovie(const MenuState& state){
 auto& s=*impl_;
 if(!s.moviesEnabled||linearSpaceFree()<(5u<<20))return;
 const unsigned region=uiCupPreviewRegion(state);
 if(region>=std::size(UiMovieRegions))return;
 const unsigned stream=UiMovieRegions[region].stream;
 s.streamsPinning[stream]=true;
 // Warm the encoded first frame (or the ETC1 image) without taking the
 // hardware decoder away from the currently visible preview.
 s.openStream(stream,0,true);
}
bool MenuRenderer::ready(const std::vector<UiQuad>& resident)const{
 const auto& s=*impl_;const auto needed=neededSprites(resident);
 // A completed retry is not a resident texture. Keep the incoming page
 // hidden until its captions and borders actually loaded; request() continues
 // retrying failed visible assets after its cooldown.
 for(unsigned i=0;i<needed.size();++i)if(needed[i]&&!s.slots[i].texture)return false;
 const auto streams=neededStreams(resident,s.moviesEnabled,false);
 for(unsigned i=0;i<streams.size();++i)if(streams[i]&&s.movies[i]&&!s.movies[i]->ready()&&!s.movies[i]->failed())return false;
 return true;
}
void MenuRenderer::update(Renderer& renderer){
 auto& s=*impl_;
 s.pinned=s.pinning;s.pinning.reset();s.streamsPinned=s.streamsPinning;s.streamsPinning.fill(false);
 bool requiredLoadFailed=false;
 for(unsigned i=0;i<s.slots.size();++i){auto& slot=s.slots[i];
  if(!slot.job||!slot.job->done())continue;
  auto job=std::move(slot.job);
  if(job->texture){s.install(i,std::move(job->texture));slot.failures=0;}
  else if(!job->cancelled()){++slot.failures;requiredLoadFailed|=s.pinned[i];}
 }
 // Least recently requested first; never the pinned page/incoming sets.
 // Retired memory returns at the next frame, so count it as already free.
 std::uint32_t retiring=0;
 auto evict=[&](){
  unsigned victim=~0u;std::uint32_t oldest=~0u;
  for(unsigned i=0;i<s.slots.size();++i)if(s.slots[i].texture&&!s.pinned[i]&&s.slots[i].used<oldest){oldest=s.slots[i].used;victim=i;}
  if(victim==~0u)return false;
  auto texture=s.remove(victim);retiring+=texture->bytes();renderer.retire(std::move(texture));return true;
 };
 // A failed required allocation can mean fragmentation even when the total
 // free byte count exceeds the reserve. Drop speculative/old-page textures
 // now instead of retrying against exactly the same allocation layout.
 if(requiredLoadFailed){
  while(evict()){}
  if(retiring)for(unsigned i=0;i<s.slots.size();++i)
   if(s.pinned[i]&&!s.slots[i].texture)s.slots[i].failures=0;
 }
 while((s.bytes>CacheCapacity||linearSpaceFree()+retiring<LinearReserve)&&evict()){}
 for(unsigned i=0;i<s.movies.size();++i)if(s.movies[i]&&!s.streamsPinned[i])renderer.retire(std::move(s.movies[i]));
 if(!s.streamsPinned[UiFreeRoamMovieStream])s.lastModeMovie=std::size(UiMovieRegions);
 ++s.frame;
}
void MenuRenderer::streamMovies(const std::vector<UiQuad>& quads,std::uint64_t ticks,bool advance){
 auto& s=*impl_;if(!s.moviesEnabled)return;
 std::array<unsigned,std::size(UiMovieStreams)> first{},end{};first.fill(~0u);
 Streams playing{},titleClock{};
 std::array<std::uint64_t,std::size(UiMovieStreams)> titleTicks{};
 for(const auto& q:quads)if(q.movie<std::size(UiMovieRegions)){
  const auto& r=UiMovieRegions[q.movie];
  s.streamsPinning[r.stream]=true;s.openStream(r.stream,q.titleWall?q.movieTicks:0);
  // Delivered ETC1 movies may be downscaled from their atlas metadata.
  // Row residency must use the opened file's actual texel height.
  const unsigned openedHeight=s.movies[r.stream]?s.movies[r.stream]->height():0;
  const float height=float(openedHeight?openedHeight:UiMovieStreams[r.stream].height);
  playing[r.stream]=playing[r.stream]||!q.moviePreload;
  if(q.titleWall){titleClock[r.stream]=true;titleTicks[r.stream]=q.movieTicks;}
  if(q.menu.page==UiPage::Mode){
   // Any atlas quadrant can be selected at once, so keep whole frames.
   first[r.stream]=0;end[r.stream]=unsigned(height);continue;
  }
  const float top=r.v0+(r.v1-r.v0)*q.v0,bottom=r.v0+(r.v1-r.v0)*q.v1;
  first[r.stream]=std::min(first[r.stream],unsigned(std::max(0.f,std::floor(std::min(top,bottom)*height))));
  end[r.stream]=std::max(end[r.stream],unsigned(std::min(height,std::ceil(std::max(top,bottom)*height))));
 }
 for(unsigned i=0;i<s.movies.size();++i)if(s.movies[i]){
  // Bilinear sampling reads one texel beyond the visible edge.
  if(first[i]!=~0u)s.movies[i]->setRows(first[i]>0?first[i]-1:0,end[i]+1);
  const bool racePreview=!std::strncmp(UiMovieStreams[i].path,"movies/rd_",10);
  if(playing[i]&&!s.moviePlaying[i]&&(!racePreview||s.movies[i]->ready())){
   s.movieStarted[i]=svcGetSystemTick();s.moviePlaying[i]=true;
  }
  s.movies[i]->setPaused(!advance||!playing[i]);
  if(titleClock[i])s.movies[i]->request(titleTicks[i]);
  else if(advance&&playing[i]&&s.moviePlaying[i])s.movies[i]->request(s.movieTime(i,ticks));
 }
}
void MenuRenderer::uploadMovies(){for(auto& m:impl_->movies)if(m)m->upload();}
int MenuRenderer::cupMovieChapter(const MenuState& state)const{
 const unsigned region=uiCupPreviewRegion(state);
 if(region<std::size(UiMovieRegions)){
  const auto& r=UiMovieRegions[region];
  const auto& movie=impl_->movies[r.stream];
  if(!movie||!movie->ready())return -1;
  const unsigned frame=uiCupPreviewSourceFrame(movie->currentFrame(),movie->framesPerSecond());
  const int scoped=uiScopedCupPreviewRow(state);
  return scoped>=0?scoped:uiCupPreviewChapter(state.page,frame);
 }
 return -1;
}
bool MenuRenderer::videosEnabled()const{return impl_->moviesEnabled;}
bool MenuRenderer::hasMovies()const{for(const auto& m:impl_->movies)if(m)return true;return false;}
bool MenuRenderer::moviesFinished()const{if(!impl_->moviesEnabled)return true;bool any=false;for(const auto& m:impl_->movies)if(m){any=true;if(!m->finished())return false;}return any;}
bool MenuRenderer::needsPrepare(const std::vector<UiQuad>& quads,bool)const{
 const auto& s=*impl_;const auto needed=neededSprites(quads);const auto streams=neededStreams(quads,s.moviesEnabled);
 if(needed!=s.loaded)return true;
 for(unsigned i=0;i<streams.size();++i)if(streams[i]!=bool(s.movies[i]))return true;
 return false;
}
bool MenuRenderer::prepare(const std::vector<UiQuad>& quads,bool){
 // Synchronous path: the caller has drained the GPU, so retirement is immediate.
 auto& s=*impl_;const auto needed=neededSprites(quads);const auto streams=neededStreams(quads,s.moviesEnabled);
 for(unsigned i=0;i<needed.size();++i){auto& slot=s.slots[i];if(slot.job){slot.job->cancel();slot.job.reset();}if(!needed[i])s.remove(i);}
 for(unsigned i=0;i<streams.size();++i)if(!streams[i])s.movies[i].reset();
 bool ok=true;
 for(unsigned i=0;i<needed.size();++i)if(needed[i]&&!s.slots[i].texture){auto t=std::make_unique<Texture>();if(loadMenuTexture(*t,slotInfo(i).path))s.install(i,std::move(t));else ok=false;}
 for(unsigned i=0;i<streams.size();++i)if(streams[i])s.openStream(i,initialMovieTicks(quads,i));
 return ok;
}
bool MenuRenderer::updateMovies(std::uint64_t ticks){bool ok=true;for(unsigned i=0;i<impl_->movies.size();++i)if(auto& m=impl_->movies[i])ok=m->uploadBlocking(impl_->movieTime(i,ticks))&&ok;return ok;}
void MenuRenderer::draw(Renderer& renderer,const std::vector<UiQuad>& quads,bool bottom,unsigned first,unsigned end,MenuVehicleIcons* icons){
 auto cupCourseLabel=[](const UiQuad& q){
  return q.menu.page==UiPage::Cup&&q.menu.role==UiMenuRole::PreviewLabel&&
      q.sprite<std::size(UiSprites)&&*UiSprites[q.sprite].text;
 };
 auto textAlpha=[&](const UiQuad& q){
  auto& states=impl_->textReveals;
  auto at=std::find_if(states.begin(),states.end(),[&](const auto& state){
   return state.page==q.menu.page&&state.cupPage==q.menu.cupPage;
  });
  const bool pageTurn=std::any_of(states.begin(),states.end(),[&](const auto& state){
   return state.cupPage!=q.menu.cupPage&&state.seen+1==impl_->frame;
  });
  if(at==states.end()){
   states.push_back({q.menu.page,q.menu.cupPage});at=states.end()-1;at->animate=pageTurn;
  }
  if(at->seen==impl_->frame)return at->alpha;
  if(at->seen+1!=impl_->frame){at->first=0;at->animate=pageTurn;}
  at->seen=impl_->frame;
  for(const auto& part:quads){
   if(part.moviePreload||part.menu.page!=q.menu.page||part.menu.cupPage!=q.menu.cupPage||
      !cupCourseLabel(part))continue;
   if(!impl_->slots[part.sprite].texture){at->first=0;return at->alpha=0.f;}
  }
  const auto now=svcGetSystemTick();if(!at->first)at->first=now;
  return at->alpha=at->animate?std::clamp(float(double(now-at->first)/(.10*SYSCLOCK_ARM11)),0.f,1.f):1.f;
 };

 for(unsigned i=first;i<std::min(end,unsigned(quads.size()));++i){const auto& q=quads[i];
  if(q.bottom!=bottom||q.moviePreload)continue;
  const float textReveal=cupCourseLabel(q)?textAlpha(q):1.f;
  if(q.licensePortrait<impl_->portraits.size()){
   if(const auto& image=impl_->portraits[q.licensePortrait]){
    float corners[4][2]={{q.x,q.y},{q.x+q.w,q.y},{q.x,q.y+q.h},{q.x+q.w,q.y+q.h}};
    if(q.affine)for(unsigned k=0;k<4;++k)for(unsigned axis=0;axis<2;++axis)corners[k][axis]=q.positions[k][axis];
    const float uv[4][2]={{q.u0,q.v0},{q.u1,q.v0},{q.u0,q.v1},{q.u1,q.v1}};
    uint32_t colors[4];
    for(unsigned k=0;k<4;++k){colors[k]=0;for(unsigned shift:{24u,16u,8u,0u})
     colors[k]|=((((q.corners[k]>>shift)&255)*((q.tint>>shift)&255)+127)/255)<<shift;}
    renderer.drawScreenMaterialQuad(image.get(),corners,uv,colors,0,0xffffffff,q.alpha,q.additive);
   }
  }else if(q.vehicleIcon<12){if(icons)icons->draw(renderer,q);}
  else if(q.movie<std::size(UiMovieRegions)){
   const bool mode=q.menu.page==UiPage::Mode;
   unsigned region=q.movie;
   if(mode){
    const auto& wanted=impl_->movies[UiMovieRegions[region].stream];
    if(wanted&&wanted->ready())impl_->lastModeMovie=region;
    else if(impl_->lastModeMovie<std::size(UiMovieRegions))region=impl_->lastModeMovie;
   }
   const auto& r=UiMovieRegions[region];
   const auto& movie=impl_->movies[r.stream];
   if(movie&&movie->texture()){
    const auto& texture=*movie->texture();
    float alpha=q.alpha;
    if(!q.titleWall&&!mode){
     const auto now=svcGetSystemTick();auto& first=impl_->movieRevealed[r.stream];
     if(!first)first=now;
     const double reveal=q.menu.page==UiPage::Cup||q.menu.page==UiPage::BattleCup?.10:.25;
     alpha*=std::clamp(float(double(now-first)/(reveal*SYSCLOCK_ARM11)),0.f,1.f);
    }
    const float u0=r.u0+(r.u1-r.u0)*q.u0,u1=r.u0+(r.u1-r.u0)*q.u1;
    const float v0=r.v0+(r.v1-r.v0)*q.v0,v1=r.v0+(r.v1-r.v0)*q.v1;
    if(q.titleBlur>0){
     // A small Gaussian kernel reuses the resident movie texture. Each
     // source-over weight normalizes the accumulated taps without an FBO.
     const float du=(u1-u0)/q.w*3.f*q.titleBlur,dv=(v1-v0)/q.h*3.f*q.titleBlur;
     const float halfU=.5f/texture.gpu.width,halfV=.5f/texture.gpu.height;
     float total=0;
     for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
      const float weight=float((x==0?2:1)*(y==0?2:1));total+=weight;
      renderer.drawScreenSpriteRegion(texture,q.x,q.y,q.w,q.h,
       std::clamp(u0+x*du,r.u0+halfU,r.u1-halfU),std::clamp(v0+y*dv,r.v0+halfV,r.v1-halfV),
       std::clamp(u1+x*du,r.u0+halfU,r.u1-halfU),std::clamp(v1+y*dv,r.v0+halfV,r.v1-halfV),
       alpha*weight/total,q.tint,q.corners.data(),q.additive);
     }
    }else renderer.drawScreenSpriteRegion(texture,q.x,q.y,q.w,q.h,u0,v0,u1,v1,alpha,q.tint,q.corners.data(),q.additive);
   }
  }else if(const unsigned id=spriteSlot(q);q.sprite<SpriteCount&&impl_->slots[id].texture){
   const auto& info=slotInfo(id);const auto& texture=*impl_->slots[id].texture;
   const float spriteAlpha=q.alpha*textReveal;
   if(!std::strcmp(info.key,"background")){
    // One wall clock for upper/lower backgrounds and every menu page. Release
    // and page/section clocks must not restart this ambient scroll.
    static const auto origin=svcGetSystemTick();
    const double seconds=double(svcGetSystemTick()-origin)/SYSCLOCK_ARM11;
    for(const auto& part:menuStripeSlices(q.y,q.h,q.v0,q.v1,seconds))if(part.h>0)
     renderer.drawScreenSpriteRegion(texture,q.x,part.y,q.w,part.h,info.u*q.u0,info.v*part.v0+1.f/texture.gpu.height,
       info.u*q.u1,info.v*part.v1+1.f/texture.gpu.height,spriteAlpha,q.tint,q.corners.data(),q.additive);
   }else if(q.fontRemap||q.affine){
    float corners[4][2]={{q.x,q.y},{q.x+q.w,q.y},{q.x,q.y+q.h},{q.x+q.w,q.y+q.h}};
    if(q.affine)for(unsigned k=0;k<4;++k)for(unsigned axis=0;axis<2;++axis)corners[k][axis]=q.positions[k][axis];
    const float uv[4][2]={{info.u*q.u0,info.v*q.v0},{info.u*q.u1,info.v*q.v0},{info.u*q.u0,info.v*q.v1},{info.u*q.u1,info.v*q.v1}};
    uint32_t colors[4];
    for(unsigned k=0;k<4;++k){colors[k]=0;for(unsigned shift:{24u,16u,8u,0u})
     colors[k]|=((((q.corners[k]>>shift)&255)*((q.tint>>shift)&255)+127)/255)<<shift;}
    renderer.drawScreenMaterialQuad(&texture,corners,uv,colors,q.fontColor0,q.fontColor1,spriteAlpha,q.additive);
   }else renderer.drawScreenSpriteRegion(texture,q.x,q.y,q.w,q.h,info.u*q.u0,info.v*q.v0,info.u*q.u1,info.v*q.v1,spriteAlpha,q.tint,q.corners.data(),q.additive);
  }
 }
}
bool MenuRenderer::setLicensePortrait(Renderer& renderer,unsigned slot,unsigned width,unsigned height,const std::uint8_t* rgba,std::size_t bytes){
 if(slot>=impl_->portraits.size())return false;
 auto image=std::make_unique<Texture>();if(!image->initRgba8(width,height,rgba,bytes))return false;
 clearLicensePortrait(renderer,slot);
 impl_->bytes+=image->bytes();impl_->portraits[slot]=std::move(image);return true;
}
bool MenuRenderer::hasLicensePortrait(unsigned slot) const{return slot<impl_->portraits.size()&&bool(impl_->portraits[slot]);}
void MenuRenderer::clearLicensePortrait(Renderer& renderer,unsigned slot){
 if(slot>=impl_->portraits.size())return;
 auto& image=impl_->portraits[slot];if(image)impl_->bytes-=image->bytes();renderer.retire(std::move(image));
}
void MenuRenderer::release(Renderer& renderer){
 auto& s=*impl_;s.textReveals.clear();
 for(unsigned i=0;i<s.portraits.size();++i)clearLicensePortrait(renderer,i);
 for(unsigned i=0;i<s.slots.size();++i){auto& slot=s.slots[i];if(slot.job){slot.job->cancel();slot.job.reset();}slot.failures=0;renderer.retire(s.remove(i));}
 for(auto& m:s.movies)renderer.retire(std::move(m));
 s.pinned.reset();s.pinning.reset();s.streamsPinned.fill(false);s.streamsPinning.fill(false);
}
void MenuRenderer::release(){
 auto& s=*impl_;s.textReveals.clear();
 for(auto& image:s.portraits){if(image)s.bytes-=image->bytes();image.reset();}
 for(unsigned i=0;i<s.slots.size();++i){auto& slot=s.slots[i];if(slot.job){slot.job->cancel();slot.job.reset();}slot.failures=0;s.remove(i);}
 for(auto& m:s.movies)m.reset();
 s.pinned.reset();s.pinning.reset();s.streamsPinned.fill(false);s.streamsPinning.fill(false);
}
std::uint32_t MenuRenderer::residentBytes()const{return impl_->bytes;}
unsigned MenuRenderer::loadsPending()const{unsigned n=0;for(const auto& slot:impl_->slots)n+=slot.job&&!slot.job->done();return n;}
void MenuRenderer::logPending(const std::vector<UiQuad>& resident,const char* path)const{
 FILE* f=std::fopen(path,"a");if(!f)return;
 const auto& s=*impl_;const auto needed=neededSprites(resident);
 std::fprintf(f,"menu load stalled: frame=%lu linear_free=%lu cache=%lu queue=%u\n",
  (unsigned long)s.frame,(unsigned long)linearSpaceFree(),(unsigned long)s.bytes,AssetLoader::instance().pending());
 for(unsigned i=0;i<needed.size();++i)if(needed[i]&&!s.slots[i].texture){const auto& v=s.slots[i];
  std::fprintf(f,"texture %s failures=%u job=%s\n",slotInfo(i).path,v.failures,!v.job?"none":v.job->done()?"done":v.job->queued()?"queued":"running");}
 const auto streams=neededStreams(resident,s.moviesEnabled);
 for(unsigned i=0;i<streams.size();++i)if(streams[i]&&(!s.movies[i]||!s.movies[i]->ready()))
  std::fprintf(f,"movie %s failed=%d\n",UiMovieStreams[i].path,s.movies[i]&&s.movies[i]->failed());
 std::fclose(f);
}

}
