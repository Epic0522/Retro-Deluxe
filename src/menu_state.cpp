#include <mkw/course_catalog.hpp>
#include <mkw/cpu_speed.hpp>
#include <mkw/rd_save_mapping.hpp>
#include <mkw/menu_ui.hpp>
#include <mkw/roster.hpp>
#include <algorithm>
#include <cmath>

namespace mkw {
namespace {
constexpr unsigned KartChoices[]={0,1,2,6,7,8};
constexpr unsigned BikeChoices[]={3,4,5,9,10,11};
// Each row pairs a kart and bike, in the original machine family order.
constexpr unsigned AllVehicleChoices[]={0,3,1,4,2,5,6,9,7,10,8,11};

bool kartsOnly(const MenuState& m){const auto& s=m.selection;return s.mode==UiMode::GrandPrix&&s.engineClass==UiEngineClass::CC50&&(!s.mixedEngineTypes||!m.mixedTypesUnlocked(0));}
bool bikesOnly(const MenuState& m){const auto& s=m.selection;return s.mode==UiMode::GrandPrix&&s.engineClass==UiEngineClass::CC100&&(!s.mixedEngineTypes||!m.mixedTypesUnlocked(1));}

unsigned moveMainMenu(unsigned cursor,const UiInput& key){
 const auto& origin=UiMainMenuControls[cursor];
 if(key.up||key.down){
  // There are two visual rows, with different child counts. Choose the
  // closest child in the other row using original control centers.
  unsigned best=cursor;float distance=1e9f;
  for(unsigned i=0;i<UiMainMenuControls.size();++i){
   const auto& target=UiMainMenuControls[i];
   if(target.y==origin.y)continue;
   const float delta=std::fabs(target.x-origin.x);
   if(delta<distance){distance=delta;best=i;}
  }
  return best;
 }
 const unsigned first=cursor<4?0:4,last=cursor<4?3:6;
 return key.left?(cursor==first?last:cursor-1):(cursor==last?first:cursor+1);
}

void normalize(UiSelection& s){
 if(s.vsCpu>VsCpuInsane)s.vsCpu=VsCpuHard;
 s.vsItems=VsItemModes[vsItemIndex(s.vsItems)];
 s.vsItemMask&=AllSwitchItems;
 s.variantMask&=7;
 s.platformMask&=AllCoursePlatforms;if(!s.platformMask)s.platformMask=AllCoursePlatforms;
 s.gameCubePrefix=std::min(s.gameCubePrefix,2u);
 if(s.minimapMode>3)s.minimapMode=2;
 if(s.driver>=UiCharacters.size())s.driver=0;
 if(s.vehicle>=12)s.vehicle=0;
 if(s.course>=RaceCourseCount)s.course=0;
 if(s.battleStage>=BattleCourseCount)s.battleStage=0;
 if(s.license>=4)s.license=0;
 if(s.ledMode>3)s.ledMode=0;
 s.ledBrightness=std::clamp(s.ledBrightness/10,5u,10u)*10;
 s.battleCpu=std::min(s.battleCpu,2u);s.battleVehicles=std::min(s.battleVehicles,2u);
 s.battleCourses=std::min(s.battleCourses,2u);s.battleItems=std::min(s.battleItems,2u);
 if(std::find(std::begin(UiBattleWinCounts),std::end(UiBattleWinCounts),s.battleWins)==std::end(UiBattleWinCounts))s.battleWins=2;
 if(unsigned(s.mode)>=UiModeCount)s.mode=UiMode::GrandPrix;
 if(unsigned(s.engineClass)>unsigned(UiEngineClass::Mirror))s.engineClass=UiEngineClass::CC150;
}

unsigned gridColumn(UiPage page,unsigned slot,unsigned count,unsigned columns){
 // Match the reflowed character row, including profiles with locked choices.
 const unsigned rowStart=(slot/columns)*columns;
 return slot%columns+(page==UiPage::Character?columns-std::min(columns,count-rowStart):page==UiPage::CourseScope?(columns-std::min(columns,count-rowStart))/2:0);
}
unsigned moveGrid(UiPage page,unsigned cursor,unsigned count,unsigned columns,const UiInput& key){
 if(count<=1)return 0;
 const bool vertical=key.up||key.down;
 const int direction=(key.up||(!vertical&&key.left))?-1:1;
 if(page==UiPage::CourseScope){
  // The last, shorter row is centered below the three full rows.
  const unsigned row=cursor/columns;
  const unsigned last=(count-1)/columns;
  if(vertical){
   const unsigned target=(int(row)+int(last+1)+direction)%(last+1);
   if(target==last)return target*columns;
   return target*columns+(row==last?1:cursor%columns);
  }
  if(row==last)return cursor;
  return row*columns+(int(cursor%columns)+int(columns)+direction)%columns;
 }
 const unsigned rows=(count+columns-1)/columns;
 if((page==UiPage::Cup||page==UiPage::BattleCup||page==UiPage::N64Effects)&&vertical){
  // Cup rows are centered independently on the LCD. A short row starts
  // between columns, so vertical input chooses the nearest visible center.
  const unsigned row=cursor/columns;
  const unsigned targetRow=(int(row)+int(rows)+direction)%rows;
  const unsigned sourceItems=std::min(columns,count-row*columns);
  const float sourceX=float(cursor%columns)+float(columns-sourceItems)*.5f;
  const unsigned first=targetRow*columns;
  const unsigned targetItems=std::min(columns,count-first);
  unsigned closest=first;float distance=1e9f;
  for(unsigned index=0;index<targetItems;++index){
   const float targetX=float(index)+float(columns-targetItems)*.5f;
   const float delta=std::fabs(targetX-sourceX);
   if(delta<distance){closest=first+index;distance=delta;}
  }
  return closest;
 }
 const unsigned column=gridColumn(page,cursor,count,columns),row=cursor/columns;
 const unsigned limit=vertical?rows:columns;
 // Search along one axis only. This preserves spatial navigation and skips the
 // two empty slots preceding the Mii buttons instead of selecting a phantom.
 for(unsigned step=1;step<=limit;++step){
  const unsigned target=(int(vertical?row:column)+int(limit)+direction*int(step))%limit;
  for(unsigned candidate=0;candidate<count;++candidate){
   const unsigned cr=candidate/columns,cc=gridColumn(page,candidate,count,columns);
   if(vertical?(cc==column&&cr==target):(cr==row&&cc==target))return candidate;
  }
 }
 return cursor;
}
}

bool MenuState::cupInScope(unsigned cup)const{
 const bool battle=selection.mode==UiMode::Battle;
 if(cup>=(battle?BattleCupCount:RaceCupCount))return false;
 const unsigned first=(battle?RaceCourseCount:0)+cup*4;
 const unsigned rows=battle?std::min(4u,BattleCourseCount-cup*4):raceCupSize(cup);
 unsigned enabled=0;
 for(unsigned row=0;row<rows;++row)
  enabled+=baseInScope(first+row);
 return selection.mode==UiMode::GrandPrix?enabled==4:enabled>0;
}
bool MenuState::hasScopedCourses(bool battle,bool fullCup,unsigned variants)const{
 const unsigned mask=variants?variants:courseSelectionMask();
 if(fullCup){
  for(unsigned cup=0;cup<RaceCupCount;++cup){
   if(raceCupSize(cup)!=4)continue;
   bool all=true;
   for(unsigned row=0;row<4;++row)
    all&=baseInScope(cup*4+row)&&eligibleVariantCount(cup*4+row,selection.variantMask)>0;
   if(all)return true;
  }
  return false;
 }
 const unsigned first=battle?RaceCourseCount:0,count=battle?BattleCourseCount:RaceCourseCount;
 for(unsigned row=0;row<count;++row)
  if(baseInScope(first+row)&&(battle||eligibleVariantCount(first+row,mask)))return true;
 return false;
}
unsigned MenuState::cupPages()const{
 const bool battle=selection.mode==UiMode::Battle;
 const unsigned sourcePages=battle?(BattleCupCount+7)/8:std::size(RaceCupPages);
 unsigned pages=0;
 for(unsigned page=0;page<sourcePages;++page){
  const unsigned first=battle?page*8:raceCupAt(page,0);
  const unsigned count=battle?std::min(8u,BattleCupCount-first):RaceCupPages[page].count;
  for(unsigned row=0;row<count;++row){
   if(!cupInScope(battle?first+row:raceCupAt(page,row)))continue;
   ++pages;
   break;
  }
 }
 return std::max(1u,pages);
}
unsigned MenuState::cupOffset()const{
 const bool battle=selection.mode==UiMode::Battle;
 const unsigned sourcePages=battle?(BattleCupCount+7)/8:std::size(RaceCupPages);
 const unsigned target=std::min(cupPage,cupPages()-1);
 unsigned visible=0;
 for(unsigned page=0;page<sourcePages;++page){
  const unsigned first=battle?page*8:raceCupAt(page,0);
  const unsigned count=battle?std::min(8u,BattleCupCount-first):RaceCupPages[page].count;
  for(unsigned row=0;row<count;++row){
   if(!cupInScope(battle?first+row:raceCupAt(page,row)))continue;
   if(visible==target)return first;
   ++visible;
   break;
  }
 }
 return 0;
}
unsigned MenuState::cupVisibleCount()const{
 const bool battle=selection.mode==UiMode::Battle;
 const unsigned first=cupOffset(),page=raceCupPage(first);
 const unsigned count=battle?std::min(8u,BattleCupCount-first):RaceCupPages[page].count;
 unsigned visible=0;
 for(unsigned row=0;row<count;++row)visible+=cupInScope(battle?first+row:raceCupAt(page,row));
 return visible;
}
unsigned MenuState::cupChoice(unsigned slot)const{
 const bool battle=selection.mode==UiMode::Battle;
 const unsigned first=cupOffset(),page=raceCupPage(first);
 const unsigned count=battle?std::min(8u,BattleCupCount-first):RaceCupPages[page].count;
 for(unsigned row=0;row<count;++row){
  const unsigned cup=battle?first+row:raceCupAt(page,row);
  if(!cupInScope(cup))continue;
  if(slot==0)return cup;
  --slot;
 }
 return first;
}
unsigned MenuState::cupSlot(unsigned cup)const{
 for(unsigned slot=0;slot<cupVisibleCount();++slot)
  if(cupChoice(slot)==cup)return slot;
 return 0;
}
void MenuState::focusCup(unsigned cup){
 const unsigned pages=cupPages();
 for(unsigned page=0;page<pages;++page){
  cupPage=page;
  for(unsigned slot=0;slot<cupVisibleCount();++slot){
   if(cupChoice(slot)!=cup)continue;
   cursor=slot;
   return;
  }
 }
 cupPage=cursor=0;
}

unsigned MenuState::selectedContent()const{
 if(selection.mode==UiMode::Battle)return RaceCourseCount+selection.battleStage;
 return variantAllowed(selection.course,selection.courseVariant,courseSelectionMask())?
  variantCourse(selection.course,selection.courseVariant):eligibleVariant(selection.course,courseSelectionMask());
}
unsigned MenuState::variantChoice(unsigned slot)const{
 return eligibleVariant(selection.course,courseSelectionMask(),slot);
}
bool MenuState::needsVariantChoice()const{
 return (selection.mode==UiMode::TimeTrials||freeRoam()||(selection.mode==UiMode::VS&&!selection.vsCourses))&&
  eligibleVariantCount(selection.course,courseSelectionMask())>1;
}

unsigned MenuState::availableCupCourses(unsigned cup)const{
 if(selection.mode==UiMode::Battle){unsigned count=0;for(unsigned i=0;i<4;++i)count+=baseInScope(RaceCourseCount+cup*4+i);return count;}
 unsigned count=0;
 for(unsigned row=0;row<raceCupSize(cup);++row)
  count+=baseInScope(cup*4+row)&&eligibleVariantCount(cup*4+row,courseSelectionMask())>0;
 return count;
}
bool MenuState::selectCourse(unsigned base,bool randomize){
 if(!baseInScope(base))return false;
 const unsigned count=eligibleVariantCount(base,courseSelectionMask());
 if(!count)return false;
 unsigned rank=0;
 if(randomize){vsRandom=vsRandom*1664525u+1013904223u;rank=(vsRandom>>8)%count;}
 else if(base==selection.course&&variantAllowed(base,selection.courseVariant,courseSelectionMask()))return true;
 const unsigned content=eligibleVariant(base,courseSelectionMask(),rank);
 selection.course=base;selection.courseVariant=Courses[content].variant;
 return true;
}
void MenuState::changeRetroSetting(int direction){
 if(cursor<3){
  selection.variantMask^=1u<<cursor;
  unavailable=false;
 }else if(cursor==3){selection.replaceMirrorWith200cc=!selection.replaceMirrorWith200cc;unavailable=false;}
 else if(cursor==4){selection.minimapMode=(int(selection.minimapMode)+4+direction)%4;
  if(selection.minimapMode<2)selection.minimapOverview=selection.minimapMode==0;unavailable=false;}
 focusAge=0;
 uiFocusSelect(*this,cursor);
}
void MenuState::changePlatformPrefix(unsigned option){
 if(cursor==3&&option<3)selection.gameCubePrefix=option;
 else if(cursor==4&&option<2)selection.switchPrefixNS=option!=0;
 else if(cursor==5&&option<2)selection.arcadePrefixARC=option!=0;
 focusAge=0;
 uiFocusSelect(*this,cursor);
}


bool MenuState::prepareBattleStages(){
 battleStageIndex=battleStageCount=0;
 for(unsigned i=0;i<BattleCourseCount;++i)if(baseInScope(RaceCourseCount+i))battleStageDeck[battleStageCount++]=i;
 if(!battleStageCount)return false;
 if(selection.battleCourses==1)for(unsigned n=battleStageCount;n>1;--n)std::swap(battleStageDeck[n-1],battleStageDeck[cpuRandom.next(n)]);
 selection.battleStage=battleStageDeck[0];return true;
}
void MenuState::nextBattleStage(){if(battleStageCount)selection.battleStage=battleStageDeck[++battleStageIndex%battleStageCount];}
bool MenuState::prepareVsCourses(){
 vsCourseIndex=vsCourseCount=0;
 recentVsPlatformBits={};
 for(unsigned i=0;i<RaceCourseCount;++i)
  if(baseInScope(i)&&eligibleVariantCount(i,selection.variantMask))vsCourseDeck[vsCourseCount++]=i;
 if(!vsCourseCount)return false;
 if(selection.vsCourses==1){
  vsRandom^=age+selection.driver*0x9e3779b9u;
  for(unsigned n=vsCourseCount;n>1;--n){vsRandom=vsRandom*1664525u+1013904223u;std::swap(vsCourseDeck[n-1],vsCourseDeck[vsRandom%n]);}
  return drawRandomVsCourse();
 }
 return selectCourse(vsCourseDeck[0]);
}
bool MenuState::drawRandomVsCourse(){
 if(!vsCourseCount)return false;
 // For a random set, the deck prefix contains families already drawn.
 if(vsCourseIndex==vsCourseCount)vsCourseIndex=0;
 std::array<std::uint16_t,RaceCourseCount> platforms{};
 for(unsigned content=0;content<CourseCount;++content){
  if(!courseCategoryAllowed(content,selection.variantMask))continue;
  const unsigned base=Courses[content].base;
  platforms[base]|=std::uint16_t(1u<<raceCoursePlatform(content));
 }
 const auto first=vsCourseDeck.begin(),available=first+vsCourseIndex,end=first+vsCourseCount;
 const unsigned newest=recentVsPlatformBits[0],older=recentVsPlatformBits[1];
 // With fewer than three available platforms, release the oldest restriction
 // first. Even a platform used twice still needs to clear the newer slot.
 for(unsigned blocked:{newest|older,newest,0u}){
  const auto permitted=[&](unsigned base){return (platforms[base]&~blocked)!=0;};
  auto pick=std::find_if(available,end,permitted);
  if(pick==end){
   pick=std::find_if(first,available,permitted);
   if(pick==available)continue;
  }
  const unsigned base=*pick;
  const auto variantPermitted=[&](unsigned content){
   return Courses[content].base==base&&courseCategoryAllowed(content,selection.variantMask)&&
    ((1u<<raceCoursePlatform(content))&~blocked);
  };
  unsigned variants=0;
  for(unsigned i=0;i<CourseCount;++i)variants+=variantPermitted(i);
  vsRandom=vsRandom*1664525u+1013904223u;
  unsigned rank=(vsRandom>>8)%variants;
  for(unsigned i=0;i<CourseCount;++i){
   if(!variantPermitted(i))continue;
   if(rank){--rank;continue;}
   selection.course=base;
   selection.courseVariant=Courses[i].variant;
   recentVsPlatformBits={1u<<raceCoursePlatform(i),newest};
   if(pick>=available){
    std::iter_swap(available,pick);
    ++vsCourseIndex;
   }
   return true;
  }
 }
 return false;
}
void MenuState::nextVsCourse(){
 if(selection.vsCourses==1)drawRandomVsCourse();
 else if(vsCourseCount)selectCourse(vsCourseDeck[++vsCourseIndex%vsCourseCount]);
}
unsigned MenuState::count()const{
 switch(page){
 case UiPage::License:return 5;
 case UiPage::Drift:case UiPage::VSMode:return 3;
 case UiPage::Settings:return GraphicsLoadingRow+1;
 case UiPage::GraphicsCustom:return GraphicsCustomRows;
 case UiPage::LicenseSettings:return LicenseSettingsRows;
 case UiPage::VSRules:return 7;
 case UiPage::BattleRules:return 6;
 case UiPage::Mode:return UiModeCount+1;
 case UiPage::RetroDeluxeSettings:return 7;
 case UiPage::CourseScope:return CoursePlatformCount;
 case UiPage::N64Effects:return std::size(N64EffectNames);
 case UiPage::ItemSwitch:case UiPage::RoamItems:return SwitchItemCount;
 case UiPage::Platforms:return 6;
 case UiPage::PlatformFeatures:return PlatformFeatureCount+1;
 case UiPage::EngineClass:return engineUnlocked(3)?4:3;
 case UiPage::Results:return finalRace?1:2;
 case UiPage::MainMenu:return unsigned(UiMainMenuControls.size())+unsigned(!selection.skipMainMenu);
 case UiPage::Character:return unsigned(UiCharacterDrivers.size());
 case UiPage::Vehicle:return selection.mode==UiMode::Battle?2:kartsOnly(*this)||bikesOnly(*this)?6:12;
 case UiPage::TeamConfirm:return 1;
 case UiPage::BattleMode:return 3;
 case UiPage::QuitConfirm:case UiPage::EraseLicense:return 2;
 case UiPage::BattleCup:case UiPage::Cup:return cupVisibleCount();
 case UiPage::Course:return raceCupSize(selection.course/4);
 case UiPage::CourseVariant:return std::max(1u,eligibleVariantCount(selection.course,courseSelectionMask()));
 case UiPage::BattleStage:return 4;
 case UiPage::Ghost:return 1;
 case UiPage::Pause:return pauseCount();
 default:return 1;
 }
}

bool MenuState::choiceVisible(unsigned slot)const{
 if(slot>=count())return false;
 switch(page){
 case UiPage::Mode:return slot==0?hasScopedCourses(false,true):slot==3?hasScopedCourses(true):(slot==1||slot==unsigned(UiMode::FreeRoam))?hasScopedCourses(false,false,7u|TimeTrialVariantAccess):slot<3?hasScopedCourses():true;
 case UiPage::RetroDeluxeSettings:return slot!=ruleOkRow()||((selection.variantMask&7)!=0&&pendingPlatformMask!=0);
 case UiPage::Character:return driverUnlocked(characterDriver(slot))&&raceDriver(characterDriver(slot));
 case UiPage::Vehicle:return vehicleUnlocked(vehicleChoice(slot))&&raceVehicle(vehicleChoice(slot));
 case UiPage::Cup:return cupUnlocked(cupChoice(slot));
 case UiPage::BattleCup:return cupInScope(cupChoice(slot));
 case UiPage::BattleStage:return baseInScope(RaceCourseCount+selection.battleStage/4*4+slot);
 case UiPage::Course:return baseInScope(selection.course/4*4+slot)&&eligibleVariantCount(selection.course/4*4+slot,courseSelectionMask())>0;
 case UiPage::EngineClass:return engineUnlocked(slot)&&raceEngineClass(UiEngineClass(slot));
 default:return true;
 }
}
unsigned MenuState::visibleChoiceIndex(unsigned slot)const{
 unsigned n=0;for(unsigned i=0;i<slot&&i<count();++i)n+=choiceVisible(i);return n;
}
unsigned MenuState::visibleChoiceCount()const{
 unsigned n=0;for(unsigned i=0;i<count();++i)n+=choiceVisible(i);return n;
}

unsigned MenuState::columns()const{
 switch(page){
 case UiPage::License:case UiPage::MainMenu:return 2;
 case UiPage::Character:case UiPage::Cup:return 4;
 case UiPage::Vehicle:return kartsOnly(*this)||bikesOnly(*this)?1:2;
 case UiPage::BattleCup:case UiPage::CourseScope:return 4;
 case UiPage::N64Effects:return 3;
 case UiPage::ItemSwitch:case UiPage::RoamItems:return 5;
 default:return 1;
 }
}

unsigned MenuState::characterDriver(unsigned slot)const{
 return UiCharacterDrivers[std::min(slot,unsigned(UiCharacterDrivers.size()-1))];
}

unsigned MenuState::vehicleChoice(unsigned slot)const{
 if(selection.mode==UiMode::Battle)return slot?3:0;
 if(kartsOnly(*this))return KartChoices[std::min(slot,5u)];
 if(bikesOnly(*this))return BikeChoices[std::min(slot,5u)];
 return AllVehicleChoices[std::min(slot,11u)];
}

unsigned MenuState::vehicleSlot(unsigned choice)const{
 const unsigned limit=selection.mode==UiMode::Battle?2:kartsOnly(*this)||bikesOnly(*this)?6:12;
 for(unsigned i=0;i<limit;++i)if(vehicleChoice(i)==choice)return i;
 return 0;
}

unsigned MenuState::engineClassMovie(unsigned slot)const{
 slot=std::min(slot,3u);
 if(slot==3&&selection.replaceMirrorWith200cc)return 6;
 return selection.mixedEngineTypes&&slot<2&&mixedTypesUnlocked(slot)?slot+4:slot;
}

bool MenuState::driverUnlocked(unsigned driver)const{
 const unsigned id=driver<StarterDrivers.size()?StarterDrivers[driver].character:driver;
 return driver<26&&licenseCharacterUnlocked(unlocks(),id);
}
bool MenuState::vehicleUnlocked(unsigned choice)const{
 constexpr unsigned base[]={0,3,6,18,21,24,9,12,15,27,30,33};
 return choice<12&&selection.driver<26&&licenseVehicleUnlocked(unlocks(),base[choice]+driverWeight());
}
bool MenuState::cupUnlocked(unsigned cup)const{
 if(cup>=RaceCupCount||!cupInScope(cup))return false;
 bool any=false;
 for(unsigned i=0;i<raceCupSize(cup);++i){
  const bool available=eligibleVariantCount(cup*4+i,courseSelectionMask())>0;
  if(selection.mode==UiMode::GrandPrix&&!available)return false;
  any|=available;
 }
 if(!any)return false;
#ifdef MKW_SLOT_BUILD
 // A sparse layout may have no earlier cups to unlock this one.
 return true;
#else
 const int retail=retailCupForRd(cup);
 if(retail<0)return true;
 if(selection.mode==UiMode::GrandPrix)return licenseCupUnlocked(unlocks(),unsigned(retail),recordEngine(unsigned(selection.engineClass)));
 for(unsigned cc=0;cc<4;++cc)if(licenseCupUnlocked(unlocks(),unsigned(retail),cc))return true;
 return false;
#endif
}
bool MenuState::supportsRace()const{
 // Browsing a retail menu does not silently change the chosen race rules or
 // substitute a different character/machine when that runtime is unavailable.
 const bool arena=selection.mode==UiMode::Battle;
 return baseInScope(arena?RaceCourseCount+selection.battleStage:selection.course)&&(!arena||(selection.battleStage<BattleCourseCount&&(selection.vehicle==0||selection.vehicle==3)))&&(!kartsOnly(*this)||(selection.vehicle<3||(selection.vehicle>=6&&selection.vehicle<9)))&&
  (!bikesOnly(*this)||(selection.vehicle>=3&&selection.vehicle<6)||selection.vehicle>=9)&&
  driverUnlocked(selection.driver)&&vehicleUnlocked(selection.vehicle)&&(selection.driver<24||selection.miiSelected)&&
  (selection.mode!=UiMode::GrandPrix||engineUnlocked(unsigned(selection.engineClass)))&&
  (arena||(selection.mode==UiMode::VS&&selection.vsCourses)||cupUnlocked(selection.course/4))&&raceMode(selection.mode)&&(selection.mode!=UiMode::GrandPrix||raceEngineClass(selection.engineClass))&&(!selection.teams||selection.mode==UiMode::VS||arena)&&raceDriver(selection.driver)&&raceVehicle(selection.vehicle)&&(arena||(selection.course<RaceCourseCount&&selectedContent()<CourseCount));
}

void MenuState::confirmRaceMii(unsigned weight,unsigned character){
 if(selectRaceMiiRequest<24||selectRaceMiiRequest>25||weight>2)return;
 selection.driver=unsigned(selectRaceMiiRequest);selectRaceMiiRequest=-1;
 selection.miiWeight=weight;selection.miiCharacter=character;selection.miiSelected=true;
 cpuRoster.characters(selection.driver,unlocks(),cpuRandom,weight);
 if(selection.teams){vsRandom=vsRandom*1664525u+1013904223u;selection.humanTeam=RaceTeam((vsRandom>>16)&1);enter(UiPage::TeamConfirm);}
 else enter(UiPage::Vehicle);
}

void MenuState::changeFeatureMode(unsigned mode){
 if(mode>=featureSettingChoices(cursor))return;
 if(cursor==PlatformFeatureCount)selection.hideSoloWiiBadge=mode!=0;
 else selection.platformFeatures=setPlatformFeatureMode(selection.platformFeatures,cursor,PlatformFeatureMode(mode));
 focusAge=0;
 uiFocusSelect(*this,cursor);
}

void MenuState::advance(unsigned ticks){
 age+=ticks;focusAge+=ticks;
 if(page==UiPage::PlatformFeatures){
  if(cursor<featureFirstRow)featureFirstRow=cursor;
  else if(cursor>=featureFirstRow+FeatureVisibleRows)featureFirstRow=cursor+1-FeatureVisibleRows;
  const float target=float(featureFirstRow);
  if(std::fabs(featureScroll-target)>2.f)featureScroll=target;
  for(unsigned i=0;i<std::min(ticks,8u);++i)featureScroll+=(target-featureScroll)*.32f;
  if(std::fabs(featureScroll-target)<.025f)featureScroll=target;
 }
 if(scrollingList()){
  if(cursor<graphicsFirstRow)graphicsFirstRow=cursor;
  else if(cursor>=graphicsFirstRow+GraphicsVisibleRows)graphicsFirstRow=cursor+1-GraphicsVisibleRows;
  const float target=float(graphicsFirstRow);
  if(std::fabs(graphicsScroll-target)>2.f)graphicsScroll=target;
  for(unsigned i=0;i<std::min(ticks,8u);++i)graphicsScroll+=(target-graphicsScroll)*.32f;
  if(std::fabs(graphicsScroll-target)<.025f)graphicsScroll=target;
 }
 if(uiTitleWallPage(page))titleMovieTicks+=ticks;
 if(uiLicenseCardPage(page))licenseScrollTicks+=double(licenseScrollRate)*ticks;
 if(page==UiPage::Title)titleLogo.advance(ticks);
 cupTurn.elapsed+=std::min(ticks,CupTurnFrames-cupTurn.elapsed);
 uiFocusAdvance(*this,ticks);
}

void MenuState::enter(UiPage next){
 if(next==UiPage::MainMenu&&selection.skipMainMenu){autoRace=false;next=UiPage::Mode;}
 if(next==UiPage::Title||next==UiPage::MainMenu)autoRace=false;
 if(!rulePage()){
  if(next==UiPage::VSRules||next==UiPage::BattleRules||next==UiPage::RetroDeluxeSettings)rulesEntry=selection;
  if(next==UiPage::RetroDeluxeSettings||next==UiPage::CourseScope)pendingPlatformMask=selection.platformMask;
 }
 normalize(selection);
 page=next;age=focusAge=0;unavailable=false;cursor=0;
 raceCountSlide={};vsItemSlide={};
 cupTurn.elapsed=CupTurnFrames;
 switch(page){
 case UiPage::PlatformFeatures:featureFirstRow=0;featureScroll=0;break;
 case UiPage::Settings:case UiPage::GraphicsCustom:graphicsFirstRow=0;graphicsScroll=0;break;
 case UiPage::Title:{
  if(!titleMovieInitialized){
   titleRandom^=titleRandom<<13;titleRandom^=titleRandom>>17;titleRandom^=titleRandom<<5;
   titleMovieTicks=titleRandom%(RaceCupCount*2u*UiTitleWallColumnTicks);
   licenseScrollTicks=uiLicenseScrollInitialTick(titleMovieTicks);
   titleMovieInitialized=true;
  }
  if(!titleLogo.random)titleLogo.reset(titleRandom);
  // Retail 806098c0..9990: any occupied license's completion bit56
  // enables five alternate pictures; reject the immediately preceding one.
  bool alternate=false;
  for(unsigned i=0;i<4;++i)alternate|=licenseOccupied[i]&&licenseCompleted(licenseUnlocks[i],56);
  titleArtwork=0;
  if(alternate){
   do{titleRandom^=titleRandom<<13;titleRandom^=titleRandom>>17;titleRandom^=titleRandom<<5;
      titleArtwork=1+titleRandom%5;}while(titleArtwork==lastTitleArtwork);
   lastTitleArtwork=titleArtwork;
  }
  break;
 }

 case UiPage::License:cursor=selection.license;break;
 case UiPage::Mode:cursor=unsigned(selection.mode);break;
 case UiPage::EngineClass:cursor=engineUnlocked(unsigned(selection.engineClass))?unsigned(selection.engineClass):2;break;
 case UiPage::VSMode:cursor=selection.teams?1:0;break;
 case UiPage::BattleMode:cursor=selection.coinRunners?1:0;break;
 case UiPage::Character:
  for(unsigned i=0;i<UiCharacterDrivers.size();++i)if(characterDriver(i)==selection.driver){cursor=i;break;}
  break;
 case UiPage::Vehicle:cursor=vehicleSlot(selection.vehicle);break;
 case UiPage::Drift:cursor=selection.automatic?0:1;break;
 case UiPage::Cup:focusCup(selection.course/4);break;
 case UiPage::Course:focusCup(selection.course/4);cursor=selection.course%4;selectCourse(selection.course,false);break;
 case UiPage::CourseVariant:
  for(unsigned i=0;i<count();++i)if(variantChoice(i)==selectedContent()){cursor=i;break;}
  graphicsFirstRow=cursor>=GraphicsVisibleRows?cursor+1-GraphicsVisibleRows:0;
  graphicsScroll=float(graphicsFirstRow);
  break;
 case UiPage::BattleCup:focusCup(selection.battleStage/4);break;
 case UiPage::BattleStage:cursor=selection.battleStage%4;break;
 case UiPage::Ghost:cursor=0;break; // Ghost racing/replays are deferred; solo remains usable.
 case UiPage::EraseLicense:case UiPage::QuitConfirm:cursor=1;break;
 default:break;
 }
 if(!choiceVisible(cursor))for(unsigned i=0;i<count();++i)if(choiceVisible(i)){cursor=i;break;}
 uiFocusReset(*this);
}

UiAction MenuState::input(UiInput key){
 normalize(selection);
 if(page==UiPage::Unlock){if(key.accept)unlockNextRequested=true;return UiAction::None;}
 cursor=std::min(cursor,count()-1);

 if(key.touchSlot>=0&&unsigned(key.touchSlot)<count()&&choiceVisible(unsigned(key.touchSlot))){
  const unsigned previous=cursor;
  cursor=unsigned(key.touchSlot);
  if(cursor!=previous){
   if(cursor==auxiliarySlot())auxiliaryReturnCursor=previous;
   focusAge=0;unavailable=false;uiFocusSelect(*this,previous);
  }
  if(key.touchOption>=0){
   const unsigned option=unsigned(key.touchOption);
   if(page==UiPage::PlatformFeatures)changeFeatureMode(option);
   else if(page==UiPage::Platforms&&cursor>=3)changePlatformPrefix(option);
   else if(page==UiPage::VSRules&&cursor<4){
    unsigned* values[]={&selection.vsClass,&selection.vsCpu,&selection.vsVehicles,&selection.vsCourses};
    constexpr unsigned counts[]={4,3,3,3};
    if(option<counts[cursor])*values[cursor]=option;
   }else if(page==UiPage::BattleRules&&cursor<4&&option<3){
    unsigned* values[]={&selection.battleCpu,&selection.battleVehicles,&selection.battleCourses,&selection.battleItems};
    *values[cursor]=option;
   }else if(page==UiPage::RetroDeluxeSettings&&cursor<RdPlatformsRow&&option<(cursor==4?4u:2u)){
    const unsigned value=retroSettingValue(cursor);
    if(option!=value)changeRetroSetting(int(option)-int(value));
   }
   return UiAction::None;
  }
 }
 if(page==UiPage::Race){if(key.start)enter(UiPage::Pause);return UiAction::None;}
 if((page==UiPage::Pause&&(key.start||key.back))||(page==UiPage::RoamItems&&key.start)){enter(UiPage::Race);return UiAction::ResumeRace;}
 if(key.back){
  switch(page){
  case UiPage::Intro:enter(UiPage::Title);break;
  case UiPage::License:titleLicense=cursor<4?cursor:auxiliaryReturnCursor;enter(UiPage::Title);break;
  case UiPage::MainMenu:enter(UiPage::License);break;
  case UiPage::Settings:enter(UiPage::License);cursor=4;uiFocusReset(*this);break;
  case UiPage::GraphicsCustom:enter(UiPage::Settings);cursor=GraphicsPresetCount;uiFocusReset(*this);break;
  case UiPage::RecordsGeneral:case UiPage::RecordsFavorites:case UiPage::RecordsOther:enter(UiPage::LicenseSettings);break;
  case UiPage::EraseLicense:enter(UiPage::LicenseSettings);cursor=1;uiFocusReset(*this);break;
  case UiPage::LicenseSettings:
   if(selection.skipMainMenu||licenseSettingsReturn==UiPage::License)enter(UiPage::License);
   else{enter(UiPage::MainMenu);cursor=7;uiFocusReset(*this);}
   break;
  case UiPage::Mode:enter(selection.skipMainMenu?UiPage::License:UiPage::MainMenu);break;
  case UiPage::Platforms:enter(UiPage::RetroDeluxeSettings);cursor=RdPlatformsRow;uiFocusReset(*this);break;
  case UiPage::CourseScope:enter(UiPage::Platforms);cursor=1;uiFocusReset(*this);break;
  case UiPage::N64Effects:enter(UiPage::Platforms);cursor=2;uiFocusReset(*this);break;
  case UiPage::RoamItems:enter(UiPage::Pause);cursor=6;uiFocusReset(*this);break;
  case UiPage::ItemSwitch:enter(UiPage::VSRules);cursor=4;uiFocusReset(*this);break;
  case UiPage::PlatformFeatures:enter(UiPage::Platforms);break;
  case UiPage::RetroDeluxeSettings:
   selection=rulesEntry;
   enter(UiPage::Mode);cursor=UiModeCount;uiFocusReset(*this);break;
  case UiPage::EngineClass:case UiPage::VSMode:case UiPage::BattleMode:enter(UiPage::Mode);break;
  case UiPage::Character:
   enter(selection.mode==UiMode::GrandPrix?UiPage::EngineClass:selection.mode==UiMode::VS?UiPage::VSMode:selection.mode==UiMode::Battle?UiPage::BattleMode:UiPage::Mode);break;
  case UiPage::TeamConfirm:enter(UiPage::Character);break;
  case UiPage::Vehicle:enter(selection.teams?UiPage::TeamConfirm:UiPage::Character);break;
  case UiPage::BattleRules:case UiPage::VSRules:enter(rulesReturn);cursor=auxiliarySlot();uiFocusReset(*this);break;
  case UiPage::DriftHelp:enter(UiPage::Drift);cursor=2;uiFocusReset(*this);break;
  case UiPage::Drift:enter(UiPage::Vehicle);break;
  case UiPage::Cup:case UiPage::BattleCup:enter(UiPage::Drift);break;
  case UiPage::Course:enter(UiPage::Cup);break;
  case UiPage::CourseVariant:enter(UiPage::Course);break;
  case UiPage::BattleStage:enter(UiPage::BattleCup);break;
  case UiPage::Ghost:enter(needsVariantChoice()?UiPage::CourseVariant:UiPage::Course);break;
  case UiPage::Confirm:case UiPage::Error:
   if(selection.mode==UiMode::TimeTrials){enter(UiPage::Ghost);break;}
   if(needsVariantChoice()){enter(UiPage::CourseVariant);break;}
   if((selection.mode==UiMode::VS&&selection.vsCourses)||(selection.mode==UiMode::Battle&&selection.battleCourses)){enter(UiPage::Drift);break;}
   enter(selection.mode==UiMode::GrandPrix?UiPage::Cup:selection.mode==UiMode::Battle?UiPage::BattleStage:selection.mode==UiMode::TimeTrials?UiPage::Ghost:UiPage::Course);break;
  case UiPage::QuitConfirm:enter(UiPage::Pause);cursor=pauseQuitSlot();break;
  default:break;
  }
  return UiAction::None;
 }
 if(page==UiPage::Cup||page==UiPage::BattleCup){
  if(!count()){unavailable=key.accept;return UiAction::None;}
  if(cupTurn.elapsed<CupTurnFrames&&
     (key.up||key.down||key.left||key.right||key.cupPageTurn))return UiAction::None;
  const unsigned pages=cupPages();
  int direction=pages>1?std::clamp(key.cupPageTurn,-1,1):0;
  if(!direction){
   if(key.left&&cursor%4==0)direction=-1;
   else if(key.right&&(cursor%4==3||cursor+1==count()))direction=1;
  }
  if(direction){
   const unsigned row=cursor/4;
   cupTurn={cupPage,cursor,0,direction};
   cupPage=(cupPage+pages+direction)%pages;
   const unsigned first=std::min(row,(count()-1)/4)*4;
   cursor=first+(direction<0?std::min(3u,count()-first-1):0);
   focusAge=0;uiFocusReset(*this);return UiAction::None;
  }
 }
 if(page==UiPage::Course&&selection.mode==UiMode::TimeTrials&&key.switchType){
  const unsigned base=selection.course/4*4+cursor;
  if(!selectCourse(base,false))return UiAction::None;
  // Catalog variants keep their source/save IDs after a middle entry retires.
  // Cycle eligible rows, rather than assuming those IDs are contiguous.
  const unsigned mask=courseSelectionMask(),count=eligibleVariantCount(base,mask);
  for(unsigned rank=0;rank<count;++rank){
   const unsigned content=eligibleVariant(base,mask,rank);
   if(Courses[content].variant==selection.courseVariant){
    const unsigned next=eligibleVariant(base,mask,(rank+1)%count);
    selection.courseVariant=Courses[next].variant;break;
   }
  }
  manualVariant=true;focusAge=0;return UiAction::None;
 }
 if(key.switchType&&page==UiPage::License){
  if(cursor<licenseOccupied.size()&&licenseOccupied[cursor]&&licenseSkipMainMenu[cursor]){
   selection.license=cursor;selection.skipMainMenu=licenseSkipMainMenu[cursor];
   licenseSettingsReturn=UiPage::License;enter(UiPage::LicenseSettings);
  }
  return UiAction::None;
 }
 if(key.switchType&&page==UiPage::EngineClass){
  if(!mixedTypesUnlocked(0)&&!mixedTypesUnlocked(1))return UiAction::None;
  // GPClassSelect::OnStartPress (USA 80825168) uses one toggle for both
  // unlocked classes. The current highlighted class does not limit it.
  selection.mixedEngineTypes=!selection.mixedEngineTypes;
  focusAge=0;unavailable=false;
  return UiAction::None;
 }
 if(page==UiPage::GraphicsCustom&&(key.left||key.right)){
  if(!oldGraphics||cursor==6)toggleGraphicsSetting(graphics,cursor);
  else unavailable=true;
  return UiAction::None;
 }
 if(page==UiPage::LicenseSettings&&cursor>=2&&cursor<LicenseSettingsRows&&(key.left||key.right)){
  if(cursor==2)selection.ledMode=(selection.ledMode+(key.left?3:1))%4;
  else if(cursor==3)selection.dynamicShadows=(selection.dynamicShadows+(key.left?3u:1u))%4;
  else if(cursor==4)selection.ledBrightness=unsigned(std::clamp(int(selection.ledBrightness)+(key.left?-10:10),50,100));
  else if(cursor==5)selection.skipMainMenu=!selection.skipMainMenu;
  else selection.skipIntro=!selection.skipIntro;
  focusAge=0;return UiAction::None;
 }
 if(page==UiPage::PlatformFeatures&&(key.left||key.right)){
  const unsigned choices=featureSettingChoices(cursor);
  changeFeatureMode((featureSettingValue(cursor)+(key.left?choices-1:1u))%choices);
  return UiAction::None;
 }
 if(page==UiPage::Platforms&&cursor>=3&&(key.left||key.right)){
  const unsigned count=cursor==3?3u:2u;
  changePlatformPrefix((platformPrefixValue(cursor)+(key.left?count-1:1u))%count);
  return UiAction::None;
 }
 if(page==UiPage::RetroDeluxeSettings&&(key.left||key.right)){
  if(cursor>=RdPlatformsRow){cursor=cursor==RdOkRow?RdPlatformsRow:RdOkRow;uiFocusReset(*this);}
  else changeRetroSetting(key.left?-1:1);
  return UiAction::None;
 }
 if((page==UiPage::VSRules||page==UiPage::BattleRules)&&(key.left||key.right)&&cursor<ruleOkRow()){
  if(page==UiPage::BattleRules){
   if(cursor==4){unsigned i=0;while(i+1<std::size(UiBattleWinCounts)&&UiBattleWinCounts[i]!=selection.battleWins)++i;
    selection.battleWins=UiBattleWinCounts[(i+std::size(UiBattleWinCounts)+(key.left?-1:1))%std::size(UiBattleWinCounts)];
   }else{unsigned* values[]={&selection.battleCpu,&selection.battleVehicles,&selection.battleCourses,&selection.battleItems};
    auto& value=*values[cursor];value=(value+3+(key.left?-1:1))%3;}
   focusAge=0;return UiAction::None;
  }
  if(cursor==5){
   unsigned i=0;while(i+1<std::size(UiVsRaceCounts)&&UiVsRaceCounts[i]!=selection.vsRaces)++i;
   raceCountSlide={selection.vsRaces,age,key.left};
   selection.vsRaces=UiVsRaceCounts[(i+std::size(UiVsRaceCounts)+(key.left?-1:1))%std::size(UiVsRaceCounts)];focusAge=0;return UiAction::None;
  }
  if(cursor==4){
   const unsigned index=vsItemIndex(selection.vsItems);
   vsItemSlide={index+1,age,key.left};
   selection.vsItems=VsItemModes[(index+VsItemModes.size()+(key.left?-1:1))%VsItemModes.size()];
   focusAge=0;return UiAction::None;
  }
  unsigned* values[]={&selection.vsClass,&selection.vsCpu,&selection.vsVehicles,&selection.vsCourses};
  const unsigned counts[]={4,3,3,3};
  auto& value=*values[cursor];
  value=(value+counts[cursor]+(key.left?-1:1))%counts[cursor];
  focusAge=0;return UiAction::None;
 }
 if(key.up||key.down||key.left||key.right){
  const unsigned previousCursor=cursor;
  const unsigned auxiliary=auxiliarySlot();
  const bool hasAuxiliary=auxiliary!=~0u;
  const bool topRow=page==UiPage::MainMenu?cursor<4:cursor==0;
  const bool rightEdge=page!=UiPage::MainMenu||cursor==3||cursor==6;
  if(page==UiPage::Character||page==UiPage::Vehicle||page==UiPage::Cup||page==UiPage::Course||page==UiPage::BattleStage||uiToggleGridPage(page)||page==UiPage::EngineClass||page==UiPage::RetroDeluxeSettings){
   std::array<unsigned,26> visible{};unsigned n=0,current=0;
   for(unsigned i=0;i<count()&&n<visible.size();++i)if(choiceVisible(i)){if(i==cursor)current=n;visible[n++]=i;}
   if(n){
    unsigned next=0;
    if(columns()==1){const int step=key.up||(!key.down&&key.left)?-1:1;next=(int(current)+int(n)+step)%n;}
    else next=moveGrid(page,current,n,columns(),key);
    cursor=visible[next];
   }
  }else if(page==UiPage::Pause&&freeRoam()){
   if(cursor<5){
    if(key.down)++cursor;
    else if(key.up)cursor=cursor?cursor-1:5;
    else if(key.right)cursor=7;
    else if(key.left)cursor=5;
   }else if(key.up)cursor=4;
   else if(key.down)cursor=0;
   else cursor=5+(cursor-5+(key.left?2u:1u))%3;
  }else if(page==UiPage::License){
   // The round settings button is below the two rows of license cards.
   // Up restores the lower card from the column used to reach this row.
   if(cursor==auxiliary){
    if(key.up)cursor=2+auxiliaryReturnCursor%2;
   }else if(key.down&&cursor>=2){
    auxiliaryReturnCursor=cursor;cursor=auxiliary;
   }else cursor=moveGrid(page,cursor,auxiliary,columns(),key);
  }else if(hasAuxiliary&&cursor==auxiliary){
   cursor=std::min(auxiliaryReturnCursor,auxiliary-1);
  }else if(hasAuxiliary&&((key.up&&topRow)||(key.right&&rightEdge))){
   auxiliaryReturnCursor=cursor;cursor=auxiliary;
  }else if(page==UiPage::MainMenu)cursor=moveMainMenu(cursor,key);
  else if(columns()==1){
   // Horizontal input also traverses a one-column control group, as it does
   // when navigating the same controls with the Wii controller sideways.
   const int step=key.up||(!key.down&&key.left)?-1:1;
   const unsigned controls=hasAuxiliary?auxiliary:count();
   cursor=(int(cursor)+int(controls)+step)%controls;
  }else cursor=moveGrid(page,cursor,hasAuxiliary?auxiliary:count(),columns(),key);
  if(cursor!=previousCursor)focusAge=0;
  uiFocusSelect(*this,previousCursor);unavailable=false;
 }
 if(!key.accept&&!(key.start&&(page==UiPage::Title||page==UiPage::Strap||page==UiPage::Intro)))return UiAction::None;
 // Corner destinations are handled separately from the grid: never turn
 // a settings/help activation into a license choice or manual-drift selection.
 if(cursor==auxiliarySlot()){
  if(page==UiPage::License){enter(UiPage::Settings);return UiAction::None;}
  if(page==UiPage::MainMenu){licenseSettingsReturn=UiPage::MainMenu;enter(UiPage::LicenseSettings);return UiAction::None;}
  if(page==UiPage::Mode)enter(UiPage::RetroDeluxeSettings);
  else if(page==UiPage::Drift)enter(UiPage::DriftHelp);
  else if(page==UiPage::VSMode||page==UiPage::BattleMode){rulesReturn=page;enter(page==UiPage::BattleMode?UiPage::BattleRules:UiPage::VSRules);}
  else unavailable=true;
  return UiAction::None;
 }
 switch(page){
 case UiPage::Strap:enter(UiPage::Intro);break;
 case UiPage::Intro:enter(UiPage::Title);break;
 case UiPage::Title:enter(UiPage::License);if(titleLicense<4)cursor=titleLicense;uiFocusReset(*this);break;
 case UiPage::License:
  if(cursor>=licenseOccupied.size()){unavailable=true;break;}
  selection.license=cursor;selection.skipMainMenu=licenseOccupied[cursor]&&licenseSkipMainMenu[cursor];enter(UiPage::MainMenu);break;
 case UiPage::Settings:
  if(cursor==GraphicsPresetCount)enter(UiPage::GraphicsCustom);
  else if(cursor==GraphicsLoadingRow)graphics.detailedLoading=!graphics.detailedLoading;
  else if(!oldGraphics)graphics=graphicsPreset(cursor,graphics.rotateMap,graphics.detailedLoading);
  else unavailable=true;
  break;
 case UiPage::GraphicsCustom:
  if(!oldGraphics||cursor==6)toggleGraphicsSetting(graphics,cursor);
  else unavailable=true;
  break;
 case UiPage::RecordsGeneral:enter(UiPage::RecordsFavorites);break;
 case UiPage::RecordsFavorites:enter(UiPage::RecordsOther);break;
 case UiPage::RecordsOther:enter(UiPage::RecordsGeneral);break;
 case UiPage::LicenseSettings:
  if(cursor==0)editLicenseRequest=int(selection.license);
  else if(cursor==1)enter(UiPage::EraseLicense);
  else if(cursor==2)selection.ledMode=(selection.ledMode+1)%4;
  else if(cursor==3)selection.dynamicShadows=(selection.dynamicShadows+1)%4;
  else if(cursor==4)selection.ledBrightness=selection.ledBrightness>=100?50:selection.ledBrightness+10;
  else if(cursor==5)selection.skipMainMenu=!selection.skipMainMenu;
  else if(cursor==6)selection.skipIntro=!selection.skipIntro;
  break;
 case UiPage::EraseLicense:if(cursor==0){eraseLicenseRequest=int(selection.license);enter(UiPage::License);}else{enter(UiPage::LicenseSettings);cursor=1;uiFocusReset(*this);}break;
 case UiPage::MainMenu:if(cursor==0)enter(UiPage::Mode);else unavailable=true;break;
 case UiPage::Mode:
  if(!choiceVisible(cursor)||!raceMode(UiMode(cursor))){unavailable=true;break;}
  selection.mode=UiMode(cursor);selection.teams=false;
  if(selection.mode==UiMode::GrandPrix)selection.engineClass=UiEngineClass::CC50;
  enter(selection.mode==UiMode::GrandPrix?UiPage::EngineClass:selection.mode==UiMode::VS?UiPage::VSMode:selection.mode==UiMode::Battle?UiPage::BattleMode:UiPage::Character);break;
 case UiPage::EngineClass:
  if(!engineUnlocked(cursor)||!raceEngineClass(UiEngineClass(cursor))){unavailable=true;break;}
  selection.engineClass=UiEngineClass(cursor);enter(UiPage::Character);break;
 case UiPage::BattleRules:case UiPage::VSRules:
  if(cursor==ruleOkRow()){enter(rulesReturn);cursor=auxiliarySlot();uiFocusReset(*this);}
  else if(page==UiPage::VSRules&&cursor==4&&selection.vsItems==ItemSwitchMode)enter(UiPage::ItemSwitch);
  break;
 case UiPage::CourseScope:
  pendingPlatformMask^=1u<<cursor;focusAge=0;break;
 case UiPage::N64Effects:
  selection.n64Effects^=1u<<cursor;focusAge=0;break;
 case UiPage::RoamItems:
  roamItem=cursor;enter(UiPage::Race);return UiAction::GrantRoamItem;
 case UiPage::ItemSwitch:
  selection.vsItemMask^=1u<<cursor;focusAge=0;break;
 case UiPage::Platforms:{
  constexpr UiPage pages[]{UiPage::PlatformFeatures,UiPage::CourseScope,UiPage::N64Effects};
  if(cursor<std::size(pages))enter(pages[cursor]);
  else changePlatformPrefix((platformPrefixValue(cursor)+1)%(cursor==3?3:2));
  break;
 }
 case UiPage::PlatformFeatures:
  changeFeatureMode((featureSettingValue(cursor)+1)%featureSettingChoices(cursor));break;
 case UiPage::RetroDeluxeSettings:
  if(cursor==RdPlatformsRow){enter(UiPage::Platforms);break;}
  if(cursor==ruleOkRow()){
   if(!choiceVisible(cursor))break;
   selection.platformMask=pendingPlatformMask;
   if(!baseInScope(selection.course))for(unsigned base=0;base<RaceCourseCount;++base)if(selectCourse(base,false))break;
   enter(UiPage::Mode);cursor=UiModeCount;uiFocusReset(*this);
  }
  else changeRetroSetting();
  break;
 case UiPage::VSMode:
  selection.teams=cursor==1;enter(UiPage::Character);break;
 case UiPage::BattleMode:selection.coinRunners=cursor==1;selection.teams=true;enter(UiPage::Character);break;
 case UiPage::Character:
  // Includes the two Mii outfits, which also need Mii data.
  if(!driverUnlocked(characterDriver(cursor))||!raceDriver(characterDriver(cursor))){unavailable=true;break;}
  if(characterDriver(cursor)>=24){selectRaceMiiRequest=int(characterDriver(cursor));break;}
  selection.driver=characterDriver(cursor);
  cpuRoster.characters(selection.driver,unlocks(),cpuRandom);
  if(selection.teams){vsRandom=vsRandom*1664525u+1013904223u;selection.humanTeam=RaceTeam((vsRandom>>16)&1);enter(UiPage::TeamConfirm);}
  else enter(UiPage::Vehicle);break;
 case UiPage::TeamConfirm:enter(UiPage::Vehicle);break;
 case UiPage::Vehicle:
  if(!vehicleUnlocked(vehicleChoice(cursor))||!raceVehicle(vehicleChoice(cursor))){unavailable=true;break;}
  selection.vehicle=vehicleChoice(cursor);
  cpuRoster.vehicles(selection.vehicle,selection.mode==UiMode::VS?selection.vsVehicles:selection.mode==UiMode::Battle?selection.battleVehicles:2u,selection.mode==UiMode::Battle,unlocks(),cpuRandom);
  enter(UiPage::Drift);break;
 case UiPage::DriftHelp:enter(UiPage::Drift);cursor=2;uiFocusReset(*this);break;
 case UiPage::Drift:selection.automatic=cursor==0;
  if(selection.mode==UiMode::Battle&&selection.battleCourses){if(!prepareBattleStages()){unavailable=true;break;}enter(UiPage::Confirm);break;}
  if(selection.mode==UiMode::VS&&selection.vsCourses){if(!prepareVsCourses()){unavailable=true;break;}enter(UiPage::Confirm);}
  else enter(selection.mode==UiMode::Battle?UiPage::BattleCup:UiPage::Cup);break;
 case UiPage::Cup:
  if(!cupUnlocked(cupChoice(cursor))){unavailable=true;break;}
  // A Grand Prix selects the whole cup. VS and Time Trials select a course.
  manualVariant=false;
  if(selection.course/4!=cupChoice(cursor)||selection.mode==UiMode::GrandPrix){selection.course=cupChoice(cursor)*4;selection.courseVariant=0;}
  if(selection.mode==UiMode::GrandPrix){
   const unsigned preferred=preferredCourseVariant(selection.course,courseSelectionMask());
   if(preferred<CourseCount)selection.courseVariant=Courses[preferred].variant;
   if(!selectCourse(selection.course)){unavailable=true;break;}
  }
  enter(selection.mode==UiMode::GrandPrix?UiPage::Confirm:UiPage::Course);break;
 case UiPage::Course:{
  const unsigned base=selection.course/4*4+cursor;
  const bool pinned=manualVariant&&base==selection.course;
  if(!selectCourse(base,false)){unavailable=true;break;}
  if(needsVariantChoice()){enter(UiPage::CourseVariant);break;}
  if(!pinned&&!selectCourse(base)){unavailable=true;break;}
  manualVariant=false;
  enter(selection.mode==UiMode::TimeTrials?UiPage::Ghost:UiPage::Confirm);break;
 }
 case UiPage::CourseVariant:{
  const unsigned content=variantChoice(cursor);
  if(content>=CourseCount){unavailable=true;break;}
  selection.courseVariant=Courses[content].variant;
  manualVariant=false;enter(selection.mode==UiMode::TimeTrials?UiPage::Ghost:UiPage::Confirm);break;
 }
 case UiPage::Ghost:enter(UiPage::Confirm);break;
 case UiPage::BattleCup:
  if(selection.battleStage/4!=cupChoice(cursor))selection.battleStage=cupChoice(cursor)*4;
  enter(UiPage::BattleStage);break;
 case UiPage::BattleStage:if(!choiceVisible(cursor)){unavailable=true;break;}selection.battleStage=selection.battleStage/4*4+cursor;enter(UiPage::Confirm);break;
 case UiPage::Confirm:if(supportsRace()){autoRace=!freeRoam()&&key.autoStart;return UiAction::StartRace;}unavailable=true;break;
 case UiPage::Pause:
  if(cursor==0){enter(UiPage::Race);return UiAction::ResumeRace;}
  if(cursor==1)return UiAction::RestartRace;
  if(pauseCount()>3){
   if(cursor==2){enter(UiPage::Cup);break;}
   if(cursor==3){enter(UiPage::Character);break;}
   if(cursor==5){enter(UiPage::Race);return UiAction::ResetRoamPosition;}
   if(cursor==6){enter(UiPage::RoamItems);break;}
   if(cursor==7){autoRace=!autoRace;focusAge=0;break;}
  }
  enter(UiPage::QuitConfirm);break;
 case UiPage::QuitConfirm:
  if(cursor==0)enter(UiPage::MainMenu);else{enter(UiPage::Pause);cursor=pauseQuitSlot();}break;
 case UiPage::Results:
  // RaceMenu::OnButtonClick (USA 0x80838664): Next goes to the VS course
  // choice (section 0x4B); Quit (and, without the award scene, the final
  // race's Next) returns to the menus (section 0x41).
  // A Grand Prix goes straight on to the cup's next course.
  if(cursor==0&&!finalRace&&selection.mode==UiMode::GrandPrix){if(!selectCourse(selection.course/4*4+std::min(selection.course%4+1,raceCupSize(selection.course/4)-1))){unavailable=true;break;}enter(UiPage::Confirm);return UiAction::StartRace;}
  if(cursor==0&&!finalRace&&selection.mode==UiMode::Battle&&selection.battleCourses){nextBattleStage();enter(UiPage::Confirm);return UiAction::StartRace;}
  if(cursor==0&&!finalRace&&selection.mode==UiMode::VS&&selection.vsCourses){nextVsCourse();enter(UiPage::Confirm);return UiAction::StartRace;}
  if(cursor==0&&!finalRace)enter(selection.mode==UiMode::Battle?UiPage::BattleCup:UiPage::Cup);
  else enter(UiPage::MainMenu);
  break;
 case UiPage::Error:if(needsVariantChoice()){enter(UiPage::CourseVariant);break;}enter(selection.mode==UiMode::GrandPrix?UiPage::Cup:selection.mode==UiMode::Battle?UiPage::BattleStage:selection.mode==UiMode::TimeTrials?UiPage::Ghost:UiPage::Course);break;
 default:break;
 }
 return UiAction::None;
}
}
