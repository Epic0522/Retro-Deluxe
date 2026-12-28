#pragma once
#include <cstring>
#include <mkw/rd_platform_runtime.hpp>
#include <mkw/course_catalog.hpp>
namespace mkw {
inline constexpr const char* CoursePlatforms[]={"SNES","N64","GBA","GCN","DS","Wii","3DS","Wii U","SW","SW2","TOUR","GP","DKR"};
inline constexpr unsigned CoursePlatformCount=13;
// The final catalogue entry (DKR) has no historic feature.
inline constexpr unsigned PlatformFeatureCount=CoursePlatformCount-1;
enum class PlatformFeatureMode:unsigned {Off,Course,All};
inline constexpr unsigned PlatformFeatureMask=(1u<<(PlatformFeatureCount*2))-1;
inline constexpr unsigned DefaultPlatformFeatures=2u<<(2*unsigned(PlatformFeature::Wheelie));
inline constexpr PlatformFeatureMode platformFeatureMode(unsigned modes,unsigned index){
 const unsigned value=index<PlatformFeatureCount?(modes>>(2*index))&3u:0;
 return value<=2?PlatformFeatureMode(value):PlatformFeatureMode::Off;
}
inline constexpr unsigned setPlatformFeatureMode(unsigned modes,unsigned index,PlatformFeatureMode mode){
 return index<PlatformFeatureCount?(modes&~(3u<<(2*index)))|(unsigned(mode)<<(2*index)):modes;
}
inline constexpr bool platformFeatureActive(unsigned modes,PlatformFeature feature,unsigned platform){
 const unsigned index=unsigned(feature);
 const auto mode=platformFeatureMode(modes,index);
 return mode==PlatformFeatureMode::All||(mode==PlatformFeatureMode::Course&&platform==index);
}
inline constexpr unsigned activePlatformFeatures(unsigned modes,unsigned platform){
 unsigned active=0;
 for(unsigned i=0;i<PlatformFeatureCount;++i)
  if(platformFeatureActive(modes,PlatformFeature(i),platform))active|=1u<<i;
 return active;
}
inline constexpr unsigned introPlatformBadges(unsigned active,unsigned coursePlatform,bool hideSoloWii){
 constexpr unsigned wii=1u<<unsigned(PlatformFeature::Wheelie);
 if(!hideSoloWii||!(active&wii))return active;
 const unsigned others=active&~wii;
 if(!others||(coursePlatform<PlatformFeatureCount&&others==(1u<<coursePlatform)))return others;
 return active;
}
inline constexpr const char* PlatformFeatureNames[PlatformFeatureCount]={
 "Feather","Comic Effects","Red Shell Trap","Giant Banana / Super Fly","Snaking","Wheelie",
 "First Person","Anti-Gravity","Purple Drift","Charge Jump / Wall Ride","Auto-Accelerate","Hit Notifications"
};
inline constexpr unsigned AllCoursePlatforms=(1u<<CoursePlatformCount)-1;
inline unsigned coursePlatform(unsigned base){
 if(base>=CourseCount)return CoursePlatformCount;
#ifdef MKW_SLOT_BUILD
 return SlotPlatforms[base];
#else
 const char* name=Courses[base].name;
 if(!std::strncmp(name,"Wii U ",6))return 7;
 if(!std::strncmp(name,"Tour ",5)||!std::strncmp(name,"RMX ",4))return unsigned(PlatformFeature::AutoAccelerate);
 if(!std::strncmp(name,"GP",2))return 11;
 // Keep the retained prototype in the base-game Wii display bucket.
 if(!std::strncmp(name,"Beta ",5))return 5;
 for(unsigned i=0;i<CoursePlatformCount;++i){
  const auto n=std::strlen(CoursePlatforms[i]);
  if(!std::strncmp(name,CoursePlatforms[i],n)&&name[n]==' ')return i;
 }
 return CoursePlatformCount;
#endif
}
inline unsigned raceCoursePlatform(unsigned content){
 if(content>=CourseCount)return CoursePlatformCount;
 const auto& choice=Courses[content];
 // The World remake still uses its own driving rules inside the SNES cup.
 if(std::strcmp(choice.content,"rd_dx_158_0")==0||!std::strncmp(choice.name,"RMX ",4))return coursePlatform(content);
 return coursePlatform(choice.base);
}
inline bool courseInScope(unsigned base,unsigned mask){
 const unsigned platform=coursePlatform(base);
 return platform<CoursePlatformCount&&(mask&(1u<<platform));
}
}
