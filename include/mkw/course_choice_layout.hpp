#pragma once

namespace mkw {
struct CourseChoicePlacement {float x,y,w,h;};
inline constexpr unsigned CourseChoiceX=12,CourseChoiceY=32;
inline constexpr unsigned CourseChoiceWidth=296,CourseChoiceHeight=36,CourseChoicePitch=42;
inline constexpr CourseChoicePlacement courseChoicePlacement(unsigned visible,unsigned row){
    return {CourseChoiceX,CourseChoiceY+CourseChoicePitch*(.5f*(4.f-visible)+row),
            CourseChoiceWidth,CourseChoiceHeight};
}
}
