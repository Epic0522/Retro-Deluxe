#pragma once
#include <cstdint>

namespace mkw {
struct UiTitleLogoMotion {
 static constexpr unsigned HoldTicks=300,LetterTicks=6,LetterCount=11;
 static constexpr unsigned CycleTicks=HoldTicks+LetterCount*LetterTicks;
 unsigned elapsed=0,current=1,target=1,nextAlternative=0;
 std::uint32_t random=0;

 void chooseTarget(){
  if(current==1){target=nextAlternative;nextAlternative=2-nextAlternative;}
  else target=1;
 }
 void reset(std::uint32_t seed){
  elapsed=0;current=1;random=seed|1u;
  random^=random<<13;random^=random>>17;random^=random<<5;
  nextAlternative=(random&1u)?0u:2u;chooseTarget();
 }
 void advance(unsigned ticks){
  // Whole-cycle consumption agrees with one-tick updates after a delay.
  // Composition only reads this state, including preload and stereo draws.
  while(ticks){
   const unsigned remaining=CycleTicks-elapsed;
   const unsigned step=ticks<remaining?ticks:remaining;
   elapsed+=step;ticks-=step;
   if(elapsed==CycleTicks){current=target;elapsed=0;chooseTarget();}
  }
 }
 unsigned letterState(unsigned letter)const{
  return elapsed>=HoldTicks+letter*LetterTicks?target:current;
 }
};
}
