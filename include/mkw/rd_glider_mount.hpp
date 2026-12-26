#pragma once
#include <algorithm>
#include <cmath>
#include <span>
#include <mkw/visibility.hpp>
#include <mkw/math.hpp>
#include <mkw/rd_glider_vehicle_mounts.hpp>
#include <mkw/vehicle_rest_data.hpp>

namespace mkw::rd_glider {

// Match the stock MK7 canopy-to-rear-tire ratio on Standard Kart M.
inline constexpr float GliderSpanUnit=11.64f;
inline constexpr float GliderMastUnit=5.38507652f;
inline constexpr float PoleFootY=-2.21f;
inline constexpr float PoleFootZ=1.12f;
inline constexpr float CanopyHingeY=13.f;
inline constexpr float PoleNoseZ=12.38f;
inline constexpr unsigned BabyBoosterVehicle=3;
inline constexpr float BabyBoosterRearLink=54.f;

struct InstalledWing {
    Vec3 engine;
    float verticalUnit;
    float spanUnit;
    float deployedRake;
    bool detailedChassis;
};

// The deployment springs scale the geometry about the three vertices at the
// foot of the stock mast. Adapt its reach to the Wii chassis and rider.
constexpr InstalledWing installWing(unsigned vehicle,unsigned character,float seatY,float seatZ) {
    const bool shortBowserCowl=character==3||character==21;
    auto engine=EngineWingMounts[vehicle];
    if(shortBowserCowl&&vehicle==23)engine=EngineWingBowserFlameRunner;
    if(shortBowserCowl&&vehicle==32)engine=EngineWingBowserSpear;
    constexpr float stockRise=CanopyHingeY-PoleFootY;
    const bool bike=vehicle>=18;
    const float spanUnit=GliderSpanUnit*(bike?.86f:1.f);
    const float desiredHeight=vehicle==BabyBoosterVehicle?236.f:seatY+(bike?162.f:169.f);
    const float verticalUnit=std::max(GliderMastUnit,(desiredHeight-engine.y)/stockRise);

    // Installed blade angle follows the original canopy support at full reach.
    constexpr float widestDeploy=1.21f;
    constexpr float noseRise=(11.73f-PoleFootY)/stockRise;
    const float forwardRoom=std::max(0.f,(seatZ-42.f-engine.z)/widestDeploy);
    const float rake=std::max(0.f,((PoleNoseZ-PoleFootZ)*spanUnit-forwardRoom)/noseRise);
    // The distant Quacker drops its engine cover, and the two Bowser
    // Flame Runner LODs use the long body instead of their short cowl.
    return {engine,verticalUnit,spanUnit,rake*(bike?.15f:.23f),
            vehicle==27||(vehicle==23&&shortBowserCowl)};
}

struct MastPlacement {
    float verticalUnit;
    float rearExtension;
    float rise;
    float rake;
    bool lowerSocket;
};

inline MastPlacement planMast(const InstalledWing& mount,std::span<const Bounds> joints,
                              unsigned vehicle,unsigned character,float seatY,float seatZ){
    constexpr float margin=5.f;
    constexpr float crownRise=11.50f-PoleFootY;
    constexpr float hingeRise=CanopyHingeY-PoleFootY;
    constexpr float braceRise=12.66f-PoleFootY;
    const float foot=mount.engine.y;
    const bool bike=vehicle>=18;
    const bool broadShell=character==3||character==21;
    MastPlacement placement{mount.verticalUnit,0.f,0.f,mount.deployedRake,false};
    for(const auto& joint:joints)
        placement.verticalUnit=std::max(placement.verticalUnit,
            (joint.maximum.y+seatY+margin-foot)/crownRise);

    float desiredRear=0.f;
    for(const auto& joint:joints){
        const float lower=joint.minimum.y+seatY-margin;
        const float upper=joint.maximum.y+seatY+margin;
        if(upper<foot||lower>foot+braceRise*placement.verticalUnit)continue;
        const float low=std::clamp((lower-foot)/(placement.verticalUnit*braceRise),0.f,1.f);
        const float high=std::clamp((upper-foot)/(placement.verticalUnit*braceRise),0.f,1.f);
        const float tube=std::lerp(2.2f,.88f*mount.spanUnit,high)+margin;
        if(joint.minimum.x>tube||joint.maximum.x<-tube)continue;
        const float front=mount.spanUnit*(std::lerp(1.38f,-4.29f,low)-PoleFootZ)
                         -mount.deployedRake*low*braceRise/hingeRise;
        desiredRear=std::max(desiredRear,mount.engine.z+front-(joint.minimum.z+seatZ-margin));
    }
    // Keep the engine link short. Extra reach belongs in the inclined
    // mast, which rises between the legs on motorcycles.
    const bool longLegs=bike&&character==2&&desiredRear>85.f;
    const bool behindCanopy=vehicle==BabyBoosterVehicle;
    placement.lowerSocket=!bike&&!behindCanopy&&desiredRear>64.f;
    float shortLink=bike?32.f:36.f;
    if(placement.lowerSocket)shortLink=60.f;
    if(broadShell)shortLink=49.f;
    // The Baby Booster's short link leaves the seat below the canopy.
    // Seat the mast behind the roof edge before it rises.
    if(behindCanopy)shortLink=BabyBoosterRearLink;
    const float rakeAllowance=std::max(0.f,desiredRear-shortLink);
    if(bike&&!broadShell)shortLink+=std::clamp((desiredRear-75.f)*1.2f,0.f,24.f);
    if(longLegs)shortLink=56.f;
    placement.rearExtension=behindCanopy?BabyBoosterRearLink:std::min(desiredRear,shortLink);
    placement.rake+=std::clamp(rakeAllowance*(placement.lowerSocket?.75f:1.35f),0.f,78.f);
    // Waluigi's cannon kick crosses the short stem during the roll into
    // the split. A steeper fixed rake keeps the link above the exhaust.
    if(longLegs)placement.rake=std::max(placement.rake,mount.deployedRake+103.f);

    if(bike&&placement.rearExtension>.1f){
        const auto& wheel=VehicleRestData[vehicle].wheels[1];
        const float edge=mount.engine.z-placement.rearExtension;
        const float dz=std::clamp(wheel.position.z,edge,mount.engine.z)-wheel.position.z;
        const float radius=wheel.radius+3.f;
        // Pitch the short extension up over the rear tread. The foot is
        // the surveyed contact on the exhaust cover, above the local tire.
        const float top=wheel.position.y+std::sqrt(std::max(0.f,radius*radius-dz*dz));
        placement.rise=std::clamp(top+1.f-foot,0.f,14.f);
    }
    return placement;
}

}
