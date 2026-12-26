#include <mkw/menu_ui.hpp>
#include <mkw/menu_movie_assets.hpp>
#include <mkw/menu_assets.hpp>
#include <cstdio>
#include <cstring>
#include <set>
int main(){using namespace mkw;unsigned cases=0,maximum=0,modernMaximum=0;
 for(unsigned mode=0;mode<4;++mode)for(unsigned page=0;page<=unsigned(UiPage::CourseVariant);++page)for(unsigned course=0;course<204;course+=4){
  MenuState s;s.selection.mode=UiMode(mode);s.selection.course=course;s.selection.battleStage=course%40;s.selection.variantMask=7;s.licenseUnlocks[0].fill(~0u);s.enter(UiPage(page));s.advance(120);std::vector<UiQuad> q;composeMenu(s,{},q);std::set<unsigned> streams,modern;
  for(const auto& a:q)if(a.movie<std::size(UiMovieRegions)&&a.alpha>0&&a.w>0&&a.h>0){const auto index=UiMovieRegions[a.movie].stream;streams.insert(index);if(!std::strncmp(UiMovieStreams[index].path,"movies/rd_",10))modern.insert(index);}
  if(streams.size()>maximum||modern.size()>modernMaximum){maximum=std::max<unsigned>(maximum,streams.size());modernMaximum=std::max<unsigned>(modernMaximum,modern.size());printf("max=%u rd=%u page=%u mode=%u course=%u:",maximum,modernMaximum,page,mode,course);for(auto i:streams)printf(" %s",UiMovieStreams[i].path);puts("");}++cases;
 }
 printf("PASS actual composeMenu %u steady-page states; max total streams=%u max RD preview streams=%u; transitions/prefetch require separate scheduling\n",cases,maximum,modernMaximum);
}
