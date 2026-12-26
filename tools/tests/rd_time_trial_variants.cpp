#include <mkw/menu_ui.hpp>
#include <mkw/course_catalog.hpp>
#include <mkw/menu_assets.hpp>
#include <cassert>
#include <set>
#include <string>
#include <cstring>
#include <cstdio>
using namespace mkw;
std::string displayedTime(const MenuState& state){
 std::vector<UiQuad> q,top,bottom;composeMenu(state,{},q);layoutMenuScreens(state,q,top,bottom);std::string out;
 for(const auto& a:top)if(a.menu.role==UiMenuRole::TimeTrialRecord&&a.sprite<std::size(UiSprites)){
  unsigned n;const auto* key=UiSprites[a.sprite].key;
  if(std::sscanf(key,"menu_record_digit_%u",&n)==1)out+=n<10?char('0'+n):n==10?':':n==11?'.':'-';
 }
 return out;
}
int main(){
 UiInput accept{};accept.accept=true;UiInput back{};back.back=true;
 std::set<unsigned> all;unsigned scenarios=0,choices=0;
 for(unsigned mask=0;mask<8;++mask)for(unsigned base=0;base<RaceCourseCount;++base){
  std::set<unsigned> expected;for(unsigned i=0;i<CourseCount;++i)if(Courses[i].supported&&!Courses[i].battle&&Courses[i].base==base)expected.insert(i);
  MenuState s;s.selection.mode=UiMode::TimeTrials;s.selection.variantMask=mask;s.selection.course=base;s.licenseUnlocks[0].fill(~0u);
  for(unsigned i=0;i<CourseCount;++i)s.licenseBestTimes[0][i]=60000+i;
  s.enter(UiPage::Course);s.cursor=base%4;assert(s.choiceVisible(base%4));s.input(accept);
  assert(s.selection.variantMask==mask&&s.courseVariantMask()==7);
  assert(s.page==(expected.size()>1?UiPage::CourseVariant:UiPage::Ghost));
  std::set<unsigned> actual;
  for(unsigned rank=0;rank<expected.size();++rank){
   auto pick=s;unsigned chosen;
   if(expected.size()>1){pick.cursor=rank;chosen=pick.variantChoice(rank);assert(actual.insert(chosen).second);pick.input(accept);}
   else{chosen=pick.selectedContent();actual.insert(chosen);}
   assert(expected.count(chosen)&&pick.page==UiPage::Ghost&&pick.selectedContent()==chosen);all.insert(chosen);
   pick.advance(120);char time[24];std::snprintf(time,sizeof time,"01:00.%03u",chosen);
   const auto actualTime=displayedTime(pick);if(actualTime!=time)std::fprintf(stderr,"PB base=%u content=%u expected=%s actual=%s\n",base,chosen,time,actualTime.c_str());assert(actualTime==time);
   assert(pick.input(accept)==UiAction::None&&pick.page==UiPage::Confirm&&pick.selectedContent()==chosen);
   assert(pick.input(accept)==UiAction::StartRace);
   pick.input(back);assert(pick.page==UiPage::Ghost&&pick.selectedContent()==chosen);
   pick.input(back);assert(pick.page==(expected.size()>1?UiPage::CourseVariant:UiPage::Course));++choices;
  }
  assert(actual==expected);
  // TT ignores classification locally; returning to VS still uses its mask.
  s.selection.mode=UiMode::VS;assert(s.courseVariantMask()==mask);
  std::set<unsigned> vs;for(unsigned i:expected)if(courseCategoryAllowed(i,mask))vs.insert(i);
  for(unsigned n=0;n<vs.size();++n)assert(vs.count(s.variantChoice(n)));
  ++scenarios;
 }
 assert(all.size()==370);
 printf("PASS %u TT/mask scenarios, %u real variant/PB/confirm/back flows, all370 supported race variants and unchanged VS classification\n",scenarios,choices);
}
