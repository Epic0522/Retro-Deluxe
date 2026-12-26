#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
namespace mkw::coursePressure {
// Only count submissions from drawCourseLayer. Do not count racers, items,
// particles or shadow receivers as evidence of a complex course.
bool visible(void*,std::size_t);
inline std::atomic<unsigned> previous{0};
inline thread_local unsigned faces=0,draws=0;
inline void begin(float gpuMs){
    const bool busy=gpuMs>=30.f && gpuMs<100.f && (faces>=2500 || draws>=32);
    previous.store(busy,std::memory_order_relaxed);
    faces=draws=0;
}
struct Scope {
    bool track;
    const uint32_t &triangles,&calls;
    uint32_t startFaces,startCalls;
    Scope(bool active,const uint32_t& t,const uint32_t& c):
        track(active),triangles(t),calls(c),startFaces(t),startCalls(c){}
    ~Scope(){if(track){faces+=triangles-startFaces;draws+=calls-startCalls;}}
};
}
