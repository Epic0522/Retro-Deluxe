#pragma once
#include <mkw/course_catalog.hpp>
#include <cstring>
namespace mkw {
// Native AwardCupModel accepts eight GP model IDs, not the RD cup catalog ID.
// Reuse the matching original trophy by cup name. Custom motifs without a
// native 3D trophy use the Mushroom model; saved progress keeps its RD ID.
inline unsigned rdAwardTrophyCup(unsigned cup){
 if(cup>=RaceCupCount)return 0;
 constexpr const char* names[]={" Mushroom Cup"," Flower Cup"," Star Cup"," Special Cup",
  " Shell Cup"," Banana Cup"," Leaf Cup"," Lightning Cup"};
 const char* name=Courses[cup*4].cup;
 for(unsigned i=0;i<std::size(names);++i)if(std::strstr(name,names[i]))return i;
 return 0;
}
}
