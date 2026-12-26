#pragma once
#include <array>
#include <mkw/math.hpp>

namespace mkw::rd_glider {
// Upper rear engine and cowl seats surveyed on all 36 Wii vehicle meshes.
// Kart seats are inset into the housing so the folded foot stays attached.
inline constexpr std::array<Vec3,36> EngineWingMounts{{
    {0.00000f, 20.63135f, -68.00000f}, // Standard Kart S
    {0.00000f, 27.61108f, -56.00000f}, // Standard Kart M
    {0.00000f, 53.18809f, -106.00000f}, // Standard Kart L
    {0.00000f, 42.00000f, -44.00000f}, // Baby Booster, rear wall of the seat shell
    {0.00000f, 18.72486f, -115.00000f}, // Classic Dragster
    {0.00000f, 74.75809f, -116.00000f}, // Offroader
    {0.00000f, 12.11563f, -87.00000f}, // Mini Beast
    {0.00000f, 40.79834f, -111.00000f}, // Wild Wing
    {0.00000f, 39.94823f, -140.00000f}, // Flame Flyer
    {0.00000f, 18.99743f, -55.00000f}, // Cheep Charger
    {0.00000f, 36.56805f, -58.00000f}, // Super Blooper
    {0.00000f, 40.66045f, -131.00000f}, // Piranha Prowler
    {0.00000f, 33.73179f, -85.50000f}, // Tiny Titan
    {0.00000f, 46.40202f, -97.00000f}, // Daytripper
    {0.00000f, 57.90443f, -113.00000f}, // Jetsetter
    {0.00000f, 22.85303f, -79.00000f}, // Blue Falcon
    {0.00000f, 41.08101f, -76.00000f}, // Sprinter
    {0.00000f, 27.11113f, -108.00000f}, // Honeycoupe
    {0.00000f, 28.67800f, -64.50000f}, // Standard Bike S
    {0.00000f, 29.22300f, -74.75000f}, // Standard Bike M
    {0.00000f, 31.11000f, -80.75000f}, // Standard Bike L
    {0.00000f, 24.14900f, -75.00000f}, // Bullet Bike
    {0.00000f, 25.78400f, -64.00000f}, // Mach Bike
    {0.00000f, 48.67600f, -84.00000f}, // Flame Runner
    {0.00000f, 31.56400f, -57.00000f}, // Bit Bike
    {0.00000f, 38.97400f, -84.00000f}, // Sugarscoot
    {0.00000f, 60.75200f, -120.00000f}, // Wario Bike
    {0.00000f, 31.82500f, -51.00000f}, // Quacker
    {0.00000f, 35.39400f, -59.00000f}, // Zip Zip
    {0.00000f, 42.47800f, -86.25000f}, // Shooting Star
    {0.00000f, 33.51500f, -56.00000f}, // Magikruiser
    {0.00000f, 14.96600f, -43.00000f}, // Sneakster
    {0.00000f, 44.15500f, -105.00000f}, // Spear
    {0.00000f, 53.99400f, -88.00000f}, // Jet Bubble
    {0.00000f, 26.90600f, -69.00000f}, // Dolphin Dasher
    {0.00000f, 36.84200f, -98.00000f}, // Phantom
}};
inline constexpr Vec3 EngineWingBowserFlameRunner={0.00000f, 49.87600f, -71.00000f};
inline constexpr Vec3 EngineWingBowserSpear={0.00000f, 43.27400f, -82.00000f};
}
