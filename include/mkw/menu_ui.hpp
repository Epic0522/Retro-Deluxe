#pragma once
#include <mkw/graphics_settings.hpp>
#include <mkw/menu_focus.hpp>
#include <mkw/item_mode.hpp>
#include <mkw/rd_constants.hpp>
#include <mkw/rd_course_scope.hpp>
#include <mkw/race_teams.hpp>
#include <mkw/license_records.hpp>
#include <mkw/license_times.hpp>
#include <mkw/license_unlocks.hpp>
#include <mkw/cpu_roster.hpp>
#include <mkw/title_logo_motion.hpp>
#include <array>
#include <algorithm>
#include <vector>
#include <cstdint>
namespace mkw {
enum class UiPage {Title,MainMenu,Mode,Character,Vehicle,Drift,Cup,Course,Confirm,Race,Pause,QuitConfirm,Results,Error,Strap,License,EngineClass,VSMode,BattleMode,BattleCup,BattleStage,Ghost,Intro,DriftHelp,VSRules,TeamConfirm,Settings,LicenseSettings,EraseLicense,RecordsGeneral,RecordsFavorites,RecordsOther,Unlock,BattleRules,RetroDeluxeSettings,CourseVariant,CourseScope,Platforms,PlatformFeatures,N64Effects,ItemSwitch,RoamItems,GraphicsCustom};
inline constexpr bool uiToggleGridPage(UiPage page){return page==UiPage::CourseScope||page==UiPage::N64Effects||page==UiPage::ItemSwitch||page==UiPage::RoamItems;}
inline constexpr bool uiTitleWallPage(UiPage page){
 return page==UiPage::Title||page==UiPage::License||page==UiPage::MainMenu;
}
inline constexpr unsigned UiTitleWallColumnTicks=750;
double uiLicenseScrollInitialTick(std::uint64_t titleMovieTick);
inline constexpr bool uiLicenseCardPage(UiPage page){
 return page==UiPage::Title||page==UiPage::License||page==UiPage::LicenseSettings;
}
constexpr bool uiGraphicsList(UiPage page){
 return page==UiPage::Settings||page==UiPage::GraphicsCustom;
}
inline constexpr unsigned GraphicsVisibleRows=5;
enum class UiAction {None,StartRace,RestartRace,ResumeRace,Exit,ResetRoamPosition,GrantRoamItem};
enum class UiMode {GrandPrix,TimeTrials,VS,Battle,FreeRoam};
inline constexpr unsigned UiModeCount=5;
enum class UiEngineClass {CC50,CC100,CC150,Mirror};
struct UiMainMenuControl {unsigned group;float x,y;};
// Seven source child controls in four frames. Centers combine the original
// widescreen BRCTR frame transform and child translation (source canvas units).
inline constexpr std::array<UiMainMenuControl,7> UiMainMenuControls{{
 {0,-135.f,68.8f},{1,86.4f,68.8f},{1,135.f,68.8f},{1,183.6f,68.8f},
 {2,-172.8f,-93.2f},{2,-97.2f,-93.2f},{3,135.f,-93.2f}
}};
struct UiInput {bool up=false,down=false,left=false,right=false,accept=false,back=false,start=false,switchType=false,autoStart=false; int touchSlot=-1,touchOption=-1,cupPageTurn=0;};
inline constexpr unsigned UiBattleWinCounts[]={2,3,4,5,8,10}; // original808a6d58
inline constexpr unsigned UiVsRaceCounts[]={2,3,4,5,8,10,12,16,32};
inline constexpr unsigned LicenseSettingsRows=7;
inline constexpr unsigned RdPlatformsRow=5,RdOkRow=6;
inline constexpr float licenseSettingsRowDelay(unsigned row){return 1.f+row;}
struct UiSelection {
 bool skipMainMenu=false;
 bool firstPersonCamera=false,speedometer=false,skipIntro=false;
 unsigned driver=0,vehicle=0,course=0;bool automatic=false;
 unsigned courseVariant=0;
 unsigned platformMask=AllCoursePlatforms;
 unsigned platformFeatures=DefaultPlatformFeatures;
 bool hideSoloWiiBadge=true;
 unsigned n64Effects=N64EffectSettingsMask;
 unsigned variantMask=7;bool replaceMirrorWith200cc=false;
 unsigned gameCubePrefix=1; // NGC, GCN, GC. Display only; content and save keys stay stable.
 bool switchPrefixNS=false,arcadePrefixARC=false;
 unsigned minimapMode=2;bool minimapOverview=false; // 0 overview, 1 local, 2 manual, 3 auto
 bool minimapTouchEnabled()const{return minimapMode==2;}
 bool minimapWholeView()const{return minimapMode==0||(minimapMode==2&&minimapOverview);}
 unsigned miiWeight=1,miiCharacter=30;bool miiSelected=false;
 UiMode mode=UiMode::GrandPrix;UiEngineClass engineClass=UiEngineClass::CC150;
 unsigned vsClass=2,vsCpu=0,vsVehicles=2,vsCourses=0,vsItems=0,vsRaces=4;
 std::uint32_t vsItemMask=AllSwitchItems;
 unsigned battleCpu=1,battleVehicles=2,battleCourses=0,battleItems=0,battleWins=2;
 RaceTeam humanTeam=RaceTeam::Red;
 unsigned license=0,battleStage=0;bool teams=false,coinRunners=false;
 // The retail unlocked engine-class page switches both 50cc/100cc entries
 // together between their restricted type and the combined kart/bike list.
 bool mixedEngineTypes=false;
 unsigned ledMode=0,ledBrightness=100;
 // Per-license port option,0 Off,1 primary shadow,2 Extended,3 Extended only (primary on impact).
 unsigned dynamicShadows=1;
 bool operator==(const UiSelection&)const=default;
};
struct UiCharacterInfo {const char* name;unsigned retailId,weight;};
// The first 24 entries are the cooked retail race roster. Mii identity models
// require the separate profile-rendering path before they can enter a race.
inline constexpr std::array<UiCharacterInfo,26> UiCharacters{{
 {"Mario",0,1},{"Luigi",7,1},{"Peach",16,1},{"Yoshi",10,1},
 {"Baby Mario",6,0},{"Baby Peach",1,0},{"Toad",8,0},{"Koopa Troopa",14,0},
 {"Wario",11,2},{"Waluigi",2,2},{"Donkey Kong",9,2},{"Bowser",3,2},
 {"Baby Daisy",4,0},{"Baby Luigi",12,0},{"Birdo",17,1},{"Daisy",15,1},
 {"Diddy Kong",18,1},{"Dry Bones",5,0},{"Dry Bowser",21,2},{"Funky Kong",22,2},
 {"King Boo",19,2},{"Rosalina",23,2},{"Toadette",13,0},{"Bowser Jr.",20,1},
 {"Mii Outfit A",24,1},{"Mii Outfit B",26,1}
}};
// Full retail roster in screen row order; race storage order is independent.
inline constexpr std::array<unsigned,26> UiCharacterDrivers{{
 4,13,5,12, 6,22,7,17, 0,1,2,15, 3,14,16,23, 8,9,10,11, 20,21,19,18, 24,25
}};
// Choices match GarageChoices (VehiclesPerDriver per driver) and the vehicle sprite keys.
inline constexpr const char* UiVehicleNames[3][12]={
 {"Standard Kart S","Booster Seat","Mini Beast","Standard Bike S","Bullet Bike","Bit Bike","Cheep Charger","Tiny Titan","Blue Falcon","Quacker","Magikruiser","Jet Bubble"},
 {"Standard Kart M","Classic Dragster","Wild Wing","Standard Bike M","Mach Bike","Sugarscoot","Super Blooper","Daytripper","Sprinter","Zip Zip","Sneakster","Dolphin Dasher"},
 {"Standard Kart L","Offroader","Flame Flyer","Standard Bike L","Flame Runner","Wario Bike","Piranha Prowler","Jetsetter","Honeycoupe","Shooting Star","Spear","Phantom"}
};
inline constexpr const char* UiBattleStageNames[]={"Block Plaza","Delfino Pier","Funky Stadium","Chain Chomp Wheel","Thwomp Desert","SNES Battle Course 4","GBA Battle Course 3","N64 Skyscraper","GCN Cookie Land","DS Twilight House"};
// Platform-independent navigation. Scene mutation is exclusively handled by main.
class MenuState {
public:
 UiPage page=UiPage::Strap;UiSelection selection{};
 GraphicsSettings graphics{};bool oldGraphics=false;
 unsigned cursor=0,age=0,focusAge=0;bool unavailable=false;
 bool autoRace=false; // transient, retained only through the current race set
 int previewCourse=-1;
 LicenseRecords licenseRecords{};
 std::array<CourseBestTimes,4> licenseBestTimes{};
 unsigned unlockCondition=~0u,unlockBit=~0u;
 bool unlockNextRequested=false;
 unsigned titleLicense=~0u; // transient card shown when returning from license browsing
 unsigned titleArtwork=0,lastTitleArtwork=~0u;
 std::uint32_t titleRandom=0x731f29a5u;
 std::uint64_t titleMovieTicks=0;bool titleMovieInitialized=false;
 double licenseScrollTicks=0;
 float licenseScrollRate=1.f;
 UiTitleLogoMotion titleLogo;
 std::array<bool,4> licenseOccupied{},licenseSkipMainMenu{};std::array<std::array<std::uint32_t,RaceCupCount*4>,4> licenseCups{};bool saveFailed=false;int eraseLicenseRequest=-1;
 std::array<std::array<std::uint16_t,10>,4> licenseNames{};
 std::array<LicenseUnlockFlags,4> licenseUnlocks{RdContentUnlocks,RdContentUnlocks,RdContentUnlocks,RdContentUnlocks};
 const LicenseUnlockFlags& unlocks()const{return licenseUnlocks[std::min(selection.license,3u)];}
 int selectRaceMiiRequest=-1;unsigned selectedMiiVoice=0;
 void confirmRaceMii(unsigned weight,unsigned character);
 unsigned driverWeight()const{return selection.driver<24?UiCharacters[selection.driver].weight:std::min(selection.miiWeight,2u);}
 bool driverUnlocked(unsigned driver)const;
 bool vehicleUnlocked(unsigned choice)const;
 bool cupUnlocked(unsigned cup)const;
 unsigned retroSettingValue(unsigned row)const{
  if(row<3)return bool(selection.variantMask&(1u<<row));
  if(row==3)return selection.replaceMirrorWith200cc;
  return selection.minimapMode;
 }
 bool freeRoam()const{return selection.mode==UiMode::FreeRoam;}
 unsigned courseVariantMask()const{return selection.mode==UiMode::TimeTrials||freeRoam()?7u:selection.variantMask;}
 unsigned courseSelectionMask()const{return courseVariantMask()|((selection.mode==UiMode::TimeTrials||freeRoam())?TimeTrialVariantAccess:0u);}
 unsigned availableCupCourses(unsigned cup)const;
 bool needsVariantChoice()const;
 unsigned variantChoice(unsigned slot)const;
 bool choiceVisible(unsigned slot)const;
 unsigned visibleChoiceIndex(unsigned slot)const;
 unsigned visibleChoiceCount()const;
 bool engineUnlocked(unsigned cc)const{return cc<3||(cc==3&&licenseCompleted(unlocks(),52));}
 bool mixedTypesUnlocked(unsigned cc)const{return cc>=2||(cc<2&&licenseCompleted(unlocks(),30+cc));}
 int editLicenseRequest=-1;
 unsigned auxiliaryReturnCursor=0;UiPage rulesReturn=UiPage::VSMode,licenseSettingsReturn=UiPage::MainMenu;
 UiSelection rulesEntry{};
 struct RuleSlide {
  unsigned previous=0,start=0;
  bool left=false;
 };
 RuleSlide raceCountSlide,vsItemSlide;
 bool ruleArrowRow(unsigned row)const{return row==ruleCountRow()||(page==UiPage::VSRules&&row==4);}
 unsigned cupPage=0;
 static constexpr unsigned CupTurnFrames=12;
 struct CupTurn {unsigned page=0,cursor=0,elapsed=CupTurnFrames;int direction=1;};
 CupTurn cupTurn{};
 unsigned cupPages()const;
 unsigned cupOffset()const;
 unsigned cupVisibleCount()const;
 unsigned cupChoice(unsigned slot)const;
 unsigned cupSlot(unsigned cup)const;
 void focusCup(unsigned cup);
 bool cupInScope(unsigned cup)const;
 bool baseInScope(unsigned base)const{
#ifdef MKW_SLOT_BUILD
  if(base>=CourseCount||!(base<RaceCourseCount?selectableStyleCount(base)>0:Courses[base].supported))return false;
#endif
  return courseInScope(base,selection.platformMask);
 }
 bool hasScopedCourses(bool battle=false,bool fullCup=false,unsigned variants=0)const;
 unsigned pendingPlatformMask=AllCoursePlatforms;
 static constexpr unsigned FeatureVisibleRows=6;
 unsigned featureFirstRow=0;
 float featureScroll=0;
 unsigned graphicsFirstRow=0;
 float graphicsScroll=0;
 bool scrollingList()const{
  return uiGraphicsList(page)||(page==UiPage::CourseVariant&&count()>GraphicsVisibleRows);
 }
 void changeFeatureMode(unsigned mode);
 unsigned featureSettingValue(unsigned row)const{
  return row==PlatformFeatureCount?unsigned(selection.hideSoloWiiBadge):unsigned(platformFeatureMode(selection.platformFeatures,row));
 }
 unsigned featureSettingChoices(unsigned row)const{return row==PlatformFeatureCount?2u:3u;}
 bool platformSettingsPage()const{return page==UiPage::Platforms||page==UiPage::PlatformFeatures;}
 unsigned selectedContent()const;
 std::array<unsigned,RaceCourseCount> vsCourseDeck{};unsigned vsCourseIndex=0,vsCourseCount=0;
 bool manualVariant=false;
 bool selectCourse(unsigned base,bool randomize=true);
 void changeRetroSetting(int direction=1);
 std::array<unsigned,BattleCourseCount> battleStageDeck{};unsigned battleStageIndex=0,battleStageCount=0;
 bool prepareBattleStages();void nextBattleStage();
 bool rulePage()const{return page==UiPage::VSRules||page==UiPage::BattleRules||page==UiPage::RetroDeluxeSettings||uiToggleGridPage(page)||platformSettingsPage();}
 unsigned ruleCountRow()const{return page==UiPage::BattleRules?4:5;}
 unsigned ruleOkRow()const{return page==UiPage::RetroDeluxeSettings?RdOkRow:ruleCountRow()+1;}
 unsigned platformPrefixValue(unsigned row)const{return row==3?selection.gameCubePrefix:row==4?selection.switchPrefixNS:selection.arcadePrefixARC;}
 void changePlatformPrefix(unsigned option);
 unsigned vsRandom=0x4d4b5756;
 CpuRoster cpuRoster;CpuRosterRandom cpuRandom;
 std::array<unsigned,2> recentVsPlatformBits{};
 bool prepareVsCourses();
 bool drawRandomVsCourse();
 void nextVsCourse();
 // The corner control is an independent PushButton, outside the main grid.
 unsigned auxiliarySlot()const{return page==UiPage::License?4:page==UiPage::MainMenu&&!selection.skipMainMenu?7:page==UiPage::Mode?UiModeCount:(page==UiPage::Drift||page==UiPage::VSMode||page==UiPage::BattleMode)?2:~0u;}
 // Results is the retail VS end-of-race menu (VSRaceEnd): Next Race / Quit
 // Game, or only Next after the final race of a VS set (IsFinalRace).
 // Dad requested Restart in every playable mode; retain TT's extra
 // ChangeCourse/ChangeCharacter actions. Original GP/VS/BT omit Restart. TT adds
 // Restart,ChangeCourse,ChangeCharacter before Quit (USA808a84a8..d0).
 unsigned roamItem=0;
 unsigned pauseCount()const{return freeRoam()?8u:selection.mode==UiMode::TimeTrials?5u:3u;}
 unsigned pauseQuitSlot()const{return pauseCount()>3?4u:2u;}
 const char* pauseVariant(unsigned i)const{
  static constexpr const char* tt[]={"ButtonContinue","ButtonRestart","ButtonChangeCourse","ButtonChangeCharacter","ButtonQuit"};
  return pauseCount()>3?tt[i<5?i:0]:i==0?"ButtonContinue":i==1?"ButtonRestart":"ButtonQuit";
 }
 const char* pauseLabel(unsigned i)const{
  static constexpr const char* tt[]={"Continue","Restart","Change Course","Change Character","Quit"};
  if(freeRoam()&&i>=5)return i==5?"Reset Position":i==6?"Get Item":autoRace?"Auto Drive: On":"Auto Drive: Off";
  return pauseCount()>3?tt[std::min(i,4u)]:i==0?"Continue":i==1?"Restart":"Quit";
 }
 bool finalRace=false;
 UiFocusState focus{};
 UiAction input(UiInput);
 void advance(unsigned ticks);
 void enter(UiPage);
 void raceStarted(){enter(UiPage::Race);}
 void finish(bool last=false){finalRace=last;enter(UiPage::Results);}
 // The race keeps running behind its end-of-race menu.
 bool simulates()const{return page==UiPage::Race||page==UiPage::Results;}
 // Logical Race is selected before the pause exit animation completes.
 // Its assets must survive every frame of that transition back to gameplay.
 bool retainsRaceAssets()const{return simulates()||page==UiPage::Pause||page==UiPage::QuitConfirm||page==UiPage::RoamItems;}
 unsigned count()const;unsigned columns()const;
 unsigned characterDriver(unsigned slot)const;
 unsigned vehicleChoice(unsigned slot)const;
 unsigned vehicleSlot(unsigned choice)const;
 unsigned engineClassMovie(unsigned slot)const;
 // The race runtime starts races with all 24 retail drivers and all twelve
 // machines each. Other choices stay browsable, but accepting one reports
 // "Not available" on its own page rather than at the final confirmation.
 static bool raceMode(UiMode mode){return mode==UiMode::VS||mode==UiMode::GrandPrix||mode==UiMode::TimeTrials||mode==UiMode::Battle||mode==UiMode::FreeRoam;}
 // Mirror shares source physics coordinates with a reflected race camera/input.
 static bool raceEngineClass(UiEngineClass c){return unsigned(c)<=unsigned(UiEngineClass::Mirror);}
 static bool raceDriver(unsigned driver){return driver<26;}
 static bool raceVehicle(unsigned choice){return choice<12;}
 bool supportsRace()const;
};
// A control keeps its source animation and a stable layout rectangle. Layout
// uses the latter, never the animated bounds, so slide/focus tracks cannot
// move neighbouring controls. Modal underlays retain their own page tags.
enum class UiMenuRole : uint8_t {Content,Background,Header,Footer,Title,Description,Back,Choice,Auxiliary,Name,Statistics,Preview,PreviewLabel,Information,Shade,Dialog,Notice,TitleCard,CupRecord,TimeTrialRecord};
enum class UiTouchPart : int8_t {Default=-1,Left=4,Right=5,Accept=6};
struct UiMenuLayout {
 UiPage page=UiPage::Race;UiMenuRole role=UiMenuRole::Content;
 unsigned group=0;float x=0,y=0,w=400,h=240;bool preserveAspect=false,selected=false;uint8_t columns=0;
 int8_t touchPart=int8_t(UiTouchPart::Default);
 unsigned cupPage=~0u;
};
struct UiQuad {unsigned sprite;float x,y,w,h,alpha=1;uint32_t tint=0xffffffff;bool bottom=false;float u0=0,v0=0,u1=1,v1=1;unsigned movie=~0u;std::array<uint32_t,4> corners{{0xffffffff,0xffffffff,0xffffffff,0xffffffff}};bool additive=false;unsigned vehicleIcon=~0u;uint32_t vehicleColor0=0,vehicleColor1=0xffffffff;bool fontRemap=false;uint32_t fontColor0=0,fontColor1=0xffffffff;bool affine=false;std::array<std::array<float,2>,4> positions{};UiMenuLayout menu{};float screenSlide=0;float titleTransfer=0;float previewFullAlpha=-1;unsigned licensePortrait=~0u;bool moviePreload=false;bool titleWall=false;float titleBlur=0;std::uint64_t movieTicks=0;float featureScroll=0;};
struct UiRacer {unsigned driver=0,rank=1,lap=1;bool finished=false;float x=0,z=0;};
struct UiRaceView {std::array<UiRacer,12> racers{};unsigned count=0;unsigned milliseconds=0;};
// The same command list is consumed by Citro3D and the host layout preview.
struct UiTransitionView;
void composeMenu(const MenuState&,const UiRaceView&,std::vector<UiQuad>&);
void composeMenu(const MenuState&,const UiRaceView&,std::vector<UiQuad>&,const UiTransitionView&);
void composeMenu(const MenuState&,const UiRaceView&,std::vector<UiQuad>&,const UiTransitionView&,int titleMusicMs);
// The top backdrop is drawn separately before the 3D preview. This returns
// top foreground and the entire bottom page, with bottom flags ready for
// MenuRenderer::draw. Strap/Intro and race output keep their old layout.
void layoutMenuScreens(const MenuState&,const std::vector<UiQuad>& source,
                       std::vector<UiQuad>& top,std::vector<UiQuad>& bottom);
// Allocation size of the actual sprite-index set requested by MenuRenderer.
// Does not read or retain textures; movies and live vehicle icons are excluded.
std::uint32_t uiResidentTextureBytes(const std::vector<UiQuad>&);
std::vector<UiQuad> composeMenu(const MenuState&,const UiRaceView&);
UiInput menuTouch(const MenuState&,const std::vector<UiQuad>& lower,float x,float y);
}
