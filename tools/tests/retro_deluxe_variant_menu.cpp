#include <mkw/menu_ui.hpp>
#include <mkw/course_catalog.hpp>
#include <mkw/menu_assets.hpp>
#include <mkw/menu_transition.hpp>
#include <cassert>
#include <set>
#include <map>
#include <cmath>
#include <cstring>
#include <cstdio>
using namespace mkw;
int main(){
 auto content=[](const char* name){for(unsigned i=0;i<CourseCount;++i)if(!std::strcmp(Courses[i].content,name))return i;return CourseCount;};
 assert(CourseCount==410);
 const auto luigiDuplicate=content("rd_dx_88_1");
 assert(luigiDuplicate==CourseCount&&!variantAllowed(88,1,7));
 assert(eligibleVariantCount(88,1)==1&&eligibleVariant(88,1)==88);
 assert(std::strcmp(CourseVariantNames[88],"Original")==0);
 assert(std::strcmp(CourseVariantNames[content("rd_dx_88_2")],"Winter")==0);
 assert(std::strcmp(CourseVariantNames[content("rd_dx_103_1")],"MKT")==0);
 assert(std::strcmp(CourseVariantNames[content("rd_dx_103_2")],"MK8DX")==0);
 // Keep the tested first GCN Rainbow revision and the second revision's BGM.
 const unsigned hiddenRainbow=content("rd_dx_71_1");
 assert(hiddenRainbow==CourseCount);
 assert(!variantAllowed(71,1,7)&&eligibleVariantCount(71,1)==1);
 assert(eligibleVariant(71,1)==71);
 assert(std::strcmp(CourseVariantNames[71],"Original")==0);
 assert(std::strcmp(Courses[71].musicNormal,"audio/tracks/0f6.brstm")==0);
 assert(std::strcmp(Courses[71].content,"rd_dx_71_0")==0);
 assert(variantAllowed(71,2,7));
 UiInput accept{};accept.accept=true;UiInput back{};back.back=true;
 unsigned choices=0,windows=0;
 for(unsigned mask=0;mask<8;++mask)for(unsigned base=0;base<RaceCourseCount;++base){
  MenuState s;s.licenseUnlocks[0].fill(~0u);s.selection.mode=UiMode::VS;s.selection.variantMask=mask;s.selection.course=base;
  const unsigned enabled=eligibleVariantCount(base,mask);
  s.enter(UiPage::Course);s.cursor=base%4;s.input(accept);
  if(!enabled){assert(s.page==UiPage::Course&&s.unavailable);continue;}
  const bool wanted=enabled>1;
  assert((s.page==UiPage::CourseVariant)==wanted);
  if(wanted){
   assert(s.count()==enabled);
   std::set<unsigned> unique;for(unsigned row=0;row<enabled;++row)assert(unique.insert(s.variantChoice(row)).second);
   for(unsigned focus=0;focus<enabled;++focus){
    auto visual=s;visual.cursor=focus;visual.advance(120);std::vector<UiQuad> quads,upper,lower;
    composeMenu(visual,{},quads);layoutMenuScreens(visual,quads,upper,lower);std::set<unsigned> groups;
    for(const auto& q:lower){assert(q.x>=0&&q.y>=0&&q.x+q.w<=320.01f&&q.y+q.h<=240.01f);if(q.menu.role==UiMenuRole::Choice)groups.insert(q.menu.group);}
    assert(groups.size()==enabled);
   }
   for(unsigned row=0;row<enabled;++row){
    auto choice=s;choice.cursor=row;const auto expected=choice.variantChoice(row);choice.input(accept);
    assert(choice.page==UiPage::Confirm&&choice.selectedContent()==expected);
    assert(choice.input(accept)==UiAction::StartRace);
    choice.input(back);assert(choice.page==UiPage::CourseVariant&&choice.cursor==row);
    choice.input(back);assert(choice.page==UiPage::Course&&choice.cursor==base%4);++choices;
   }
   ++windows;
  }else assert(s.page==UiPage::Confirm&&courseCategoryAllowed(s.selectedContent(),mask));
 }
 std::vector<UiQuad> q,top,bottom;
 for(unsigned mask=0;mask<8;++mask)for(unsigned cup=0;cup<RaceCupCount;++cup){
  MenuState s;s.licenseUnlocks[0].fill(~0u);s.selection.mode=UiMode::VS;s.selection.variantMask=mask;s.selection.course=cup*4;s.enter(UiPage::Cup);s.cursor=cup-s.cupOffset();s.advance(120);
  composeMenu(s,{},q);layoutMenuScreens(s,q,top,bottom);std::set<unsigned> names;
  for(const auto& x:top)if(x.menu.role==UiMenuRole::PreviewLabel){
   names.insert(x.menu.group);if(x.sprite<std::size(UiSprites)){const auto* text=UiSprites[x.sprite].text;assert(!std::strstr(text,"(Original)")&&!std::strstr(text,"(Remake)")&&!std::strstr(text,"Alt)"));}
  }
  assert(names.size()==s.availableCupCourses(cup));
  for(unsigned i=0;i<4;++i)assert(names.count(cup*4+i)==bool(eligibleVariantCount(cup*4+i,mask)));
  if(names.empty())continue;
  s.enter(UiPage::Course);s.advance(120);composeMenu(s,{},q);layoutMenuScreens(s,q,top,bottom);
  std::map<unsigned,std::pair<float,float>> boxes;
  for(const auto& x:bottom)if(x.menu.role==UiMenuRole::Choice){
   auto [it,created]=boxes.try_emplace(x.menu.group,x.y,x.y+x.h);
   if(!created){it->second.first=std::min(it->second.first,x.y);it->second.second=std::max(it->second.second,x.y+x.h);}
  }
  assert(boxes.size()==names.size());float low=240,high=0;
  for(auto [key,bounds]:boxes){low=std::min(low,bounds.first);high=std::max(high,bounds.second);assert(bounds.first>=20&&bounds.second<=218);}
  assert(std::fabs((low+high)*.5f-113.f)<5.f);
 }
 // Modal underlays retain their own filtered count and exact cell geometry.
 for(unsigned mask=0;mask<8;++mask)for(unsigned base=0;base<RaceCourseCount;++base){
  if(!eligibleVariantCount(base,mask))continue;
  MenuState before;before.selection.mode=UiMode::VS;before.selection.variantMask=mask;before.selection.course=base;
  before.enter(eligibleVariantCount(base,mask)>1?UiPage::CourseVariant:UiPage::Course);before.advance(120);
  composeMenu(before,{},q);layoutMenuScreens(before,q,top,bottom);const auto expected=bottom;
  MenuState modal=before;modal.enter(UiPage::Confirm);modal.advance(120);
  UiTransitionView view;view.underlay=&before;
  composeMenu(modal,{},q,view);layoutMenuScreens(modal,q,top,bottom);
  unsigned compared=0;
  for(const auto& a:expected)if(a.menu.role==UiMenuRole::Choice){
   const auto found=std::find_if(bottom.begin(),bottom.end(),[&](const auto& b){return b.menu.role==a.menu.role&&b.menu.group==a.menu.group&&b.sprite==a.sprite&&std::fabs(b.x-a.x)<.01f&&std::fabs(b.y-a.y)<.01f&&std::fabs(b.w-a.w)<.01f&&std::fabs(b.h-a.h)<.01f;});
   assert(found!=bottom.end());++compared;
  }
  assert(compared>0);
 }
 // The movie remains full-screen/opaque across Courses, Versions and Confirm.
 MenuState course;course.selection.mode=UiMode::VS;course.selection.course=87;course.enter(UiPage::Course);course.advance(120);
 for(bool entering:{false,true})for(float elapsed:{0.f,5.f,15.f,30.f}){
  UiTransitionView view;view.active=true;view.entering=entering;view.elapsed=elapsed;view.from=UiPage::Course;view.to=UiPage::CourseVariant;
  MenuState visual=course;if(entering)visual.enter(UiPage::CourseVariant);
  composeMenu(visual,{},q,view);layoutMenuScreens(visual,q,top,bottom);bool full=false;
  for(const auto& a:top)if(a.menu.role==UiMenuRole::Preview&&a.movie!=~0u){if(!(a.alpha>.99f&&std::fabs(a.x)<.01f&&std::fabs(a.y)<.01f&&std::fabs(a.w-400)<.01f&&std::fabs(a.h-240)<.01f))std::fprintf(stderr,"movie page=%u entering=%d time=%f alpha=%f rect=%f,%f,%f,%f\n",unsigned(visual.page),entering,elapsed,a.alpha,a.x,a.y,a.w,a.h);assert(a.alpha>.99f&&std::fabs(a.x)<.01f&&std::fabs(a.y)<.01f&&std::fabs(a.w-400)<.01f&&std::fabs(a.h-240)<.01f);full=true;}
  assert(full);
 }
 // The GP entry keeps choosing eligible members without a version window.
 for(unsigned mask=0;mask<8;++mask)for(unsigned cup=0;cup<RaceCupCount;++cup){
  MenuState s;s.selection.mode=UiMode::GrandPrix;s.selection.variantMask=mask;s.selection.course=cup*4;s.enter(UiPage::Cup);s.cursor=cup-s.cupOffset();
  if(!s.cupUnlocked(cup))continue;s.input(accept);assert(s.page==UiPage::Confirm);
  for(unsigned race=0;race<4;++race){assert(Courses[s.selectedContent()].base==cup*4+race);assert(courseCategoryAllowed(s.selectedContent(),mask));if(race<3){s.enter(UiPage::Results);assert(s.input(accept)==UiAction::StartRace);}}
 }
 // Moving to a different TT course must not carry a pinned version from the old one.
 MenuState tt;tt.selection.mode=UiMode::TimeTrials;tt.selection.course=0;tt.enter(UiPage::Course);
 tt.manualVariant=true;tt.cursor=1;const unsigned randomBefore=tt.vsRandom;tt.input(accept);
 assert(tt.page==UiPage::CourseVariant&&tt.selection.course==1&&tt.selectedContent()==eligibleVariant(1,7)&&tt.vsRandom==randomBefore);
 tt.cursor=0;tt.input(accept);assert(tt.page==UiPage::Ghost&&!tt.manualVariant&&tt.selectedContent()==eligibleVariant(1,7));
 printf("PASS conditional version pages %u, explicit choices %u,408 cup/inside lists and centered course rows, GP random allowed variants\n",windows,choices);
}
