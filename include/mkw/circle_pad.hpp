#pragma once
#include <algorithm>
#include <cmath>
namespace mkw {
// libctru Circle Pad uses a calibrated signed range of approximately +/-156.
// Rearward shell throws require at least 80% downward travel: ceil(156*.8).
inline constexpr bool circlePadThrowBack(int y){return y<=-125;}
static_assert(!circlePadThrowBack(-124)&&circlePadThrowBack(-125));

// Decide before quantizing to the Wii's seven steering steps.
constexpr int airTrickSide(int horizontal){
    constexpr int minimum = (156 * 70 + 99) / 100;
    return horizontal <= -minimum ? -1 : horizontal >= minimum ? 1 : 0;
}
static_assert(airTrickSide(-110)==-1 && !airTrickSide(-109));
static_assert(airTrickSide(110)==1 && !airTrickSide(109));

inline int airTrickPitch(int x,int y){
    return std::abs(y)>std::abs(x)?airTrickSide(y):0;
}
// Sample R on simulation ticks, including ticks on the ground and the wall.
// Holding it across takeoff must not turn the launch into a second press.
struct WorldTrickInput {
    bool heldR=false;
    template<class Trick>
    Trick step(bool r,bool airborne,int horizontal,int vertical,Trick trick){
        const bool press=r&&!heldR;
        heldR=r;
        if(!airborne)return trick;
        if(press&&trick==Trick::None)trick=Trick::Up;
        if(trick==Trick::None)return trick;
        const int pitch=airTrickPitch(horizontal,vertical);
        if(pitch)return pitch>0?Trick::Up:Trick::Down;
        const int side=airTrickSide(horizontal);
        return side<0?Trick::Left:side>0?Trick::Right:trick;
    }
};
inline int circlePadSteering(int x){
 constexpr int DeadZone=16;
 return std::abs(x)<=DeadZone?0:std::clamp(int(std::lround(x*7.f/156.f)),-7,7);
}
}
