// Host cooker input: the settled wordmark and shadow quads from the live menu.
#include <mkw/course_choice_layout.hpp>
#include <mkw/menu_assets.hpp>
#include <mkw/menu_ui.hpp>
#include <cassert>
#include <cstdio>

int main() {
    using namespace mkw;
    std::vector<UiQuad> quads, upper, lower;
    for (unsigned cup=0;cup<RaceCupCount+BattleCupCount;++cup) {
        const bool battle=cup>=RaceCupCount;
        const unsigned local=battle?cup-RaceCupCount:cup;
        for (unsigned variant=0;variant<12;++variant) {
            MenuState state;
            state.selection.mode=battle?UiMode::Battle:UiMode::TimeTrials;
            state.selection.course=local*4;
            state.selection.battleStage=local*4;
            state.selection.gameCubePrefix=variant%3;
            state.selection.switchPrefixNS=variant/3%2!=0;
            state.selection.arcadePrefixARC=variant>=6;
            state.enter(battle?UiPage::BattleStage:UiPage::Course);
            const unsigned visible=state.visibleChoiceCount();
            for (unsigned selected=0;selected<state.count();++selected) {
                if(!state.choiceVisible(selected))continue;
                auto menu=state;
                menu.cursor=selected;
                menu.advance(120);
                quads.clear();upper.clear();lower.clear();
                composeMenu(menu,{},quads);
                layoutMenuScreens(menu,quads,upper,lower);
                for (const auto& q:lower) {
                    const unsigned row=q.menu.group;
                    if(q.menu.page!=menu.page||q.menu.role!=UiMenuRole::Choice||
                       q.additive||q.sprite>=std::size(UiSprites)||!UiSprites[q.sprite].text[0])continue;
                    const bool active=selected==row;
                    if(!active&&selected!=(row==0?1u:0u))continue;
                    assert(!q.affine&&q.fontRemap&&q.screenSlide==0);
                    const auto& texture=UiSprites[q.sprite];
                    const auto rect=courseChoicePlacement(visible,menu.visibleChoiceIndex(row));
                    std::printf("%u %u %u %u %s %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g %u %u %u %u %u %u %u\n",
                        cup,variant,row,unsigned(active),texture.path,q.x-rect.x,q.y-rect.y,q.w,q.h,
                        q.u0*texture.u,q.v0*texture.v,q.u1*texture.u,q.v1*texture.v,q.alpha,
                        q.tint,q.fontColor0,q.fontColor1,q.corners[0],q.corners[1],q.corners[2],q.corners[3]);
                }
            }
        }
    }
}
