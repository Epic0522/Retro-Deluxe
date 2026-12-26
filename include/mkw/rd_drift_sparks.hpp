#pragma once
#include <mkw/rd_platform_runtime.hpp>

namespace mkw {
inline bool useBikeUpperSparks(unsigned stage) {
    return stage >= 3 && racePlatformFeature(PlatformFeature::PurpleDrift);
}
}
