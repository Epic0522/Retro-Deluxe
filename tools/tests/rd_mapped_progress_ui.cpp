#include <mkw/menu_ui.hpp>
#include <mkw/menu_assets.hpp>
#include <mkw/menu_unlock_texts.hpp>
#include <mkw/menu_text_styles.hpp>
#include <mkw/rd_unlock_text.hpp>
#include <mkw/rd_save_mapping.hpp>
#include <mkw/license_save.hpp>
#include <cassert>
#include <cstring>
#include <cmath>
#include <cstdio>
using namespace mkw;
bool textQuad(const std::vector<UiQuad>& quads,const char* text,unsigned style){
 for(const auto& q:quads)if(q.sprite<std::size(UiSprites)){
  const auto& s=UiSprites[q.sprite];
  // Retail animated font materials remap a complete white caption at draw
  // time; their animated colors need not equal the static style constants.
  const bool correctStyle=s.style==style||(s.style==0&&q.fontRemap);
  if(!std::strcmp(s.text,text)&&correctStyle){
   assert(q.w>0&&q.h>0&&std::isfinite(q.x)&&std::isfinite(q.y));
   assert(q.x>=-1&&q.y>=-1&&q.x+q.w<=(q.bottom?321:401)&&q.y+q.h<=241);
   return true;
  }
 }
 return false;
}
bool nativeGlyphRun(const std::vector<UiQuad>& quads,const char* text,UiMenuRole role){
 std::string out;
 for(const auto& q:quads)if(q.menu.role==role&&q.sprite<std::size(UiSprites)&&!std::strncmp(UiSprites[q.sprite].key,"name_glyph_",11))out+=UiSprites[q.sprite].text;
 return out==text;
}
int main(int argc,char** argv){
 unsigned rendered=0;
 for(const auto& row:RdUnlockTexts)for(bool extra:{false,true}){
  const UiUnlockText* native=nullptr;for(const auto& n:UiUnlockTexts)if(n.condition==row.condition&&n.bit==row.bit)native=&n;
  assert(native);
  MenuState s;s.selection.replaceMirrorWith200cc=extra;s.enter(UiPage::Unlock);s.unlockCondition=row.condition;s.unlockBit=row.bit;s.advance(120);
  std::vector<UiQuad> q,top,bottom;composeMenu(s,{},q);layoutMenuScreens(s,q,top,bottom);
  const char* title=extra?row.title200:row.title;const char* body=extra?row.body200:row.body;
  const bool titleDrawn=textQuad(top,title,3)||(!std::strcmp(title,native->title)&&nativeGlyphRun(top,title,UiMenuRole::Title));
  if(!titleDrawn){
   std::fprintf(stderr,"Missing title condition=%u bit=%u extra=%d expected=%s source=%zu top=%zu bottom=%zu\n",row.condition,row.bit,extra,extra?row.title200:row.title,q.size(),top.size(),bottom.size());
   for(const auto& a:top)std::fprintf(stderr,"top key=%s style=%u text=%s\n",UiSprites[a.sprite].key,UiSprites[a.sprite].style,UiSprites[a.sprite].text);
   assert(false);
  }
  assert(textQuad(bottom,body,4)||(!std::strcmp(body,native->body)&&nativeGlyphRun(bottom,body,UiMenuRole::Dialog)));
  if(!std::strcmp(native->kind,"Course")&&native->retailId>=0){
   char key[40];if(native->retailId==8)std::snprintf(key,sizeof key,extra?"class_200":"cup_mirror");
   else std::snprintf(key,sizeof key,"rd_cup_icon_%u",RetailCupToRd[native->retailId]);
   bool found=false;for(const auto& a:top)if(!std::strcmp(UiSprites[a.sprite].key,key))found=true;assert(found);
  }
  ++rendered;
 }
 assert(argc==2);LicenseSave save;assert(loadLicenseSave(argv[1],0,save)==LicenseLoad::Loaded);
 // Extra courses keep their category behavior. Retail cup gates use their
 // mapped cup and CC; TT/VS can use an unlock earned in any native class.
 for(unsigned cc=0;cc<4;++cc){
  MenuState gate;gate.selection.engineClass=UiEngineClass(cc);
  assert(gate.cupUnlocked(0));
  for(unsigned native:{2u,3u,6u,7u}){
   const unsigned cup=RetailCupToRd[native];
   assert(!gate.cupUnlocked(cup));
   const unsigned bit=14+(native==2?0:native==3?4:native==6?8:12)+cc;
   gate.licenseUnlocks[0][bit/32]|=1u<<(bit%32);assert(gate.cupUnlocked(cup));
   gate.selection.mode=UiMode::TimeTrials;gate.selection.engineClass=UiEngineClass((cc+1)%4);assert(gate.cupUnlocked(cup));
   gate.selection.mode=UiMode::GrandPrix;gate.selection.engineClass=UiEngineClass(cc);
  }
 }
 for(bool extra:{false,true}){
  MenuState s;s.licenseOccupied[0]=true;s.licenseUnlocks[0]=save.unlockFlags;s.selection.replaceMirrorWith200cc=extra;
  for(unsigned cc=0;cc<4;++cc)for(unsigned cup:RetailCupToRd){
   const unsigned record=cc*RaceCupCount+cup;
   s.licenseCups[0][record]=save.cups[record];
  }
  s.enter(UiPage::LicenseSettings);s.advance(120);
  for(unsigned firstColumn:{14u,22u}){ // GCN and Wii each follow complete, fixed-size columns.
   s.licenseScrollTicks=firstColumn*17*8;
   std::vector<UiQuad> q;composeMenu(s,{},q);unsigned trophies=0;
   for(const auto& a:q)if(a.sprite<std::size(UiSprites)&&!std::strncmp(UiSprites[a.sprite].key,"license_trophy_",15))++trophies;
   assert(trophies==16);
  }
 }
 printf("PASS %u actual unlock caption/icon draws, full mapped strings and bounds, retail glyph runs retained; mapped native gates and imported 32 trophies in Mirror/200cc\n",rendered);
}
