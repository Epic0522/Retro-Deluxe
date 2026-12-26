#pragma once
#include <algorithm>
namespace mkw {
inline constexpr unsigned RaceCourseCount=208;
inline constexpr unsigned BattleCourseCount=40;
inline constexpr unsigned RaceCupCount=52;
inline constexpr unsigned BattleCupCount=10;
inline constexpr unsigned CourseCount=443;
inline constexpr unsigned RaceVersionCount=CourseCount-BattleCourseCount;
inline constexpr unsigned raceCupSize(unsigned cup){
    const unsigned first=std::min(cup*4,RaceCourseCount);
    return std::min(4u,RaceCourseCount-first);
}
inline constexpr unsigned RaceCupOrder[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,51,40,41,42,43,44,45,46,47,48,49,50};
static_assert(sizeof(RaceCupOrder)/sizeof(RaceCupOrder[0])==RaceCupCount);
struct RaceCupPage {const char* game;unsigned first,count;};
inline constexpr RaceCupPage RaceCupPages[]={
{"SNES",0,5},
{"N64",5,4},
{"GBA",9,5},
{"GCN",14,4},
{"DS",18,4},
{"Wii",22,4},
{"3DS",26,4},
{"Wii U",30,7},
{"SW2",37,4},
{"Tour",41,7},
{"GP",48,4},
};
inline constexpr unsigned raceCupAt(unsigned page,unsigned row){
    return RaceCupOrder[RaceCupPages[page].first+row];
}
inline constexpr unsigned raceCupPage(unsigned cup){
    for(unsigned i=0;i<sizeof(RaceCupPages)/sizeof(RaceCupPages[0]);++i)
        for(unsigned row=0;row<RaceCupPages[i].count;++row)
            if(raceCupAt(i,row)==cup)return i;
    return 0;
}
}
