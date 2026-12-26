#include <mkw/menu_ui.hpp>
#include <mkw/menu_assets.hpp>
#include <mkw/rd_save_mapping.hpp>
#include <mkw/cup_record_icons.hpp>
#include <mkw/license_save.hpp>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
using namespace mkw;
bool glyph(const UiQuad& q,unsigned n){if(q.sprite>=std::size(UiSprites)||std::strcmp(UiSprites[q.sprite].key,"cup_record_rank_atlas"))return false;const auto& r=CupRecordIconRects[n];return std::abs(q.u0-float(r[0])/CupRecordAtlasWidth)<1e-6f&&std::abs(q.v0-float(r[1])/CupRecordAtlasHeight)<1e-6f&&std::abs(q.u1-float(r[0]+r[2])/CupRecordAtlasWidth)<1e-6f&&std::abs(q.v1-float(r[1]+r[3])/CupRecordAtlasHeight)<1e-6f;}
int main(int argc,char** argv){assert(argc==2);std::array<LicenseSave,4> saves;assert(loadLicenseSaves(argv[1],saves)==LicenseLoad::Loaded);unsigned cases=0;
 for(unsigned slot=0;slot<4;++slot)if(saves[slot].occupied)for(bool extra:{false,true})for(unsigned cc=0;cc<4;++cc)for(unsigned cup=0;cup<RaceCupCount;++cup){
  MenuState s;s.selection.license=slot;s.selection.mode=UiMode::GrandPrix;s.selection.engineClass=UiEngineClass(cc);s.selection.course=cup*4;s.selection.replaceMirrorWith200cc=extra;s.licenseOccupied[slot]=true;s.licenseUnlocks[slot]=saves[slot].unlockFlags;s.licenseCups[slot]=saves[slot].cups;
  // A distinct non-full result in each selected cup proves lookup uses this
  // actual RD cup and selected class, including Wii22..25 and GCN14..17.
  const unsigned trophy=1+cup%3,grade=1+cup%8;s.licenseCups[slot][cc*RaceCupCount+cup]=trophy|(grade<<8);
  s.enter(UiPage::Cup);s.advance(120);std::vector<UiQuad> source,top,bottom;composeMenu(s,{},source);layoutMenuScreens(s,source,top,bottom);
  unsigned trophies=0,grades=0,record=0;
  for(const auto& q:top)if(q.menu.role==UiMenuRole::CupRecord){++record;trophies+=glyph(q,trophy-1);grades+=glyph(q,grade<=3?5:grade+2);assert(q.x>=0&&q.y>=0&&q.x+q.w<=401&&q.y+q.h<=241);}
  assert(record&&trophies==1&&grades==(grade<=3?4-grade:1));++cases;
 }
 // The card shows a moving window of trophies without baked cup icons.
 for(unsigned slot=0;slot<4;++slot)if(saves[slot].occupied){MenuState s;s.selection.license=slot;s.licenseOccupied[slot]=true;s.licenseUnlocks[slot]=saves[slot].unlockFlags;s.licenseCups[slot]=saves[slot].cups;s.enter(UiPage::LicenseSettings);s.advance(120);unsigned icons=0,trophies=0;
  for(const auto& q:composeMenu(s,{}))if(q.sprite<std::size(UiSprites)){const auto* key=UiSprites[q.sprite].key;icons+=!std::strncmp(key,"license_icon_",13);trophies+=!std::strcmp(key,"license_trophy_1");assert(std::strncmp(key,"rd_cup_icon_",12));}
  assert(icons==0&&trophies>0&&trophies<=36);
 }
 // No prize is fabricated for a missing record or copied from another license.
 MenuState empty;empty.licenseUnlocks[0].fill(~0u);empty.selection.course=22*4;empty.enter(UiPage::Cup);empty.advance(120);unsigned artwork=0;for(const auto& q:composeMenu(empty,{}))if(q.menu.role==UiMenuRole::CupRecord&&q.sprite<std::size(UiSprites)&&!std::strcmp(UiSprites[q.sprite].key,"cup_record_rank_atlas"))++artwork;assert(artwork==0);
 printf("PASS %u actual51-cup x4class xMirror/200 xoccupied-license footer draws: distinct trophies/all8 grades and screen bounds; scrolling card window; missing records remain empty\n",cases);
}
