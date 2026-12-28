#pragma once
#include <mkw/menu_ui.hpp>
#include <mkw/menu_index.hpp>
#include <mkw/menu_movie_assets.hpp>
#include <mkw/menu_movie_chapters.hpp>
#include <algorithm>
#include <cstdio>
#include <cmath>
namespace mkw {
inline bool uiCupTurnNeighbour(const MenuState& state,bool left,MenuState& next){
 if((state.page!=UiPage::Cup&&state.page!=UiPage::BattleCup)||state.cupPages()<=1)return false;
 next=state;
 const unsigned row=state.cursor/4*4;
 next.cursor=left?row:std::min(row+3,state.count()-1);
 next.cupTurn.elapsed=MenuState::CupTurnFrames;
 UiInput turn{};turn.left=left;turn.right=!left;
 next.input(turn);
 next.cupTurn.elapsed=MenuState::CupTurnFrames;
 return next.cupPage!=state.cupPage;
}

inline unsigned uiRaceCoursePreview(unsigned base){
 if(base>=RaceCourseCount||RaceCoursePreviewIndices[base]<0)return ~0u;
 return unsigned(RaceCoursePreviewIndices[base]);
}
inline unsigned uiVariantCoursePreview(unsigned content){
 if(content>=CourseCount)return ~0u;
 switch(Courses[content].assetIndex){
 case 501:return 218;
 case 502:return 219;
 case 503:return 220;
 case 504:return 221;
 case 510:return 214;
 case 158:return 215;
 default:return ~0u;
 }
}
inline int uiScopedCupPreviewRow(const MenuState& state){
 if(state.page!=UiPage::Cup&&state.page!=UiPage::BattleCup)return -1;
 const bool battle=state.page==UiPage::BattleCup;
 const unsigned cup=state.cupChoice(state.cursor);
 const unsigned first=(battle?RaceCourseCount:0)+cup*4;
 const bool full=battle||std::find(FullCupPreviews.begin(),FullCupPreviews.end(),cup)!=FullCupPreviews.end();
 unsigned rows[4]{},count=0;
 for(unsigned i=0;i<4;++i)if(state.baseInScope(first+i)&&(battle||(uiRaceCoursePreview(first+i)!=~0u&&eligibleVariantCount(first+i,state.courseSelectionMask()))))rows[count++]=i;
 return count&&(!full||count<4)?int(rows[(state.age/480u)%count]):-1;
}
inline unsigned uiCupPreviewRegion(const MenuState& state){
#ifdef MKW_SLOT_BUILD
 return unsigned(std::size(UiMovieRegions));
#endif
 if(state.page!=UiPage::Cup&&state.page!=UiPage::BattleCup)return unsigned(std::size(UiMovieRegions));
 const bool battle=state.page==UiPage::BattleCup;
 const int row=uiScopedCupPreviewRow(state);
 char key[64];
 if(row>=0)std::snprintf(key,sizeof key,battle?"rd_battle_preview_%u":"rd_course_preview_%u",battle?state.cupChoice(state.cursor)*4+unsigned(row):uiRaceCoursePreview(state.cupChoice(state.cursor)*4+unsigned(row)));
 else std::snprintf(key,sizeof key,battle?"rd_battle_cup_movie_%u":"rd_cup_movie_%u",state.cupChoice(state.cursor));
 return uiFindMovieRegion(key);
}
inline int uiCupPreviewChapter(UiPage page,unsigned frame){
 if(page==UiPage::BattleCup)return frame<480?int(frame/120):-1;
 return page==UiPage::Cup&&frame<std::size(CupMovieChapters)&&CupMovieChapters[frame]<4?int(CupMovieChapters[frame]):-1;
}
// Chapter tables refer to the original59.94Hz atlas timeline. Use the
// actual open file's FPS so both preserved originals and half-rate delivery
// retain their wall-clock chapter changes.
inline unsigned uiCupPreviewSourceFrame(unsigned frame,float fps){
 return fps>0?unsigned(std::lround(double(frame)*59.94/double(fps))):0;
}
}
