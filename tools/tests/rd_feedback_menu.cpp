#include <mkw/menu_ui.hpp>
#include <mkw/menu_assets.hpp>
#include <mkw/menu_movie_assets.hpp>
#include <mkw/menu_model_motion.hpp>
#include <mkw/course_catalog.hpp>
#include <mkw/stadium_screen.hpp>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
using namespace mkw;
int main(){
 unsigned cities=0,routes=0,motionCases=0;
 for(unsigned base=0;base<RaceCourseCount;++base)if(cityRouteFamily(base)){
  ++cities;
  for(unsigned mask=0;mask<8;++mask){MenuState s;s.selection.mode=UiMode::VS;s.selection.course=base;s.selection.variantMask=mask;s.licenseUnlocks[0].fill(~0u);unsigned last=0,nroutes=0;std::set<unsigned> seen;
   for(unsigned k=0;k<eligibleVariantCount(base,mask);++k){const unsigned index=s.variantChoice(k);assert(index<CourseCount&&seen.insert(index).second);const auto n=cityRouteNumber(index);assert(n>=last);last=n;if(n){assert(Courses[index].variantType==7&&courseCategoryAllowed(index,mask));++nroutes;}}
   unsigned expected=0;for(unsigned i=0;i<CourseCount;++i)if(Courses[i].base==base&&cityRouteNumber(i)&&Courses[i].supported)++expected;assert(nroutes==expected);if(!mask)routes+=nroutes;
  }
 }
 const std::pair<UiPage,UiPage> pairs[]={{UiPage::Course,UiPage::CourseVariant},{UiPage::CourseVariant,UiPage::Ghost},{UiPage::Course,UiPage::Ghost},{UiPage::Ghost,UiPage::CourseVariant},{UiPage::CourseVariant,UiPage::Course},{UiPage::Ghost,UiPage::Course}};
 for(auto [from,to]:pairs){MenuState a,b;a.selection.mode=b.selection.mode=UiMode::TimeTrials;a.selection.course=b.selection.course=104;a.licenseUnlocks[0].fill(~0u);b.licenseUnlocks[0].fill(~0u);a.enter(from);b.enter(to);a.advance(120);MenuTransition move;assert(move.begin(a,b,from==UiPage::Ghost||to==UiPage::Course));bool incomingMoved=false,outgoingMoved=false;
  for(unsigned tick=0;move.active()&&tick<240;++tick){const auto& state=move.visual(b);const auto view=move.view();const auto point=uiBackdropModelPlacement(1,view);const bool record=uiTimeTrialRecordBackdrop(state);
   if(record&&std::abs(point.x-200)>1&&std::abs(point.x-200)<639){if(view.entering)incomingMoved=true;else outgoingMoved=true;}
   std::vector<UiQuad> q;composeMenu(state,{},q,view);
   if(state.page==UiPage::CourseVariant)for(const auto& item:q)assert(item.movie>=std::size(UiMovieRegions));
   move.advance(b,1);
  }
  assert(!move.active());if(to==UiPage::CourseVariant||to==UiPage::Ghost)assert(incomingMoved);if(from==UiPage::CourseVariant||from==UiPage::Ghost)assert(outgoingMoved);++motionCases;
 }
 // Courses/Versions shares the same film: no opacity restart in either
 // phase/direction. TT Versions keeps its authored stopwatch, not a film.
 for(auto mode:{UiMode::VS,UiMode::TimeTrials})for(bool entering:{false,true})for(unsigned frame=0;frame<=30;++frame){MenuState s;s.selection.mode=mode;s.selection.course=104;s.licenseUnlocks[0].fill(~0u);s.enter(UiPage::Course);s.advance(120);UiTransitionView t;t.active=true;t.entering=entering;t.from=entering?UiPage::CourseVariant:UiPage::Course;t.to=entering?UiPage::Course:UiPage::CourseVariant;t.elapsed=float(frame);std::vector<UiQuad> q;composeMenu(s,{},q,t);bool film=false;for(const auto& a:q)if(a.menu.role==UiMenuRole::Preview&&a.movie<std::size(UiMovieRegions)){assert(a.alpha==1&&a.screenSlide==0);film=true;}assert(film);}
 // Real VS forward/back flows: the same full-screen region stays opaque.
 for(bool back:{false,true}){
  MenuState a,b;a.selection.mode=b.selection.mode=UiMode::VS;a.selection.course=b.selection.course=104;a.licenseUnlocks[0].fill(~0u);b.licenseUnlocks[0].fill(~0u);
  a.enter(back?UiPage::CourseVariant:UiPage::Course);b.enter(back?UiPage::Course:UiPage::CourseVariant);a.advance(120);b.advance(120);MenuTransition move;assert(move.begin(a,b,back));unsigned region=~0u,frames=0;
  while(move.active()&&frames++<240){const auto&state=move.visual(b);std::vector<UiQuad> q,top,bottom;composeMenu(state,{},q,move.view());layoutMenuScreens(state,q,top,bottom);unsigned films=0;
   for(const auto&v:top)if(v.menu.role==UiMenuRole::Preview&&v.movie<std::size(UiMovieRegions)){assert(v.alpha==1&&v.screenSlide==0&&std::abs(v.x)<.01f&&std::abs(v.y)<.01f&&std::abs(v.w-400)<.01f&&std::abs(v.h-240)<.01f);if(region==~0u)region=v.movie;else assert(region==v.movie);++films;}assert(films==1);move.advance(b,1);
  }assert(!move.active()&&region!=~0u);
 }
 // Other Course entrances retain their existing opacity animation.
 {MenuState s;s.selection.mode=UiMode::VS;s.selection.course=104;s.licenseUnlocks[0].fill(~0u);s.enter(UiPage::Course);s.advance(120);UiTransitionView t;t.active=t.entering=true;t.from=UiPage::Cup;t.to=UiPage::Course;t.elapsed=7;std::vector<UiQuad>q;composeMenu(s,{},q,t);unsigned n=0;for(const auto&v:q)if(v.menu.role==UiMenuRole::Preview&&v.movie<std::size(UiMovieRegions)){assert(v.alpha>0&&v.alpha<1);++n;}assert(n==1);}
 for(const auto&v:UiSprites)if(!std::strncmp(v.key,"rd_label_",9)||!std::strncmp(v.key,"rd_bridge_label_",16))assert(v.font==0&&v.h==51);
 for(const char* key:{"rd_dx_114_0","rd_dx_114_1"}){assert(stadium::courseEnabled(8,key));assert(stadium::objectTexture(8,key,"WLscreenGC","WLscreenGC")==5);assert(stadium::objectTexture(8,key,"skyship","skyship")==-1);}
 assert(stadium::objectTexture(18,"rd_dx_64_0","WLscreenGC","WLscreenGC")==0);assert(stadium::objectTexture(6,"rd_dx_88_0","dkmonitor","dkmonitor")==3);assert(stadium::objectTexture(35,"rd_bt_3_0","fks_screen_wii","fks_screen_wii")==2);assert(!stadium::courseEnabled(8,"rd_dx_88_0"));
 printf("PASS %u city families/%u supported routes x8masks: numeric presentation, all-category visibility and stable content keys; %u actual TT transition forward/back flows plus continuous Course/Versions movie opacity; both Neo forwarded-face texture5 bindings and original3 preserved. Host policy, target visuals pending.\n",cities,routes,motionCases);
}
