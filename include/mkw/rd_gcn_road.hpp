#pragma once
#include <cstring>
#include <cstdint>

namespace mkw::gcnRainbow {
// This pinned road's third layer reuses static UV0 while UV1 carries the
// original 2000-frame SRT. Existing shared-third materials remain static.
inline bool animatedRoad(const char* path,uint32_t vertices,uint32_t indices,
                         uint32_t submesh,uint32_t first,uint32_t count,
                         uint32_t texture,uint32_t secondary,uint32_t third,
                         uint32_t frames,uint32_t loop){
    const char* name=std::strrchr(path,'/');name=name?name+1:path;
    return !std::strcmp(name,"rd_dx_71_2_000.gmdl")&&
        vertices==12380&&indices==36117&&submesh==10&&first==11919&&count==9660&&
        texture==12&&secondary==13&&third==327695&&frames==2000&&loop==1;
}
}
