#pragma once

#include <iterator>

namespace mkw {
namespace toad_harbor_hover {
struct Point { float x, y, z; };
struct CrossSection { Point inside, outside; };

// Cross-sections of the port's rideable Toy Store wall from its entrance
// panel to its exit panel. The ground-level trolley route follows the
// inside of this bend at roughly 16634 Y.
inline constexpr CrossSection ToyStoreWall[] = {
    {{52206, 16670, -47682}, {51946, 16918, -47953}},
    {{52878, 16660, -48313}, {50780, 20024, -50493}},
    {{53533, 16662, -48962}, {51274, 20046, -51298}},
    {{54979, 16668, -50364}, {52724, 20085, -52807}},
    {{56164, 17180, -52068}, {54182, 20098, -54320}},
    {{59443, 17167, -54219}, {57719, 20141, -57062}},
    {{63075, 17119, -55361}, {62424, 20246, -58443}},
    {{66702, 17241, -55209}, {67133, 20238, -58052}},
    {{70076, 17234, -53966}, {71315, 20204, -56420}},
    {{73628, 17218, -51893}, {75015, 19938, -53264}},
    {{75621, 16666, -48831}, {77677, 20070, -49969}},
    {{76231, 16671, -47581}, {78128, 20173, -48540}},
    {{76692, 16660, -46232}, {78636, 20199, -47090}},
    {{77340, 17262, -45618}, {78885, 20176, -46123}},
};

constexpr bool covers(Point position, Point a, Point b, Point c) {
    const float area = (b.z-c.z)*(a.x-c.x) + (c.x-b.x)*(a.z-c.z);
    if (area == 0.f) return false;
    const float u = ((b.z-c.z)*(position.x-c.x) + (c.x-b.x)*(position.z-c.z)) / area;
    const float v = ((c.z-a.z)*(position.x-c.x) + (a.x-c.x)*(position.z-c.z)) / area;
    if (u < 0.f || v < 0.f || u+v > 1.f) return false;
    const float height = u*a.y + v*b.y + (1.f-u-v)*c.y;
    return position.y >= height-450.f && position.y <= height+1300.f;
}
}

inline constexpr bool toadHarborHoverRoad(float x, float y, float z) {
    using namespace toad_harbor_hover;
    if (x < 50750.f || x > 78900.f || z < -58500.f || z > -45600.f ||
        y < 16700.f || y > 21600.f) {
        return false;
    }
    // The original wall panels climb off the taxiway. Exclude its
    // lower floor where the two meshes share the same XZ footprint.
    const Point position{x,y,z};
    for (const auto* current=ToyStoreWall+1; current != std::end(ToyStoreWall); ++current) {
        const auto& previous=current[-1];
        if (covers(position, previous.inside, previous.outside, current->inside) ||
            covers(position, previous.outside, current->outside, current->inside)) {
            return true;
        }
    }
    return false;
}
}
