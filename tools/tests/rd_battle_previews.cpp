#include <mkw/menu_ui.hpp>
#include <mkw/menu_assets.hpp>
#include <mkw/menu_movie_assets.hpp>
#include <mkw/menu_cup_preview.hpp>
#include <mkw/course_catalog.hpp>
#include <cassert>
#include <cstring>
#include <set>
#include <string>
#include <cstdio>
using namespace mkw;
unsigned region(const char* prefix,unsigned n){char k[64];std::snprintf(k,sizeof k,"%s%u",prefix,n);const auto r=uiFindMovieRegion(k);assert(r<std::size(UiMovieRegions));return r;}
bool draws(const std::vector<UiQuad>& q,unsigned r){for(const auto& a:q)if(a.movie==r&&a.w>0&&a.h>0&&a.alpha>0)return true;return false;}
int main(){
 static_assert(BattleCourseCount==40&&BattleCupCount==10);
 std::set<std::string> keys;for(const auto& r:UiMovieRegions){assert(keys.insert(r.key).second);assert(r.stream<std::size(UiMovieStreams));}
 unsigned flows=0;
 UiInput accept{};accept.accept=true;UiInput back{};back.back=true;
 for(unsigned mask=0;mask<8;++mask)for(bool coin:{false,true})for(unsigned stage=0;stage<40;++stage){
  const auto r=region("rd_battle_preview_",stage);const auto& m=UiMovieRegions[r];
  assert(m.stream==UiBattleMovieStreamBase+stage/4&&m.u0==0&&m.u1==400.f/512.f&&m.v0==(stage%4)*144.f/1024.f&&m.v1==(stage%4+1)*144.f/1024.f);
  assert(UiMovieStreams[m.stream].frames==480&&uiMenuMovieTicks(m.stream,100)==100);
  MenuState s;s.selection.mode=UiMode::Battle;s.selection.battleStage=stage;s.selection.variantMask=mask;s.selection.coinRunners=coin;
  s.enter(UiPage::BattleStage);s.advance(120);assert(s.cursor==stage%4);
  std::vector<UiQuad> q,top,bottom;composeMenu(s,{},q);layoutMenuScreens(s,q,top,bottom);assert(draws(top,r));
  for(unsigned row=0;row<4;++row)assert(draws(bottom,region("rd_battle_preview_",stage/4*4+row)));
  s.input(accept);assert(s.page==UiPage::Confirm&&s.selection.battleStage==stage);
  q.clear();top.clear();bottom.clear();s.advance(120);composeMenu(s,{},q);layoutMenuScreens(s,q,top,bottom);assert(draws(top,r));
  s.input(back);assert(s.page==UiPage::BattleStage&&s.selection.battleStage==stage);
  s.input(back);assert(s.page==UiPage::BattleCup&&s.cupOffset()+s.cursor==stage/4);s.advance(120);
  const unsigned cupRegion=region("rd_battle_cup_movie_",stage/4);assert(uiCupPreviewRegion(s)==cupRegion);
  q.clear();top.clear();bottom.clear();composeMenu(s,{},q);layoutMenuScreens(s,q,top,bottom);assert(draws(top,cupRegion));
  for(unsigned chapter=0;chapter<4;++chapter){
   assert(uiCupPreviewChapter(s.page,chapter*120)==int(chapter)&&uiCupPreviewChapter(s.page,chapter*120+119)==int(chapter));
   uiFocusMovieChapter(s,chapter);assert(s.previewCourse==int(chapter));s.advance(20);
   assert(!std::strcmp(uiFocusControlName(s,UiFocusMainParentBase+chapter),"CupSelectCourse"));
  }
  s.input(accept);assert(s.page==UiPage::BattleStage);++flows;
 }
 for(unsigned course=0;course<204;++course){
  MenuState s;s.selection.mode=UiMode::VS;s.selection.course=course;s.licenseUnlocks[0].fill(~0u);s.enter(UiPage::Course);s.advance(120);
  std::vector<UiQuad> q,top,bottom;composeMenu(s,{},q);layoutMenuScreens(s,q,top,bottom);assert(draws(top,region("rd_course_preview_",course)));
 }
 for(unsigned frame=0;frame<480;++frame)assert(uiCupPreviewChapter(UiPage::Cup,frame)==int(CupMovieChapters[frame]));
 assert(uiCupPreviewChapter(UiPage::BattleCup,480)==-1&&uiMenuMovieTicks(UiMovie200Stream,100)==150);
 printf("PASS %u battle stage/mask/mode confirm-back-cup flows, all40 films/10 cups, actual top/bottom draws, chapter highlights,204 unchanged race previews and independent200cc clock\n",flows);
}
