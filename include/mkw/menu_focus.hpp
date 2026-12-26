#pragma once
#include <array>
#include <cstdint>

namespace mkw {
class MenuState;
struct UiAnimationClip;
enum class UiFocusPhase : std::uint8_t {Free,FreeToSelect,Select,SelectToFree};
inline constexpr unsigned UiFocusButtonCount=51,UiFocusMainParentBase=UiFocusButtonCount,UiFocusControlCount=UiFocusMainParentBase+4;
// RD radio children have independent native focus clocks after the eight page controls.
inline constexpr unsigned UiRdOptionFirst[]={8,10,12,14,16,20};
inline constexpr unsigned UiPlatformPrefixFirst=8;
inline constexpr unsigned UiFeatureOptionFirst=13;
struct UiFocusControl {
 const UiAnimationClip* clip=nullptr;
 UiFocusPhase phase=UiFocusPhase::Free;
 float frame=0;
 const UiAnimationClip* selectInClip=nullptr;
 float selectInFrame=0;
};
struct UiFocusState {
 std::array<UiFocusControl,UiFocusControlCount> controls{};
 unsigned page=~0u,cursor=~0u;
 // Main-menu heading feedback, independent of selection and page exit.
 unsigned mainConfirmSlot=~0u;
 float mainConfirmFrame=0;
};
struct UiFocusView {
 const char* control="";
 const UiAnimationClip* clip=nullptr;
 UiFocusPhase phase=UiFocusPhase::Free;
 float frame=0;
 bool selected=false;
 const UiAnimationClip* selectInClip=nullptr;
 float selectInFrame=0;
 float value(const char* element,const char* kind,unsigned target,float fallback,unsigned index=0)const;
 bool changing()const{return phase==UiFocusPhase::FreeToSelect||phase==UiFocusPhase::SelectToFree;}
};
// MainMenu's independent parent frame controls
// use UiFocusMainParentBase+tile (Single,Multi,WFC,Channel).
UiFocusView uiFocusAnimation(const MenuState&,unsigned slot);
const char* uiFocusControlName(const MenuState&,unsigned slot);
void uiFocusReset(MenuState&);
void uiFocusMovieChapter(MenuState&,int chapter);
void uiFocusSelect(MenuState&,unsigned previousCursor);
void uiFocusAdvance(MenuState&,unsigned ticks);
void uiFocusMainConfirm(MenuState&,unsigned slot);
}
