#pragma once
#include <array>
#include <cstdint>

namespace mkw {
enum class PlatformFeature:unsigned {Feather,ComicWords,RedShellTrap,GiantBanana,Snaking,Wheelie,
 FirstPerson,AntiGravity,PurpleDrift,ChargeJump,AutoAccelerate,HitFeed};
enum class N64Effect:unsigned {Spin,Explosion,Collision,Boing,Drift,Poomp,Count};
inline constexpr unsigned N64EffectCount=unsigned(N64Effect::Count);
inline constexpr unsigned AllN64Effects=(1u<<N64EffectCount)-1;
inline constexpr unsigned N64AllOnCourse=1u<<N64EffectCount;
inline constexpr unsigned N64EffectSettingsMask=AllN64Effects|N64AllOnCourse;
inline constexpr const char* N64EffectNames[]={"Spin","Explosion","Collision","Boing","Drift","Poomp","All on N64 Courses"};
constexpr unsigned n64EffectsForCourse(unsigned options,unsigned platform){
 return (options&N64AllOnCourse)&&platform==unsigned(PlatformFeature::ComicWords)?AllN64Effects:options&AllN64Effects;
}
inline unsigned ActiveN64Effects=AllN64Effects;
inline bool n64EffectEnabled(N64Effect effect){return (ActiveN64Effects&(1u<<unsigned(effect)))!=0;}

// Written by the race setup thread before any racers are simulated.
inline bool ActiveAcornHeights=false;
inline unsigned ActivePlatformFeatures=1u<<unsigned(PlatformFeature::Wheelie);
enum class HoverCoursePolicy {
 Disabled, EntireCourse, PanelsOnly, StadiumBlueRoad,
 DsRainbowOriginal, DsRainbowRemake, GbaMarioCircuitMk8, DsWarioStadiumMk8,
 WiiUMarioCircuit, RainbowRoad3dsMk8dx, N64RainbowMk8,
 GcnRainbowOriginal, WiiRainbowLocal, RainbowRoad3dsOriginal, GcnRainbowRemake, Gp2WaluigiStadiumGrate,
 DragonDriftway, SunshineAirport, IceIceOutpost, Electrodrome,
 WaterPark, SweetSweetCanyon, ThwompRuins, ToadHarbor, TwistedMansion, ShyGuyFalls, ShyGuyFallsAlt,
 DolphinShoals, MountWario, CloudtopCruise, BoneDryDunes, BowserCastleMk8, RainbowRoadWiiU,
 HyruleCircuit, WildWoods, BooLakeMk8, CheeseLandMk8, RibbonRoadMk8, SherbetLandMk8,
 StadiumOptimized, WaterParkOptimized, SweetSweetCanyonOptimized, ThwompRuinsOptimized, WiiUMarioCircuitOptimized, SunshineAirportOptimized, MountWarioOptimized, CloudtopCruiseOptimized, BoneDryDunesOptimized, BowserCastleOptimized, DragonDriftwayOptimized, HyruleCircuitOptimized
};
inline HoverCoursePolicy ActiveHoverCoursePolicy=HoverCoursePolicy::Disabled;
constexpr HoverCoursePolicy hoverCoursePolicy(unsigned platform,unsigned courseFamily,unsigned layout){
 using Policy=HoverCoursePolicy;
 // Course family and layout are the two numbers in the RD asset key.
 switch(courseFamily){
 case 35: if(platform==1&&layout==2)return Policy::N64RainbowMk8; break;
 case 40: if(platform==2&&layout==0)return Policy::GbaMarioCircuitMk8; break;
 case 41: if(platform==2&&layout==2)return Policy::BooLakeMk8; break;
 case 42: if(platform==2&&layout==0)return Policy::CheeseLandMk8; break;
 case 49: if(platform==2&&layout==2)return Policy::RibbonRoadMk8; break;
 case 58: if(platform==3&&layout==2)return Policy::EntireCourse; break; // Baby Park (MK8)
 case 64: if(platform==3&&layout==2)return Policy::SherbetLandMk8; break;
 case 71:
  if(platform==3&&layout==0)return Policy::GcnRainbowOriginal;
  if(platform==3&&layout==2)return Policy::GcnRainbowRemake;
  break;
 case 84: if(platform==4&&layout==2)return Policy::DsWarioStadiumMk8; break;
 case 87:
  if(platform==4&&layout==1)return Policy::DsRainbowOriginal;
  if(platform==4&&layout==2)return Policy::DsRainbowRemake;
  break;
 case 103:
  if(platform==5&&layout<=1)return Policy::WiiRainbowLocal;
  if(platform==5&&layout==2)return Policy::EntireCourse;
  break;
 case 119:
  if(platform==6&&layout==1)return Policy::RainbowRoad3dsOriginal;
  if(platform==6&&layout==2)return Policy::RainbowRoad3dsMk8dx;
  break;
 case 120: if(platform==7&&layout==1)return Policy::StadiumOptimized; if(platform==7&&layout==0)return Policy::StadiumBlueRoad; break;
 case 121: if(platform==7&&layout==1)return Policy::WaterParkOptimized; if(platform==7&&layout==0)return Policy::WaterPark; break;
 case 122: if(platform==7&&layout==1)return Policy::SweetSweetCanyonOptimized; if(platform==7&&layout==0)return Policy::SweetSweetCanyon; break;
 case 123: if(platform==7&&layout==2)return Policy::ThwompRuinsOptimized; if(platform==7&&layout==1)return Policy::ThwompRuins; break;
 case 125: if(platform==7&&layout==1)return Policy::ToadHarbor; break;
 case 126: if(platform==7&&layout<=1)return Policy::TwistedMansion; break;
 case 127:
  if(platform==7&&layout==0)return Policy::ShyGuyFallsAlt;
  if(platform==7&&layout==1)return Policy::ShyGuyFalls;
  break;
 case 129: if(platform==7&&layout<=1)return Policy::DolphinShoals; break;
 case 131: if(platform==7&&layout==2)return Policy::MountWarioOptimized; if(platform==7&&layout==1)return Policy::MountWario; break;
 case 132: if(platform==7&&layout==2)return Policy::CloudtopCruiseOptimized; if(platform==7&&layout==1)return Policy::CloudtopCruise; break;
 case 133: if(platform==7&&layout==1)return Policy::BoneDryDunesOptimized; if(platform==7&&layout==0)return Policy::BoneDryDunes; break;
 case 134: if(platform==7&&layout==2)return Policy::BowserCastleOptimized; if(platform==7&&layout==1)return Policy::BowserCastleMk8; break;
 case 135: if(platform==7&&layout<=1)return Policy::RainbowRoadWiiU; break;
 case 140: if(platform==7&&layout==1)return Policy::HyruleCircuitOptimized; if(platform==7&&layout==0)return Policy::HyruleCircuit; break;
 case 141: if(platform==7&&layout==1)return Policy::WildWoods; break;
 case 124: if(platform==7&&layout==1)return Policy::WiiUMarioCircuitOptimized; if(platform==7&&layout==0)return Policy::WiiUMarioCircuit; break;
 case 128: if(platform==7&&layout==1)return Policy::SunshineAirportOptimized; if(platform==7&&layout==0)return Policy::SunshineAirport; break;
 case 130: if(platform==7&&layout<=1)return Policy::Electrodrome; break;
 case 137: if(platform==7&&layout==2)return Policy::DragonDriftwayOptimized; if(platform==7&&layout==1)return Policy::DragonDriftway; break;
 case 139: if(platform==7&&layout<=1)return Policy::IceIceOutpost; break;
 case 138: case 144: if(platform==7&&(layout==1||layout==2))return Policy::EntireCourse; break;
 case 145: if(platform==8&&layout==0)return Policy::EntireCourse; break; // Sky-High Sundae
 case 200: if(platform==11&&layout==1)return Policy::Gp2WaluigiStadiumGrate; break;

 }
 return Policy::Disabled;
}
struct AuthoredHoverRoute {
 struct Section {float begin, end, maxDistance=0.f;};
 unsigned pointCount;
 float maxDistance;
 std::array<Section,4> sections;
 bool airborneEntry=false;
 bool startsInHover=false;

 constexpr bool contains(float progress,float distanceSquared=0.f) const {
  for(const auto& section:sections){
   if(progress>=section.begin&&progress<section.end){
    const float limit=section.maxDistance>0.f?section.maxDistance:maxDistance;
    if(distanceSquared<limit*limit)return true;
   }
  }
  return false;
 }
};
// ENPT progress keeps crossings on the correct elevation. The Wii and 3DS
// routes include both enemy-path branches through the same selected section.
inline constexpr AuthoredHoverRoute N64Mk8HoverRoute{110,3600.f,{{{1,5.1f},{9,16.5f},{33,46},{64,106.2f}}}};
inline constexpr AuthoredHoverRoute GcnOriginalHoverRoute{93,3000.f,{{{29,49}}}};
inline constexpr AuthoredHoverRoute GcnRemakeHoverRoute{118,3600.f,{{{50,66}}}};
inline constexpr AuthoredHoverRoute WiiLocalHoverRoute{143,2600.f,{{{2,5.6f},{12,13},{95,100},{104,109}}}};
// Wii Rainbow: the bend rejoins at 102, then splits across ObjectAurora.
// Both exit edges slope down. Use the actual far edge (-41000 + 15000)
// rather than projecting the moving road height onto an ENPT fraction.
constexpr bool wiiAuroraHover(float progress,float z){
 return (progress>=100.f&&progress<111.f)||
        (((progress>=16.f&&progress<18.f)||(progress>=111.f&&progress<113.f))&&z<-26000.f);
}
inline constexpr AuthoredHoverRoute Original3dsHoverRoute{170,5500.f,{{{74,79},{120,154},{167,170}}}};
// Follow the narrow grate onto the wider elevated deck; end where the
// deck meets the solid return ramp.
inline constexpr AuthoredHoverRoute Gp2WaluigiStadiumHoverRoute{46,1100.f,{{{16.9f,23.5f},{23.5f,43.45f,1800.f}}}};
// Start at the authored blue board; leave at the join into the start/goal road.
inline constexpr AuthoredHoverRoute DragonDriftwayHoverRoute{68,3700.f,{{{.43f,65.26f}}}};
// Follow the elevated deck between its blue entry board and the glider lip.
inline constexpr AuthoredHoverRoute SunshineAirportHoverRoute{62,4900.f,{{{35.96f,42.30f}}},true};
// Both colored lanes follow the same banked deck from its start to the glider.
inline constexpr AuthoredHoverRoute IceIceOutpostHoverRoute{102,3900.f,{{{62.82f,93.22f}}}};
// ENPH group 0 forks into the two coloured decks after ENPT 30.
// CKPT 55 is beyond the launch lips. Actual touchdown releases hover.
inline constexpr AuthoredHoverRoute ElectrodromeHoverRoute{115,4400.f,{{{18,67},{68,104}}}};
// The ranges below follow the original activity landmarks in each layout.
// Distances are in the adapted course's KMP coordinates.
inline constexpr AuthoredHoverRoute WaterParkHoverRoute{45,4000.f,{{{7.49f,25.98f}}},true};
inline constexpr AuthoredHoverRoute SweetSweetCanyonHoverRoute{73,3900.f,{{{23.54f,40},{40.60f,59}}}};
inline constexpr AuthoredHoverRoute ThwompRuinsHoverRoute{85,3900.f,{{{13,18},{49,53},{54,58},{60.08f,67.4f}}}};
inline constexpr AuthoredHoverRoute TwistedMansionHoverRoute{90,3100.f,{{{3.7f,8},{28.5f,65.7f}}}};
inline constexpr AuthoredHoverRoute ShyGuyFallsHoverRoute{98,4000.f,{{{16,55.03f}}}};
inline constexpr AuthoredHoverRoute ShyGuyFallsAltHoverRoute{70,4000.f,{{{15.01f,37.15f}}}};
inline constexpr AuthoredHoverRoute DolphinShoalsHoverRoute{72,3500.f,{{{45.13f,57.12f}}}};
inline constexpr AuthoredHoverRoute MountWarioHoverRoute{111,4300.f,{{{18.15f,24.07f},{31.35f,36.24f},{53.68f,54.37f}}}};
inline constexpr AuthoredHoverRoute CloudtopCruiseHoverRoute{84,3600.f,{{{38.98f,50.049f}}}};
inline constexpr AuthoredHoverRoute BoneDryDunesHoverRoute{177,2000.f,{{{138,152}}}};
inline constexpr AuthoredHoverRoute BowserCastleMk8HoverRoute{76,4200.f,{{{12.6f,38.05f},{39,54.05f}}}};
inline constexpr AuthoredHoverRoute RainbowRoadWiiUHoverRoute{108,3600.f,{{{3.89f,22.01f},{38,67},{67,94}}},true};
inline constexpr AuthoredHoverRoute HyruleCircuitHoverRoute{105,3800.f,{{{24.06f,45},{82,87}}}};
inline constexpr AuthoredHoverRoute WildWoodsHoverRoute{114,3300.f,{{{0,35.26f},{101,114}}},false,true};
inline constexpr AuthoredHoverRoute CheeseLandMk8HoverRoute{94,3600.f,{{{39.95f,92.f}}}};
inline constexpr AuthoredHoverRoute SherbetLandMk8HoverRoute{124,2450.f,{{{87,105}}}};
// Blue climb through the elevated turn to the glider in rd_dx_120_1.
inline constexpr AuthoredHoverRoute StadiumOptimizedHoverRoute{62,3700.00f,{{{17.65f,38.12f}}}};
// Twin entry pads and submerged coaster, ending below Aqua Cups in rd_dx_121_1.
inline constexpr AuthoredHoverRoute WaterParkOptimizedHoverRoute{64,3700.00f,{{{11.35f,37.15f}}},true};
// Shared entry into the two candy roads, ending after they rejoin in rd_dx_122_1.
inline constexpr AuthoredHoverRoute SweetSweetCanyonOptimizedHoverRoute{76,3400.00f,{{{29.05f,31.00f},{39.00f,53.00f},{53.00f,64.45f}}}};
// Upper corridor and outside pool paths, plus the shared second tunnel in rd_dx_123_2.
inline constexpr AuthoredHoverRoute ThwompRuinsOptimizedHoverRoute{162,2350.00f,{{{76.75f,94.60f},{49.00f,57.00f},{63.00f,73.00f},{103.80f,115.15f}}}};
// Möbius section, identified by the directed path across its stacked crossing in rd_dx_124_1.
inline constexpr AuthoredHoverRoute WiiUMarioCircuitOptimizedHoverRoute{60,3300.00f,{{{14.35f,48.20f}}}};
// Authored gravity board and elevated loop through the final glide lip in rd_dx_128_1.
inline constexpr AuthoredHoverRoute SunshineAirportOptimizedHoverRoute{193,3600.00f,{{{131.02f,157.08f}}},true};
// Ice cave, dam wall, and ski jump in rd_dx_131_2.
inline constexpr AuthoredHoverRoute MountWarioOptimizedHoverRoute{182,3750.00f,{{{35.50f,53.10f},{67.70f,79.90f},{156.85f,159.17f}}}};
// Thundercloud between the two glider lips in rd_dx_132_2.
inline constexpr AuthoredHoverRoute CloudtopCruiseOptimizedHoverRoute{85,3700.00f,{{{52.10f,69.17f}}}};
// Raised branch marked by the authored ramp materials in rd_dx_133_1.
inline constexpr AuthoredHoverRoute BoneDryDunesOptimizedHoverRoute{149,2350.00f,{{{64.65f,81.05f}}}};
// Castle climb through both glide exits in rd_dx_134_2.
inline constexpr AuthoredHoverRoute BowserCastleOptimizedHoverRoute{82,4000.00f,{{{15.60f,41.40f},{42.00f,53.33f}}}};
// Banked route between the entry pad and the level start straight in rd_dx_137_2.
inline constexpr AuthoredHoverRoute DragonDriftwayOptimizedHoverRoute{107,3850.00f,{{{5.85f,101.80f}}}};
// Castle entrance pad through both arms of the castle route in rd_dx_140_1.
inline constexpr AuthoredHoverRoute HyruleCircuitOptimizedHoverRoute{93,3000.00f,{{{26.96f,49.35f}}}};
constexpr const AuthoredHoverRoute* authoredHoverRoute(HoverCoursePolicy policy){
 switch(policy){
 case HoverCoursePolicy::StadiumOptimized:return &StadiumOptimizedHoverRoute;
 case HoverCoursePolicy::WaterParkOptimized:return &WaterParkOptimizedHoverRoute;
 case HoverCoursePolicy::SweetSweetCanyonOptimized:return &SweetSweetCanyonOptimizedHoverRoute;
 case HoverCoursePolicy::ThwompRuinsOptimized:return &ThwompRuinsOptimizedHoverRoute;
 case HoverCoursePolicy::WiiUMarioCircuitOptimized:return &WiiUMarioCircuitOptimizedHoverRoute;
 case HoverCoursePolicy::SunshineAirportOptimized:return &SunshineAirportOptimizedHoverRoute;
 case HoverCoursePolicy::MountWarioOptimized:return &MountWarioOptimizedHoverRoute;
 case HoverCoursePolicy::CloudtopCruiseOptimized:return &CloudtopCruiseOptimizedHoverRoute;
 case HoverCoursePolicy::BoneDryDunesOptimized:return &BoneDryDunesOptimizedHoverRoute;
 case HoverCoursePolicy::BowserCastleOptimized:return &BowserCastleOptimizedHoverRoute;
 case HoverCoursePolicy::DragonDriftwayOptimized:return &DragonDriftwayOptimizedHoverRoute;
 case HoverCoursePolicy::HyruleCircuitOptimized:return &HyruleCircuitOptimizedHoverRoute;
 case HoverCoursePolicy::N64RainbowMk8:return &N64Mk8HoverRoute;
 case HoverCoursePolicy::GcnRainbowOriginal:return &GcnOriginalHoverRoute;
 case HoverCoursePolicy::GcnRainbowRemake:return &GcnRemakeHoverRoute;
 case HoverCoursePolicy::WiiRainbowLocal:return &WiiLocalHoverRoute;
 case HoverCoursePolicy::RainbowRoad3dsOriginal:return &Original3dsHoverRoute;
 case HoverCoursePolicy::DragonDriftway:return &DragonDriftwayHoverRoute;
 case HoverCoursePolicy::SunshineAirport:return &SunshineAirportHoverRoute;
 case HoverCoursePolicy::Electrodrome:return &ElectrodromeHoverRoute;
 case HoverCoursePolicy::WaterPark:return &WaterParkHoverRoute;
 case HoverCoursePolicy::SweetSweetCanyon:return &SweetSweetCanyonHoverRoute;
 case HoverCoursePolicy::ThwompRuins:return &ThwompRuinsHoverRoute;
 case HoverCoursePolicy::TwistedMansion:return &TwistedMansionHoverRoute;
 case HoverCoursePolicy::ShyGuyFalls:return &ShyGuyFallsHoverRoute;
 case HoverCoursePolicy::ShyGuyFallsAlt:return &ShyGuyFallsAltHoverRoute;
 case HoverCoursePolicy::DolphinShoals:return &DolphinShoalsHoverRoute;
 case HoverCoursePolicy::MountWario:return &MountWarioHoverRoute;
 case HoverCoursePolicy::CloudtopCruise:return &CloudtopCruiseHoverRoute;
 case HoverCoursePolicy::BoneDryDunes:return &BoneDryDunesHoverRoute;
 case HoverCoursePolicy::BowserCastleMk8:return &BowserCastleMk8HoverRoute;
 case HoverCoursePolicy::RainbowRoadWiiU:return &RainbowRoadWiiUHoverRoute;
 case HoverCoursePolicy::HyruleCircuit:return &HyruleCircuitHoverRoute;
 case HoverCoursePolicy::WildWoods:return &WildWoodsHoverRoute;
 case HoverCoursePolicy::CheeseLandMk8:return &CheeseLandMk8HoverRoute;
 case HoverCoursePolicy::SherbetLandMk8:return &SherbetLandMk8HoverRoute;
 case HoverCoursePolicy::IceIceOutpost:return &IceIceOutpostHoverRoute;
 case HoverCoursePolicy::Gp2WaluigiStadiumGrate:return &Gp2WaluigiStadiumHoverRoute;
 default:return nullptr;
 }
}
constexpr bool authoredHoverSector(HoverCoursePolicy policy,unsigned checkpoint){
 // DS Rainbow Original uses the two 3D loop volumes instead of a checkpoint.
 switch(policy){
 case HoverCoursePolicy::DsRainbowRemake:return checkpoint>=8&&checkpoint<=13;
 case HoverCoursePolicy::GbaMarioCircuitMk8:return checkpoint>=7&&checkpoint<=12;
 case HoverCoursePolicy::BooLakeMk8:return checkpoint>=16&&checkpoint<=41;
 case HoverCoursePolicy::RibbonRoadMk8:return checkpoint>=61&&checkpoint<=91;
 case HoverCoursePolicy::DsWarioStadiumMk8:return checkpoint>=34&&checkpoint<=43;
 case HoverCoursePolicy::WiiUMarioCircuit:return checkpoint>=13&&checkpoint<34;
 case HoverCoursePolicy::RainbowRoad3dsMk8dx:return checkpoint>=62&&checkpoint<=65;
 default:return false;
 }
}
inline bool racePlatformFeature(PlatformFeature feature){
 return (ActivePlatformFeatures&(1u<<unsigned(feature)))!=0;
}

struct PlatformControls {
 bool automaticThrottle=false,firstPerson=false;
 void cancelGestures(){tapPending_=selectPending_=false;sampleLookUp(0,0,false);}
 bool sampleLookUp(std::uint64_t now,int vertical,bool enabled){
  if(!enabled){upEdge_=upPending_=upLooking_=false;return false;}
  constexpr int FullUp=145, ResetUp=110;
  if(vertical<=ResetUp)upEdge_=upLooking_=false;
  if(vertical>=FullUp&&!upEdge_){
   upEdge_=true;
   if(upPending_&&now-upTime_<=260){upLooking_=true;upPending_=false;}
   else{upPending_=true;upTime_=now;}
  }
  return upLooking_;
 }
 bool cockpitInterrupted(bool inAction)const{return inAction||hitCameraTicks_>0;}
 void resetCockpitImpact(){hitCameraTicks_=0;}
 void stepCockpitImpact(bool hit){
  if(hit){hitCameraTicks_=18;selectPending_=false;}
  else if(hitCameraTicks_)--hitCameraTicks_;
 }
 void sampleThrottle(std::uint64_t now,bool down){
  if(!down)return;
  if(tapPending_&&now-tapTime_<=275){automaticThrottle=!automaticThrottle;tapPending_=false;}
  else{tapPending_=true;tapTime_=now;}
 }
 bool sampleSelect(std::uint64_t now,bool held,bool down,bool blocked=false){
  if(blocked){selectPending_=false;return false;}
  if(down){selectPending_=true;selectTime_=now;}
  if(!selectPending_)return false;
  if(now-selectTime_>=400){
   firstPerson=!firstPerson;selectPending_=false;return false;
  }
  if(held)return false;
  selectPending_=false;
  return true;
 }
private:
 std::uint64_t tapTime_=0,selectTime_=0,upTime_=0;
 unsigned hitCameraTicks_=0;
 bool tapPending_=false,selectPending_=false,upEdge_=false,upPending_=false,upLooking_=false;
};
}
