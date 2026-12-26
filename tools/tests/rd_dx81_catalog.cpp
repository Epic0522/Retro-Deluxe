#include <mkw/menu_ui.hpp>
#include <mkw/course_catalog.hpp>
#include <mkw/rd_map_assets.hpp>
#include <mkw/rd_authored_maps.hpp>
#include <mkw/menu_assets.hpp>
#include <cassert>
#include <cstring>
#include <set>
#include <string>
#include <cstdio>
using namespace mkw;
int main(){
 assert(CourseCount==410&&RaceCourseCount==204&&BattleCourseCount==40);
 assert(std::size(RdMapCourses)==CourseCount&&std::size(RdAuthoredMaps)==CourseCount);
 unsigned singles=0,dual=0,combinations=0;
 UiInput accept{};accept.accept=true;
 for(unsigned base=0;base<RaceCourseCount;++base){
  assert(Courses[base].base==base&&Courses[base].variant==0);
  std::set<unsigned> live;
  for(unsigned i=0;i<CourseCount;++i)if(Courses[i].base==base&&Courses[i].supported&&!Courses[i].battle)live.insert(i);
  assert(!live.empty());singles+=live.size()==1;
  MenuState defaults;defaults.selection.mode=UiMode::VS;defaults.selection.course=base;defaults.selection.variantMask=7;
  assert(defaults.variantChoice(0)==base&&eligibleVariant(base,7)==base);
  std::set<std::string> labels;
  for(unsigned i:live){
   assert(labels.insert(CourseVariantNames[i]).second);
   assert(RdMapCourses[i].texture&&rdAuthoredMap(i));
   assert(!std::strstr(Courses[i].name,"DX8.1"));
   if(Courses[i].variantType==6){
    ++dual;assert(live.size()==2);
    assert(std::strcmp(CourseVariantNames[i],"Remake"));
    for(unsigned j:live)if(j!=i)assert(Courses[j].variantType==1);
   }
   if(live.size()==1){assert(Courses[i].variantType==7);assert(!std::strcmp(Courses[i].name,RaceCourseNames[base]));}
   else if(!std::strcmp(CourseVariantNames[i],"Remake"))assert(Courses[i].variantType==2);
  }
  for(unsigned mask=0;mask<8;++mask){
   std::set<unsigned> expected;
   for(unsigned i:live)if(live.size()==1||(Courses[i].variantType&mask))expected.insert(i);
   assert(eligibleVariantCount(base,mask)==expected.size());
   MenuState menu;menu.selection.variantMask=mask;menu.selection.mode=UiMode::VS;menu.selection.course=base;
   std::set<unsigned> actual;
   for(unsigned rank=0;rank<expected.size();++rank){
    auto id=menu.variantChoice(rank);assert(actual.insert(id).second);assert(expected.count(id));
    assert(eligibleVariant(base,mask,rank)==id);
   }
   assert(actual==expected&&menu.variantChoice(expected.size())==CourseCount);
   menu.enter(UiPage::Course);menu.cursor=base%4;menu.input(accept);
   assert(menu.selection.variantMask==mask);
   if(expected.empty())assert(menu.page==UiPage::Course&&menu.unavailable);
   else{
    assert(expected.count(menu.selectedContent()));
    assert(menu.page==(expected.size()>1?UiPage::CourseVariant:UiPage::Confirm));
    if(expected.size()>1){
     menu.advance(120);std::vector<UiQuad> q,upper,lower;composeMenu(menu,{},q);layoutMenuScreens(menu,q,upper,lower);
     std::set<unsigned> rows;
     for(const auto& quad:lower)if(quad.menu.role==UiMenuRole::Choice){
      rows.insert(quad.menu.group);assert(quad.x>=0&&quad.y>=0&&quad.x+quad.w<=320.01f&&quad.y+quad.h<=240.01f);
     }
     assert(rows.size()==expected.size());
    }
    std::set<unsigned> draws;
    for(unsigned n=0;n<400;++n){assert(menu.selectCourse(base));auto id=menu.selectedContent();assert(expected.count(id));draws.insert(id);}
    assert(draws==expected);
   }
   ++combinations;
  }
 }
 assert(singles>0&&dual>0);
 auto find=[](const char* content){for(unsigned i=0;i<CourseCount;++i)if(!std::strcmp(Courses[i].content,content))return i;return CourseCount;};
 assert(find("rd_dx_142_1")==CourseCount);
 const char* seasons[]={"Spring","Summer","Autumn","Winter"};
 const char* seasonSources[]={"rd_dx_142_4","rd_dx_142_0","rd_dx_142_2","rd_dx_142_3"};
 for(unsigned mask:{1u,2u,4u,7u}){
  MenuState menu;menu.selection.mode=UiMode::VS;menu.selection.course=142;menu.selection.variantMask=mask;
  assert(eligibleVariantCount(142,mask)==4);
  for(unsigned n=0;n<4;++n){const unsigned i=menu.variantChoice(n);assert(i==find(seasonSources[n]));assert(!std::strcmp(CourseVariantNames[i],seasons[n]));}
 }
 const unsigned altRoute=find("rd_dx_127_0");
 assert(!std::strcmp(CourseVariantNames[altRoute],"Alt Route")&&Courses[altRoute].variantType==4);
 assert(!courseCategoryAllowed(altRoute,1)&&!courseCategoryAllowed(altRoute,2)&&courseCategoryAllowed(altRoute,4));
 assert(find("rd_dx_106_0")==CourseCount&&find("rd_dx_106_1")==106);
 assert(!std::strcmp(CourseVariantNames[119],"Original"));
 assert(!std::strcmp(CourseVariantNames[find("rd_dx_119_3")],"Remake"));
 assert(!std::strcmp(CourseVariantNames[find("rd_dx_119_1")],"Original"));
 assert(!std::strcmp(CourseVariantNames[find("rd_dx_119_2")],"MK8DX"));
 for(unsigned n=1;n<=4;++n){auto index=find(("rd_dx_160_"+std::to_string(n)).c_str());assert(index<CourseCount);assert(std::string(CourseVariantNames[index])=="Route"+std::to_string(n));}
 MenuState settings;settings.enter(UiPage::RetroDeluxeSettings);settings.selection.variantMask=0;settings.cursor=5;
 settings.advance(120);std::vector<UiQuad> q,upper,lower;composeMenu(settings,{},q);layoutMenuScreens(settings,q,upper,lower);
 bool ok=false;for(const auto& quad:lower)if(quad.menu.role==UiMenuRole::Auxiliary&&quad.menu.group==5&&quad.alpha>.9f)ok=true;
 assert(ok&&settings.count()==6);settings.input(accept);assert(settings.page==UiPage::Mode&&settings.selection.variantMask==0);
 for(unsigned mask=0;mask<8;++mask){
  MenuState vs;vs.selection.mode=UiMode::VS;vs.selection.variantMask=mask;vs.selection.vsCourses=1;
  std::set<unsigned> expected;
  for(unsigned base=0;base<RaceCourseCount;++base)if(eligibleVariantCount(base,mask))expected.insert(base);
  assert(vs.prepareVsCourses()&&vs.vsCourseCount==expected.size());
  std::set<unsigned> deck(vs.vsCourseDeck.begin(),vs.vsCourseDeck.begin()+vs.vsCourseCount);assert(deck==expected);
  for(unsigned n=0;n<vs.vsCourseCount*2;++n){assert(expected.count(vs.selection.course));assert(courseCategoryAllowed(vs.selectedContent(),mask));vs.nextVsCourse();}
  vs.selection.mode=UiMode::GrandPrix;
  for(unsigned cup=0;cup<RaceCupCount;++cup){
   bool all=true;for(unsigned row=0;row<4;++row)all&=expected.count(cup*4+row)>0;
   assert(vs.cupUnlocked(cup)==all);
  }
 }
 printf("PASS %u course/mask combinations, %u single-style courses, %u dual-category remakes, unique draw/menu entries, real layouts, route names, GP/VS pools and all-Off settings\n",combinations,singles,dual);
}
