#pragma once
#include <mkw/rd_constants.hpp>
namespace mkw {
// Retail cup order: Mushroom, Flower, Star, Special, Shell, Banana, Leaf,
// Lightning. Dad maps the first block to Wii and the retro block to GCN.
inline constexpr unsigned RetailCupToRd[]={22,23,24,25,14,15,16,17};
inline constexpr int retailCupForRd(unsigned cup){
 for(unsigned i=0;i<8;++i)if(RetailCupToRd[i]==cup)return int(i);
 return -1;
}
// A shared save class is independent of the race's physical engine class.
inline constexpr unsigned recordEngine(unsigned engine,bool mirror=false,bool cc200=false){
 return mirror||cc200||engine==3||engine==4?3:engine;
}
inline constexpr unsigned retailCupRecord(unsigned engine,unsigned cup){
 return engine*RaceCupCount+RetailCupToRd[cup];
}
}
