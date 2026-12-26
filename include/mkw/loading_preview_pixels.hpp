#pragma once

#include <mkw/course_choice_layout.hpp>
#include <algorithm>
#include <cstdint>

namespace mkw::loading_preview {
// Raster geometry of the native course-select movie panes, rounded to LCD
// pixels from the black_base BRLYT bounds in the shared course row.
inline constexpr unsigned Width=142,RowHeight=13,RowPitch=CourseChoicePitch/2,Rows=4;
inline constexpr unsigned Height=(Rows-1)*RowPitch+RowHeight;
inline constexpr unsigned FrameCount=4,FrameBytes=Width*Height*2,FilmBytes=FrameCount*FrameBytes;

struct Pose {
    const std::uint8_t* first=nullptr;
    const std::uint8_t* second=nullptr;
    unsigned weight=0;
};

inline Pose poseAt(const std::uint8_t* film,unsigned elapsed){
    if(!film)return {};
    constexpr unsigned HoldMs=400,BlendMs=480,StepMs=HoldMs+BlendMs;
    const unsigned still=(elapsed/StepMs)%FrameCount;
    const unsigned next=(still+1)%FrameCount;
    const unsigned local=elapsed%StepMs;
    const unsigned weight=local<HoldMs?0:(local-HoldMs)*256/BlendMs;
    return {film+still*FrameBytes,film+next*FrameBytes,weight};
}
}
