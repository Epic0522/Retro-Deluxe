#pragma once

#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace mkw {

// An optional, immutable NW4R PAT0 sidecar for a cooked course model.
// The texture table hash prevents a newly cooked model from using old indices.
class CourseTexturePattern {
public:
    bool load(std::span<const uint8_t> bytes,unsigned textureCount,uint32_t textureTableHash) {
        constexpr unsigned HeaderBytes=16,TrackBytes=4;
        if(bytes.size()<HeaderBytes||std::memcmp(bytes.data(),"TPA1",4))return false;
        const unsigned count=u16(bytes,12),duration=u16(bytes,14);
        if(u32(bytes,4)!=textureTableHash||u32(bytes,8)!=textureCount||count==0||count>8||duration==0||duration>1024||
           bytes.size()!=HeaderBytes+count*(TrackBytes+2*(duration+1)))return false;
        std::vector<Track> tracks;
        unsigned at=HeaderBytes;
        for(unsigned i=0;i<count;++i){
            const unsigned primary=u16(bytes,at);
            if(primary>=textureCount||u16(bytes,at+2)!=0)return false;
            for(const auto& track:tracks)if(track.primary==primary)return false;
            at+=TrackBytes;
            auto& track=tracks.emplace_back();
            track.primary=primary;
            for(unsigned frame=0;frame<=duration;++frame,at+=2){
                const unsigned texture=u16(bytes,at);
                if(texture>=textureCount)return false;
                track.frames.push_back(uint16_t(texture));
            }
        }
        tracks_.swap(tracks);
        duration_=duration;
        return true;
    }

    int primaryTexture(int fallback,uint32_t tick)const{
        for(const auto& track:tracks_)if(int(track.primary)==fallback){
            // NW4R exposes the authored end frame before wrapping the clock.
            return track.frames[tick?(tick-1)%duration_+1:0];
        }
        return fallback;
    }

private:
    static unsigned u16(std::span<const uint8_t> bytes,unsigned at){
        return unsigned(bytes[at])|(unsigned(bytes[at+1])<<8);
    }
    static uint32_t u32(std::span<const uint8_t> bytes,unsigned at){
        return u16(bytes,at)|(uint32_t(u16(bytes,at+2))<<16);
    }
    struct Track {unsigned primary;std::vector<uint16_t> frames;};
    std::vector<Track> tracks_;
    unsigned duration_=0;
};

}
