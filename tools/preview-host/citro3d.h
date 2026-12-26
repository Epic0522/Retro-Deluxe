#pragma once
#include <cmath>
#include <algorithm>
struct C3D_FVec {union {float c[4];struct{float w,z,y,x;};};};
struct C3D_Mtx {C3D_FVec r[4];};
inline void Mtx_Identity(C3D_Mtx* m){for(auto& r:m->r)for(float& x:r.c)x=0;for(unsigned i=0;i<4;++i)m->r[i].c[3-i]=1;}
inline void Mtx_Multiply(C3D_Mtx* out,const C3D_Mtx* a,const C3D_Mtx* b){C3D_Mtx c{};for(unsigned r=0;r<4;++r)for(unsigned col=0;col<4;++col)for(unsigned k=0;k<4;++k)c.r[r].c[3-col]+=a->r[r].c[3-k]*b->r[k].c[3-col];*out=c;}
inline void Mtx_Scale(C3D_Mtx* m,float x,float y,float z){for(auto& row:m->r){row.x*=x;row.y*=y;row.z*=z;}}
