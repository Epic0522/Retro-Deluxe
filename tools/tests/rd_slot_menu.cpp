// Compile with menu_state.cpp, -DMKW_SLOT_BUILD and mapped headers first.
// Works against an empty layout, sparse assignments and full cups.
#include <mkw/menu_ui.hpp>
#include <cassert>
#include <cstdio>
using namespace mkw;

int main(){
 MenuState menu{};
 menu.selection.platformMask=AllCoursePlatforms;
 menu.selection.variantMask=7;
 menu.selection.mode=UiMode::VS;
 menu.selection.vsCourses=1;
 unsigned positions=0,arenas=0,fullCups=0;
 for(unsigned base=0;base<RaceCourseCount;++base){
  bool present=false;
  for(const auto& course:Courses)
   if(course.base==base&&course.supported&&!course.battle)present=true;
  assert(menu.baseInScope(base)==present);
  assert(menu.selectCourse(base,false)==present);
  if(!present)continue;
  ++positions;
  const auto choice=menu.selectedContent();
  assert(choice<CourseCount&&Courses[choice].supported&&Courses[choice].base==base);
  menu.selection.platformMask=AllCoursePlatforms^(1u<<coursePlatform(base));
  assert(!menu.selectCourse(base));
  menu.selection.platformMask=AllCoursePlatforms;
 }
 assert(menu.hasScopedCourses()==bool(positions));
 assert(menu.prepareVsCourses()==bool(positions));
 for(unsigned i=0;positions&&i<64;++i){
  assert(menu.drawRandomVsCourse());
  const auto choice=menu.selectedContent();
  assert(choice<CourseCount&&Courses[choice].supported&&!Courses[choice].battle);
 }
 menu.selection.mode=UiMode::GrandPrix;
 for(unsigned cup=0;cup<RaceCupCount;++cup){
  const bool full=menu.availableCupCourses(cup)==4;
  assert(menu.cupUnlocked(cup)==full);
  fullCups+=full;
 }
 assert(menu.hasScopedCourses(false,true)==bool(fullCups));
 menu.selection.mode=UiMode::Battle;
 for(unsigned i=0;i<BattleCourseCount;++i)arenas+=Courses[RaceCourseCount+i].supported;
 assert(menu.hasScopedCourses(true)==bool(arenas));
 assert(menu.prepareBattleStages()==bool(arenas));
 assert(menu.battleStageCount==arenas);
 for(unsigned i=0;i<2*arenas;++i){
  assert(Courses[menu.selectedContent()].supported&&Courses[menu.selectedContent()].battle);
  menu.nextBattleStage();
 }
 std::printf("PASS %u race positions, %u full cups, %u arenas\n",positions,fullCups,arenas);
}
