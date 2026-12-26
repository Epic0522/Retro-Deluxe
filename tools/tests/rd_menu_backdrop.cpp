#include <mkw/menu_assets.hpp>
#include <mkw/menu_model_motion.hpp>
#include <mkw/menu_movie_assets.hpp>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace mkw;

int main() {
    const std::pair<UiPage, UiPage> steps[] = {
        {UiPage::Course, UiPage::CourseVariant},
        {UiPage::CourseVariant, UiPage::Ghost},
        {UiPage::Course, UiPage::Ghost},
        {UiPage::Ghost, UiPage::CourseVariant},
        {UiPage::CourseVariant, UiPage::Course},
        {UiPage::Ghost, UiPage::Course},
    };
    for (auto [from, to] : steps) {
        MenuState before, after;
        before.selection.mode = after.selection.mode = UiMode::TimeTrials;
        before.selection.course = after.selection.course = 104;
        before.enter(from);
        after.enter(to);
        before.advance(120);
        MenuTransition transition;
        const bool back = from == UiPage::Ghost || to == UiPage::Course;
        assert(transition.begin(before, after, back));
        bool incomingMoved = false, outgoingMoved = false;
        for (unsigned tick = 0; transition.active() && tick < 240; ++tick) {
            const auto& visible = transition.visual(after);
            const auto motion = transition.view();
            const float displacement = std::abs(uiBackdropModelPlacement(1, motion).x - 200);
            if (uiTimeTrialRecordBackdrop(visible) && displacement > 1 && displacement < 639) {
                if (motion.entering) incomingMoved = true;
                else outgoingMoved = true;
            }
            std::vector<UiQuad> quads;
            composeMenu(visible, {}, quads, motion);
            if (visible.page == UiPage::CourseVariant) {
                for (const auto& quad : quads) assert(quad.movie >= std::size(UiMovieRegions));
            }
            if (visible.page == UiPage::Ghost) {
                const auto still = composeMenu(visible, {});
                std::vector<UiQuad> stillRecords, movingRecords;
                for (const auto& quad : still) {
                    if (quad.menu.role == UiMenuRole::TimeTrialRecord) stillRecords.push_back(quad);
                }
                for (const auto& quad : quads) {
                    if (quad.menu.role == UiMenuRole::TimeTrialRecord) movingRecords.push_back(quad);
                }
                assert(!stillRecords.empty() && stillRecords.size() == movingRecords.size());
                for (unsigned i = 0; i < stillRecords.size(); ++i) {
                    assert(stillRecords[i].sprite == movingRecords[i].sprite);
                    assert(std::abs(movingRecords[i].x - stillRecords[i].x - uiTimeTrialRecordSlide(motion)) < .01f);
                }
            }
            transition.advance(after, 1);
        }
        assert(!transition.active());
        const bool sharedBackdrop = from != UiPage::Course && to != UiPage::Course;
        if (sharedBackdrop) assert(!incomingMoved && !outgoingMoved);
        else {
            if (to != UiPage::Course) assert(incomingMoved);
            if (from != UiPage::Course) assert(outgoingMoved);
        }
    }
    // Internal record pages, including confirmation, share the stopwatch.
    const UiPage recordPages[] = {UiPage::CourseVariant, UiPage::Ghost, UiPage::Confirm};
    for (auto from : recordPages) for (auto to : recordPages) {
        for (bool entering : {false, true}) for (unsigned tick = 0; tick < 50; ++tick) {
            UiTransitionView motion;
            motion.active = true;
            motion.entering = entering;
            motion.from = from;
            motion.to = to;
            motion.elapsed = float(tick);
            motion.maxDelay = 8;
            assert(uiBackdropModelPlacement(1, motion).x == 200.f);
        }
    }
    // Settings owns no decorative model. Mode's visible phase animates it.
    for (unsigned model = 0; model < 4; ++model) for (bool back : {false, true}) {
        MenuState before, after;
        before.enter(back ? UiPage::RetroDeluxeSettings : UiPage::Mode);
        after.enter(back ? UiPage::Mode : UiPage::RetroDeluxeSettings);
        before.cursor = after.cursor = 4;
        before.auxiliaryReturnCursor = after.auxiliaryReturnCursor = model;
        before.advance(120);
        MenuTransition transition;
        assert(transition.begin(before, after, back));
        bool moved = false;
        for (unsigned tick = 0; transition.active() && tick < 240; ++tick) {
            const auto& visible = transition.visual(after);
            if (visible.page == UiPage::Mode) {
                assert(uiBackdropModelIndex(visible) == int(model));
                const float displacement = std::abs(uiBackdropModelPlacement(model, transition.view()).x - 200);
                if (displacement > 1 && displacement < 639) moved = true;
            } else assert(uiBackdropModelIndex(visible) == -1);
            transition.advance(after, 1);
        }
        assert(!transition.active() && moved);
    }
    puts("PASS TT entry/exit, stationary stopwatch, actual Best Time quad motion, and all four RD settings models forward/back");
}
