#include <mkw/menu_ui.hpp>
#include <mkw/course_catalog.hpp>
#include <cassert>
#include <set>
#include <cstdio>
using namespace mkw;
int main(){
 UiInput accept{};accept.accept=true;
 UiInput change{};change.switchType=true;
 unsigned combinations=0,cups=0;
 for(unsigned mask=0;mask<8;++mask){
  MenuState state;state.selection.variantMask=mask;state.selection.mode=UiMode::TimeTrials;
  for(unsigned base=0;base<RaceCourseCount;++base){
   std::set<unsigned> expected;
   for(unsigned i=0;i<CourseCount;++i)
    if(Courses[i].supported&&!Courses[i].battle&&Courses[i].base==base&&((Courses[i].variantType&mask)||selectableStyleCount(base)==1))expected.insert(i);
   assert(eligibleVariantCount(base,mask)==expected.size());
   std::set<unsigned> actual;
   for(unsigned rank=0;rank<expected.size();++rank)actual.insert(eligibleVariant(base,mask,rank));
   assert(actual==expected&&eligibleVariant(base,mask,expected.size())==CourseCount);
   assert(!variantAllowed(base,999,mask));
   state.selection.course=base;state.selection.courseVariant=0;state.enter(UiPage::Course);state.cursor=base%4;
   if(expected.empty()){
    state.input(accept);assert(state.page==UiPage::Course&&state.unavailable);
   }else{
    assert(state.selectCourse(base));
    for(unsigned n=0;n<expected.size()+1;++n){
     state.input(change);assert(expected.count(state.selectedContent()));
    }
    const unsigned chosen=state.selectedContent();state.input(accept);
    assert(state.page==UiPage::Ghost&&state.selectedContent()==chosen);
   }
   ++combinations;
  }
  state.selection.mode=UiMode::GrandPrix;
  for(unsigned cup=0;cup<RaceCupCount;++cup){
   bool all=true;for(unsigned i=0;i<raceCupSize(cup);++i)all&=eligibleVariantCount(cup*4+i,mask)>0;
   assert(state.cupUnlocked(cup)==all);state.selection.course=cup*4;state.enter(UiPage::Cup);
   state.cupPage=raceCupPage(cup);state.cursor=cup-state.cupOffset();state.input(accept);
   if(!all)assert(state.page==UiPage::Cup&&state.unavailable);
   else{
    assert(state.page==UiPage::Confirm);
    for(unsigned i=0;i<4;++i){
     assert(Courses[state.selectedContent()].base==cup*4+i);
     assert(courseCategoryAllowed(state.selectedContent(),mask));
     if(i<3){state.enter(UiPage::Results);assert(state.input(accept)==UiAction::StartRace);}
    }
   }
   ++cups;
  }
  for(unsigned mode:{1u,2u}){
   state.selection.mode=UiMode::VS;state.selection.vsCourses=mode;
   std::set<unsigned> expected;
   for(unsigned base=0;base<RaceCourseCount;++base)if(eligibleVariantCount(base,mask))expected.insert(base);
   assert(state.prepareVsCourses()==!expected.empty());assert(state.vsCourseCount==expected.size());
   std::set<unsigned> deck(state.vsCourseDeck.begin(),state.vsCourseDeck.begin()+state.vsCourseCount);
   assert(deck==expected);
   for(unsigned i=0;i<state.vsCourseCount*2;++i){
    assert(expected.count(state.selection.course));assert(courseCategoryAllowed(state.selectedContent(),mask));state.nextVsCourse();
   }
  }
 }
 MenuState settings;settings.enter(UiPage::Mode);settings.cursor=4;settings.input(accept);
 assert(settings.page==UiPage::RetroDeluxeSettings);
 settings.selection.variantMask=1;settings.cursor=0;settings.input(accept);
 assert(settings.selection.variantMask==0&&!settings.unavailable&&settings.count()==6);
 settings.cursor=1;settings.input(accept);assert(settings.selection.variantMask==2);
 settings.cursor=3;settings.input(accept);assert(settings.selection.replaceMirrorWith200cc);
 settings.cursor=5;settings.input(accept);assert(settings.page==UiPage::Mode&&settings.cursor==4);
 // Differing DX8.1 remakes are Alts; their enabled members all enter the draw.
 MenuState random;random.selection.variantMask=4;
 unsigned multiple=RaceCourseCount;
 for(unsigned base=0;base<RaceCourseCount;++base)if(eligibleVariantCount(base,4)>1){multiple=base;break;}
 assert(multiple<RaceCourseCount);std::set<unsigned> seen;
 for(unsigned i=0;i<1000;++i){assert(random.selectCourse(multiple));seen.insert(random.selectedContent());}
 assert(seen.size()==eligibleVariantCount(multiple,4));
 printf("PASS %u course/type combinations, %u strict GP cups, VS pools, manual variant cycle, settings invariant and randomized multiple alts\n",combinations,cups);
}
