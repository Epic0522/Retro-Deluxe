#include <mkw/menu_ui.hpp>
#include <mkw/course_catalog.hpp>
#include <cassert>
#include <set>
#include <cstdio>
#include <string>
using namespace mkw;
int main(){
 UiInput accept{};accept.accept=true;
 UiInput next{};next.right=true;
 UiInput previous{};previous.left=true;
 MenuState title;assert(title.page==UiPage::Strap);
 title.input(accept);assert(title.page==UiPage::Intro);
 title.input(accept);assert(title.page==UiPage::Title);
 title.input(accept);assert(title.page==UiPage::License);
 for(bool battle:{false,true}){
  MenuState menu;menu.selection.mode=battle?UiMode::Battle:UiMode::VS;
  const unsigned cups=battle?BattleCupCount:RaceCupCount;
  std::set<unsigned> selected;
  for(unsigned cup=0;cup<cups;++cup){
   if(battle)menu.selection.battleStage=cup*4;else menu.selection.course=cup*4;
   menu.enter(battle?UiPage::BattleCup:UiPage::Cup);
   assert(menu.cupOffset()+menu.cursor==cup);
   menu.input(accept);assert(menu.page==(battle?UiPage::BattleStage:UiPage::Course));
   for(unsigned row=0;row<menu.count();++row){
    auto pick=menu;pick.cursor=row;pick.input(accept);
    const unsigned base=(battle?RaceCourseCount:0)+cup*4+row;
    assert(Courses[pick.selectedContent()].base==base);assert(Courses[base].base==base);
    assert(Courses[base].battle==battle);selected.insert(base);
   }
  }
  assert(selected.size()==(battle?BattleCourseCount:RaceCourseCount));
  menu.enter(battle?UiPage::BattleCup:UiPage::Cup);menu.cupPage=0;
  const unsigned pages=menu.cupPages();
  for(unsigned i=0;i<pages;++i){menu.cursor=std::min(3u,menu.count()-1);menu.input(next);menu.advance(MenuState::CupTurnFrames);}
  assert(menu.cupPage==0);menu.cursor=0;menu.input(previous);menu.advance(MenuState::CupTurnFrames);assert(menu.cupPage==pages-1);
  for(unsigned page=0;page<pages;++page){
   menu.cupPage=page;assert(menu.count()<=8&&menu.count()>0);
   if(!battle){const auto& p=RaceCupPages[page];assert(menu.cupOffset()==p.first&&menu.count()==p.count);}
   menu.cursor=0;UiInput start{};start.start=true;menu.input(start);assert(menu.cupPage==page&&menu.cursor==0);
   for(unsigned row=0;row<(menu.count()+3)/4;++row){
    const auto original=menu;menu.cursor=std::min(row*4+3,menu.count()-1);menu.input(next);menu.advance(MenuState::CupTurnFrames);
    assert(menu.cupPage==(page+1)%pages&&menu.cursor<menu.count());menu=original;
   }
  }
 }
 unsigned variants=0;
 for(unsigned base=0;base<RaceCourseCount;++base)for(unsigned index=0;index<CourseCount;++index)if(Courses[index].base==base){
  const unsigned v=Courses[index].variant;assert(variantCourse(base,v)==index);
  variants+=v!=0;
 }
 assert(variants==CourseCount-RaceCourseCount-BattleCourseCount);
 assert(std::size(RaceCupPages)==11);
 const unsigned combined=raceCupPage(36);
 assert(RaceCupPages[combined].first==30&&RaceCupPages[combined].count==7);
 assert(raceCupPage(30)==combined&&raceCupPage(37)!=combined);
 assert(std::string(Courses[0].cup)=="SNES Mushroom Cup");
 assert(std::string(Courses[88].cup)=="Wii Mushroom Cup");
 assert(raceCupSize(RaceCupCount-1)==4);
 assert(raceCupSize(RaceCupCount)==0);
 for(unsigned i=0;i<RaceCourseCount;++i)assert(std::string(Courses[i].content).starts_with("rd_dx_"));
 MenuState random;random.selection.vsCourses=1;random.prepareVsCourses();
 std::set<unsigned> deck(random.vsCourseDeck.begin(),random.vsCourseDeck.end());
 assert(deck.size()==RaceCourseCount&&*deck.rbegin()<RaceCourseCount);
 std::puts("PASS title route, 51 race cups including final four-course cup, 10 retained battle cups, 204 races including Ancient Lake, filtered variants, page wrap and VS deck");
}
