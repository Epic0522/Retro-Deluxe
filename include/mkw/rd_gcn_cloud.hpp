#pragma once
namespace mkw::gcnRainbow {
// Original GCN cloud: WIN2 indirect sampler plus its own animated projector.
// Marker is local to the source-pinned material; ordinary water is unchanged.
inline constexpr unsigned OriginalCloudProjector=0x100u;
inline constexpr bool animatedCloudProjector(unsigned mode,unsigned marker){
 return mode==11&&marker==OriginalCloudProjector;
}
}
