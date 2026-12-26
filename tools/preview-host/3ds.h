#pragma once
#include <cstdint>
#include <cstdlib>
using Thread=void*;struct LightEvent{};using LightLock=int;
inline void LightLock_Init(LightLock*){}inline void LightLock_Lock(LightLock*){}inline void LightLock_Unlock(LightLock*){}
inline void* linearAlloc(std::size_t n){return std::malloc(n);}inline void linearFree(void* p){std::free(p);}
inline void GSPGPU_FlushDataCache(const void*,std::size_t){}
