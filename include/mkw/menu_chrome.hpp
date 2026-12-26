#pragma once
#include <mkw/menu_transition.hpp>
#include <mkw/menu_animations.hpp>
#include <algorithm>
#include <span>

namespace mkw {
inline int menuChromeSide(UiMenuRole role){
 switch(role){
  case UiMenuRole::Header:case UiMenuRole::Title:return -1;
  case UiMenuRole::Footer:case UiMenuRole::Description:case UiMenuRole::Back:return 1;
  default:return 0;
 }
}

inline bool graphicsShortcut(const UiMenuLayout& control){
 return control.page==UiPage::License&&control.role==UiMenuRole::Auxiliary&&control.group==4;
}

inline int settingsShortcutChromeSide(const UiMenuLayout& control,bool lower){
 if(lower)return graphicsShortcut(control)?1:0;
 if(control.role!=UiMenuRole::Auxiliary||control.group!=0)return 0;
 switch(control.page){
  case UiPage::License:case UiPage::MainMenu:case UiPage::Mode:return -1;
  default:return 0;
 }
}

inline bool menuUsesStandardChrome(UiPage page,bool lower){
 switch(page){
  case UiPage::Title:return lower;
  case UiPage::Pause:case UiPage::QuitConfirm:return !lower;
  case UiPage::Strap:case UiPage::Intro:case UiPage::Race:case UiPage::Results:
  case UiPage::Confirm:case UiPage::DriftHelp:return false;
  default:return true;
 }
}

// Position the white bands after LCD reflow, so both screens move in LCD
// pixels. Chrome inherited by a dialog stays attached to the underlying page.
inline float roamItemGridOpacity(const UiTransitionView& view){
 if(!view.active)return 1.f;
 const float elapsed=view.elapsed-(view.entering?0.f:view.exitHold);
 const float time=std::clamp(elapsed/UiPageMotionFrames,0.f,1.f);
 const float ease=time*time*(3.f-2.f*time);
 return view.entering?ease:1.f-ease;
}

inline void slideMenuChrome(const MenuState& page,const UiTransitionView& view,std::span<UiQuad> quads){
 if(view.preload||quads.empty())return;
 // A black section boundary removes both bands. Direct page changes
 // keep chrome seated when both pages use the same bands on this LCD.
 const bool onLowerLCD=quads.front().bottom;
 if(view.active&&!view.section&&view.from!=view.to&&
    menuUsesStandardChrome(view.from,onLowerLCD)&&menuUsesStandardChrome(view.to,onLowerLCD))return;
 constexpr float frames=10.f;
 const float elapsed=view.active?view.elapsed-(view.entering?0.f:view.exitHold):float(page.age);
 const float time=std::clamp(elapsed/frames,0.f,1.f);
 const float ease=time*time*(3.f-2.f*time);
 const float hidden=view.active&&!view.entering?ease:1.f-ease;
 if(hidden<=0)return;
 // Race confirmation has its own upper bands, while the lower LCD
 // still shows the inherited Course / Cup / Battle Stage bands.
 const bool closingConfirm=view.active&&view.section&&!view.entering&&page.page==UiPage::Confirm;
 const auto leavesWithPage=[&](const UiQuad& q){
  return q.menu.page==page.page||(closingConfirm&&menuUsesStandardChrome(q.menu.page,onLowerLCD));
 };
 float upper=0,lower=0;
 for(const auto& q:quads){
  if(!leavesWithPage(q))continue;
  const auto side=menuChromeSide(q.menu.role);
  if(side<0)upper=std::max(upper,q.y+q.h+1.f);
  if(side>0)lower=std::max(lower,241.f-q.y);
  if(side&&q.affine)for(const auto& p:q.positions){
   if(side<0)upper=std::max(upper,p[1]+1.f);
   else lower=std::max(lower,241.f-p[1]);
  }
 }
 for(auto& q:quads){
  if(!leavesWithPage(q))continue;
  // Settings shortcuts follow their adjacent band while native X travel is idle.
  int side=menuChromeSide(q.menu.role);
  if(!side&&q.screenSlide==0)side=settingsShortcutChromeSide(q.menu,onLowerLCD);
  if(!side)continue;
  const float delta=(side<0?-upper:lower)*hidden;
  q.y+=delta;
  if(q.affine)for(auto& p:q.positions)p[1]+=delta;
 }
}
}
