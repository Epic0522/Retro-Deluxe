#pragma once

#include <algorithm>
#include <cmath>

namespace Kinoko::System {
// Pulsar 5211cdc ConditionalObjects / ConditionalRouteGroups encodings.
inline unsigned ConditionalLapIndex(int lap, unsigned trackLaps) {
    const unsigned current = unsigned(std::max(lap, 1)) - 1;
    return std::min(trackLaps ? current % std::min(trackLaps, 8u) : current, 7u);
}
inline bool ConditionalRouteEnabled(unsigned rule, unsigned lapIndex) {
    if (!(rule & 0x1fe) || lapIndex >= 8) return true;
    const bool set = rule & (1u << (lapIndex + 1));
    return rule & 0x200 ? set : !set;
}
inline bool ConditionalObjectEnabled(unsigned flags, unsigned padding, int lap,
        unsigned checkpoint, unsigned checkpoints, float completion, unsigned trackLaps) {
    const unsigned mode = (flags >> 3) & 7;
    if (!mode || mode > 6) return true;
    unsigned value = ConditionalLapIndex(lap, trackLaps);
    unsigned start = (flags >> 6) & 7, end = (flags >> 9) & 7;
    if (mode == 2 || mode == 4) {
        if (!checkpoints) return true;
        value = std::min(checkpoint, checkpoints - 1) * 8 / checkpoints;
    } else if (mode == 5 || mode == 6) {
        if (!std::isfinite(completion)) return true;
        int progress = int((std::max(completion, 1.f) - 1.f) * 100.f);
        if (trackLaps) progress %= int(std::min(trackLaps, 8u) * 100);
        value = unsigned(std::min(progress, 799));
        start = std::min(start * 100 + std::min(padding >> 8, 100u), 799u);
        end = std::min(end * 100 + std::min(padding & 255, 100u), 799u);
    }
    const bool inside = start <= end ? value >= start && value <= end : value >= start || value <= end;
    return mode == 3 || mode == 4 || mode == 6 ? !inside : inside;
}
} // namespace Kinoko::System
