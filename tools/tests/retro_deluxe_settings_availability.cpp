#include <mkw/menu_ui.hpp>
#include <mkw/menu_transition.hpp>
#include <mkw/menu_assets.hpp>
#include <mkw/menu_movie_assets.hpp>
#include <mkw/license_save.hpp>
#include <cassert>
#include <cstring>
#include <cstdio>
using namespace mkw;
int main(){
 UiInput accept{};accept.accept=true;UiInput down{};down.down=true;UiInput up{};up.up=true;UiInput back{};back.back=true;
 std::vector<UiQuad> source,top,bottom;
 for(unsigned mask=0;mask<8;++mask){
  MenuState s;s.enter(UiPage::RetroDeluxeSettings);s.selection.variantMask=mask;s.advance(120);s.input({});assert(s.selection.variantMask==mask&&!s.unavailable&&s.count()==7&&s.visibleChoiceCount()==(mask?7:6));
  for(unsigned row=0;row<3;++row){auto toggle=s;toggle.cursor=row;toggle.input(accept);assert(toggle.selection.variantMask==(mask^(1u<<row))&&!toggle.unavailable);}
  for(unsigned focus=0;focus<s.count();++focus){
   s.cursor=focus;uiFocusReset(s);composeMenu(s,{},source);layoutMenuScreens(s,source,top,bottom);
   unsigned captions=0;for(const auto&q:top)if(q.menu.role==UiMenuRole::Description){++captions;assert(!std::strncmp(UiSprites[q.sprite].key,"footer_caption_rd_",18));assert(q.x>=7.99&&q.x+q.w<=392.01&&q.y+q.h<=236.01);}
   assert(captions==1);
   for(const auto&q:source){assert(q.menu.role!=UiMenuRole::Notice);if(!mask&&q.menu.role==UiMenuRole::Auxiliary&&q.menu.group==6){assert(!q.menu.selected&&q.alpha<=.40001f);}}
  }
 }
 MenuState empty;empty.enter(UiPage::RetroDeluxeSettings);empty.selection.variantMask=1;empty.cursor=0;empty.input(accept);assert(empty.selection.variantMask==0&&!empty.unavailable);
 empty.cursor=5;empty.input(down);assert(empty.cursor==0);empty.input(up);assert(empty.cursor==5);
 empty.cursor=6;empty.input(accept);assert(empty.page==UiPage::RetroDeluxeSettings&&empty.selection.variantMask==0&&!empty.selection.replaceMirrorWith200cc&&!empty.unavailable);
 auto cancel=empty;cancel.input(back);assert(cancel.page==UiPage::Mode&&cancel.selection.variantMask==7);
 empty.cursor=1;empty.input(accept);assert(empty.count()==7&&empty.selection.variantMask==2);empty.cursor=5;empty.input(down);assert(empty.cursor==6);empty.input(accept);assert(empty.page==UiPage::Mode&&empty.selection.variantMask==2);
 for(unsigned mask=1;mask<8;++mask){
  MenuState entry;entry.selection.variantMask=mask;entry.enter(UiPage::RetroDeluxeSettings);
  entry.selection.variantMask=0;entry.cursor=6;const auto prefix=entry.selection.gameCubePrefix;
  entry.input(accept);assert(entry.page==UiPage::RetroDeluxeSettings&&entry.selection.gameCubePrefix==prefix);
  entry.input(back);assert(entry.page==UiPage::Mode&&entry.selection.variantMask==mask);
 }
 MenuState engine;engine.selection.replaceMirrorWith200cc=true;assert(engine.engineClassMovie(3)==6&&engine.engineClassMovie(2)==2);
 const UiMovieRegionInfo *normal=nullptr,*fast=nullptr;for(const auto&r:UiMovieRegions){if(!std::strcmp(r.key,"class_movie_2"))normal=&r;if(!std::strcmp(r.key,"class_movie_6"))fast=&r;}
 assert(normal&&fast&&normal->stream!=fast->stream&&normal->u0==fast->u0&&normal->v0==fast->v0&&normal->u1==fast->u1&&normal->v1==fast->v1);
 assert(!std::strcmp(UiMovieStreams[normal->stream].path,UiMovieStreams[fast->stream].path));assert(uiMenuMovieTicks(fast->stream,100)==150&&uiMenuMovieTicks(normal->stream,100)==100);
 engine.selection.replaceMirrorWith200cc=false;assert(engine.engineClassMovie(3)==3);
 engine.selection.replaceMirrorWith200cc=true;engine.enter(UiPage::EngineClass);engine.licenseOccupied[0]=true;engine.licenseUnlocks[0].fill(~0u);engine.cursor=3;engine.advance(120);composeMenu(engine,{},source);
 bool mushroom=false,caption=false;for(const auto&q:source)if(q.sprite<std::size(UiSprites)){const auto&r=UiSprites[q.sprite];mushroom|=!std::strcmp(r.key,"class_200");caption|=!std::strcmp(r.text,"200cc\nKarts and Bikes");}
 assert(mushroom&&caption);
 puts("PASS eight masks/three toggles, empty OK skipped/dimmed/no notice, stale accept blocked, reenable/cancel, whole-string captions, 200cc multiline/icon and independent 150cc 3/2 movie alias");
}
