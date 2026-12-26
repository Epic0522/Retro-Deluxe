#pragma once
#include <mkw/math.hpp>

namespace mkw {
inline constexpr float WaterPropellerShaftExtension=5.f;
// Original model-to-chassis scale on the medium Standard Kart.
inline constexpr float StandardWaterPropellerUnit=5.38507652f;

struct WaterPropellerMount {
    Vec3 point{};
    float unit=0;
    bool extendedShaft=false;
    float pitch=0.f;

    static WaterPropellerMount forVehicle(unsigned vehicle,float rearBound){
        // Seats measured against the source body's rear meshes, wheels and
        // suspension. Only the spindle length and position vary by chassis.
        struct Seat {Vec3 point;bool extendedShaft;float pitch=0.f;};
        constexpr Seat placements[]={
            {{0.000000f,0.843086f,-90.345985f},false}, // Standard Kart S
            {{0.000000f,-4.168660f,-72.079727f},false}, // Standard Kart M
            {{0.000000f,14.158181f,-123.479660f},false}, // Standard Kart L
            {{0.000000f,36.333191f,-51.983395f},false}, // Baby Booster
            {{0.000000f,-14.622007f,-137.344376f},false}, // Classic Dragster
            {{0.000000f,30.931065f,-137.544708f},true}, // Offroader
            {{0.000000f,-9.853980f,-115.964317f},true}, // Mini Beast
            {{0.000000f,9.141311f,-131.545288f},false}, // Wild Wing
            {{0.000000f,-10.555950f,-154.671738f},false}, // Flame Flyer
            {{0.000000f,-2.342630f,-82.007736f},false}, // Cheep Charger
            {{0.000000f,-7.330292f,-80.584854f},true}, // Super Blooper
            {{0.000000f,-3.607658f,-167.748901f},true}, // Piranha Prowler
            {{0.000000f,0.853406f,-95.098702f},true}, // Tiny Titan
            {{0.000000f,-8.307612f,-107.669617f},true}, // Daytripper
            {{0.000000f,17.204519f,-132.447296f},false}, // Jetsetter
            {{0.000000f,-5.726167f,-83.850876f},false}, // Blue Falcon
            {{0.000000f,6.510525f,-105.254204f},false}, // Sprinter
            {{0.000000f,-2.063888f,-147.880203f},false}, // Honeycoupe
            {{0.00000000f,29.68749809f,-72.84395599f},false,0.10471976f}, // Standard Bike S
            {{0.000000f,27.004095f,-77.758972f},false}, // Standard Bike M
            {{0.000000f,29.367600f,-85.669571f},false}, // Standard Bike L
            {{0.000000f,16.198074f,-117.773094f},false}, // Bullet Bike
            {{0.000000f,30.254707f,-82.940819f},true}, // Mach Bike
            {{0.000000f,55.539600f,-93.934654f},true}, // Flame Runner
            {{0.000000f,13.773252f,-76.246338f},false}, // Bit Bike
            {{0.000000f,21.073362f,-116.383209f},false}, // Sugarscoot
            {{0.000000f,60.768959f,-135.753006f},false}, // Wario Bike
            {{0.000000f,35.779415f,-58.736229f},false}, // Quacker
            {{0.000000f,26.687574f,-87.547913f},false}, // Zip Zip
            {{0.000000f,47.460941f,-110.806282f},false}, // Shooting Star
            {{0.000000f,33.630405f,-142.421860f},true}, // Magikruiser
            {{0.000000f,14.312239f,-127.126839f},false}, // Sneakster
            {{0.000000f,31.558966f,-127.284851f},false}, // Spear
            {{0.000000f,16.330000f,-117.729668f},false}, // Jet Bubble
            {{0.000000f,36.932453f,-83.362076f},true}, // Dolphin Dasher
            {{0.000000f,28.834114f,-125.423561f},false}, // Phantom
        };
        if(vehicle>=sizeof(placements)/sizeof(placements[0]))return {};
        // The taller Bowser and Dry Bowser cowling and the Standard Bike S
        // use a slight upward spindle angle to clear the rear tire.
        constexpr Seat bowserSpear={{0.00000000f,43.58348083f,-118.63420105f},true,0.06981317f};
        const auto& seat=vehicle==32&&rearBound> -121.f?bowserSpear:placements[vehicle];
        // Classic Dragster retains the approved smaller propeller.
        constexpr float classicDragsterUnit=4.51918125f;
        const float unit=vehicle==4?classicDragsterUnit:StandardWaterPropellerUnit;
        return {seat.point,unit,seat.extendedShaft,seat.pitch};
    }
};
}
