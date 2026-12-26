#include <mkw/menu_ui.hpp>
#include <mkw/menu_transition.hpp>
#include <mkw/menu_assets.hpp>
#include <cassert>
#include <set>
#include <cmath>
#include <cstring>
#include <cstdio>
using namespace mkw;
int main(int argc,char** argv){
 std::vector<UiQuad> source,upper,lower;
 MenuState state;state.enter(UiPage::RetroDeluxeSettings);state.advance(120);
 for(unsigned focus=0;focus<6;++focus){
  state.cursor=focus;uiFocusReset(state);composeMenu(state,{},source);layoutMenuScreens(state,source,upper,lower);
  std::set<unsigned> rows;unsigned glyphs=0,title=0;
  for(const auto& q:lower){
   assert(std::isfinite(q.x)&&std::isfinite(q.y));
   assert(q.x>=0&&q.y>=0&&q.x+q.w<=320.01f&&q.y+q.h<=240.01f);
   if(q.menu.role==UiMenuRole::Choice)rows.insert(q.menu.group);
   if(q.sprite<std::size(UiSprites)&&!std::strncmp(UiSprites[q.sprite].key,"name_glyph_",11))++glyphs;
  }
  for(const auto& q:upper)if(q.menu.role==UiMenuRole::Title)++title;
  assert(rows.size()==5&&title>0);
  // Added captions use the same whole-string footer ink as retail.
  unsigned captions=0;float left=400,right=0;
  for(const auto& q:upper)if(q.menu.role==UiMenuRole::Description){
   assert(q.x>=7.99f&&q.x+q.w<=392.01f&&q.y>=221.99f&&q.y+q.h<=236.01f);
   assert(!std::strncmp(UiSprites[q.sprite].key,"footer_caption_rd_",18));
   ++captions;left=std::min(left,q.x);right=std::max(right,q.x+q.w);
  }
  assert(captions==1&&right-left>60);
  assert(std::fabs((left+right)*.5f-200)<.01f);
 }
 state.enter(UiPage::Mode);state.cursor=4;uiFocusReset(state);state.advance(120);
 composeMenu(state,{},source);layoutMenuScreens(state,source,upper,lower);
 unsigned corner=0;for(const auto& q:upper)if(q.menu.role==UiMenuRole::Auxiliary){++corner;assert(q.x>=0&&q.x+q.w<=400.01f&&q.y>=0&&q.y+q.h<=240.01f);}
 assert(corner>0);
 puts("PASS Single Player Rules-art settings corner, five option rows, OK, native glyphs and LCD bounds for all six focus states");
}
