#pragma once

#include <cstdint>

namespace mkw {
namespace stadium_hover_data {
#include "mkw/rd_stadium_hover.inc"
}

inline constexpr bool stadiumHoverRoad(float x, float y, float z) {
    using namespace stadium_hover_data;
    const float column = (x - StadiumX) / StadiumCellSize;
    const float row = (z - StadiumZ) / StadiumCellSize;
    if (!(column >= 0.f && column < StadiumWidth && row >= 0.f && row < StadiumHeight)) {
        return false;
    }

    const unsigned iz = unsigned(row);
    const unsigned ix = unsigned(column);
    for (unsigned i = StadiumRows[iz]; i < StadiumRows[iz + 1]; ++i) {
        const auto &span = StadiumSpans[i];
        if (ix >= span.start && ix < span.end) {
            const float roadY = 16.f * StadiumHeights[span.offset + ix - span.start];
            return y >= roadY - 300.f && y <= roadY + 720.f;
        }
    }
    return false;
}
}
