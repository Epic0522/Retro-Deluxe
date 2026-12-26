#pragma once
#include <mkw/retail_lighting.hpp>
#include <mkw/visibility.hpp>
#include <array>
#include <cstdint>
#include <numeric>

namespace mkw::courseCache {

constexpr unsigned BlockTriangles=StaticVisibilityBlockTriangles;
constexpr unsigned CacheEntries=16;
static_assert(BlockTriangles<=128,"triangle scores use two 64-bit masks");

inline bool eligible(uint32_t flags,uint32_t lighting,uint32_t reflection){
    constexpr uint32_t source=1u<<31,depth=(1u<<23)|(1u<<24);
    constexpr uint32_t layers=retail::CoplanarLayer|retail::RaisedRoadLayer|retail::AuthoredOpaqueBlend|(1u<<27)|retail::CullAll;
    return !(flags&3)&&(!(flags&source)||(flags&depth)==depth)&&!(lighting&layers)&&!reflection;
}

struct Fifo {
    std::array<uint16_t,CacheEntries> entries{};
    unsigned live=0,next=0;
    bool touch(uint16_t index,uint16_t& evicted){
        for(unsigned i=0;i<live;++i)if(entries[i]==index)return true;
        evicted=live==CacheEntries?entries[next]:UINT16_MAX;
        if(live<CacheEntries)++live;
        entries[next]=index;
        next=(next+1)%CacheEntries;
        return false;
    }
};

inline unsigned misses(const uint16_t* source,const uint8_t* order,unsigned triangles){
    Fifo fifo;
    unsigned total=0;
    for(unsigned t=0;t<triangles;++t){
        const auto* triangle=source+3*(order?order[t]:t);
        for(unsigned k=0;k<3;++k){uint16_t evicted;total+=!fifo.touch(triangle[k],evicted);}
    }
    return total;
}

// Prefer faces with the most corners already in the FIFO. A changed vertex
// updates only incident faces. Ties keep the lowest authored face number.
// The output contains local face numbers, so corners and multiplicity stay
// exact. Use it only when it reduces simulated vertex shader invocations.
inline bool optimize(const uint16_t* source,unsigned triangles,uint8_t* order){
    constexpr unsigned slots=1024,MaxCorners=BlockTriangles*3;
    constexpr uint16_t absent=UINT16_MAX;
    if(triangles<8||triangles>BlockTriangles)return false;
    const unsigned corners=triangles*3;
    std::array<uint16_t,slots> keys,heads;
    heads.fill(absent);
    std::array<uint16_t,MaxCorners> local,links;
    unsigned unique=0;
    for(unsigned i=0;i<corners;++i){
        const uint16_t index=source[i];
        unsigned slot=(index*2654435761u)>>(32-10);
        while(heads[slot]!=absent&&keys[slot]!=index)slot=(slot+1)&(slots-1);
        if(heads[slot]==absent)++unique;
        local[i]=uint16_t(slot);keys[slot]=index;links[i]=heads[slot];heads[slot]=uint16_t(i);
    }
    const unsigned before=misses(local.data(),nullptr,triangles);
    if(before==unique)return false;
    std::array<uint8_t,BlockTriangles> scores{};
    std::array<std::array<uint64_t,2>,4> available{};
    for(unsigned t=0;t<triangles;++t)available[0][t/64]|=uint64_t(1)<<(t%64);
    const auto update=[&](uint16_t slot,int delta){
        for(unsigned corner=heads[slot];corner!=absent;corner=links[corner]){
            const unsigned t=corner/3;
            auto& score=scores[t];
            if(score>3)continue;
            const uint64_t bit=uint64_t(1)<<(t%64);
            available[score][t/64]&=~bit;
            score=uint8_t(score+delta);
            available[score][t/64]|=bit;
        }
    };
    Fifo fifo;
    unsigned after=0;
    for(unsigned i=0;i<triangles;++i){
        unsigned score=3;
        while(!(available[score][0]|available[score][1]))--score;
        const unsigned word=available[score][0]?0:1;
        const unsigned bit=unsigned(__builtin_ctzll(available[score][word]));
        const unsigned t=word*64+bit;
        available[score][word]&=~(uint64_t(1)<<bit);
        scores[t]=4;
        order[i]=uint8_t(t);
        for(unsigned k=0;k<3;++k){
            const auto vertex=local[t*3+k];
            uint16_t evicted;
            if(fifo.touch(vertex,evicted))continue;
            ++after;
            if(evicted!=absent)update(evicted,-1);
            update(vertex,1);
        }
    }
    return after<before;
}

inline uint32_t hash(const void* data,std::size_t bytes){
    uint32_t value=2166136261u;
    const auto* p=static_cast<const uint8_t*>(data);
    for(std::size_t i=0;i<bytes;++i)value=(value^p[i])*16777619u;
    return value;
}

template<class Submesh>
bool validRanges(const Submesh& sub,uint32_t count,uint32_t previousEnd){
    return sub.first>=previousEnd&&sub.first%3==0&&sub.count%3==0&&sub.first<=count&&sub.count<=count-sub.first;
}

// Encoded bytes are draw-position to source-position within each authored
// visibility block. A block never borrows a triangle from its neighbors.
template<class Submesh>
bool makeOrder(const uint16_t* source,uint32_t count,const Submesh& submeshes,uint8_t* order){
    uint32_t end=0;
    bool changed=false;
    for(const auto& sub:submeshes){
        if(!validRanges(sub,count,end))return false;
        end=sub.first+sub.count;
        for(auto at=sub.first;at<end;at+=3*BlockTriangles){
            const unsigned triangles=std::min(BlockTriangles,unsigned((end-at)/3));
            auto* block=order+at/3;
            if(eligible(sub.flags,sub.lighting,sub.menuReflection)&&optimize(source+at,triangles,block))changed=true;
            else std::iota(block,block+triangles,uint8_t(0));
        }
    }
    return changed;
}

template<class Submesh>
bool validOrder(uint32_t count,const Submesh& submeshes,const uint8_t* order){
    uint32_t end=0;
    for(const auto& sub:submeshes){
        if(!validRanges(sub,count,end))return false;
        end=sub.first+sub.count;
        const bool mayChange=eligible(sub.flags,sub.lighting,sub.menuReflection);
        for(auto at=sub.first;at<end;at+=3*BlockTriangles){
            const unsigned triangles=std::min(BlockTriangles,unsigned((end-at)/3));
            std::array<bool,BlockTriangles> seen{};
            for(unsigned t=0;t<triangles;++t){
                const unsigned face=order[at/3+t];
                if(face>=triangles||seen[face]||(!mayChange&&face!=t))return false;
                seen[face]=true;
            }
        }
    }
    return true;
}

// CORD v2 holds a compact permutation of the original GMDL indices. The
// earlier upstream version names a different (Morton shadow) order.
constexpr uint32_t Magic=0x44524f43u,Version=2;
struct Sidecar {uint32_t magic,version,indexCount,indexHash,orderHash;};

} // namespace mkw::courseCache
