#include <mkw/menu_ui.hpp>
#include <mkw/menu_transition.hpp>
#include <mkw/menu_assets.hpp>
#include <cassert>
#include <set>
#include <cstring>
#include <cstdio>
using namespace mkw;
int main(){
 UiInput a{};a.accept=true;UiInput l{};l.left=true;UiInput r{};r.right=true;UiInput d{};d.down=true;
 std::vector<UiQuad> source,top,bottom;
 for(unsigned mode=0;mode<4;++mode)for(bool remembered:{false,true}){
  MenuState s;s.selection.minimapMode=mode;s.selection.minimapOverview=remembered;s.enter(UiPage::RetroDeluxeSettings);s.advance(120);
  assert(s.count()==6&&s.ruleOkRow()==5);assert(s.selection.minimapTouchEnabled()==(mode==2));assert(s.selection.minimapWholeView()==(mode==0||(mode==2&&remembered)));
  for(unsigned focus=0;focus<6;++focus){s.cursor=focus;uiFocusReset(s);composeMenu(s,{},source);layoutMenuScreens(s,source,top,bottom);
   std::set<unsigned> rows;for(const auto&q:bottom){assert(q.x>=0&&q.y>=0&&q.x+q.w<=320.01f&&q.y+q.h<=240.01f);if(q.menu.role==UiMenuRole::Choice)rows.insert(q.menu.group);}
   assert(rows.size()==5);unsigned help=0;for(const auto&q:top)if(q.menu.role==UiMenuRole::Description){assert(!std::strncmp(UiSprites[q.sprite].key,"footer_caption_rd_",18));assert(q.x>=7.99&&q.x+q.w<=392.01);++help;}assert(help==1);
  }
  s.cursor=4;s.input(r);assert(s.selection.minimapMode==(mode+1)%4);s.input(l);assert(s.selection.minimapMode==mode);
  s.input(a);assert(s.selection.minimapMode==(mode+1)%4&&s.page==UiPage::RetroDeluxeSettings);
  s.selection.variantMask=0;s.cursor=4;s.input(d);assert(s.cursor==0&&s.count()==5&&!s.unavailable);
  s.cursor=5;s.input(a);assert(s.page==UiPage::RetroDeluxeSettings&&!s.unavailable);
 }
 puts("PASS four minimap controls x two remembered views; five-row/six-focus LCD and footer bounds; forward/back/A selection and all-Off OK gate");
}
