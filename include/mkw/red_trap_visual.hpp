#pragma once
#include <mkw/race_items.hpp>
#include <mkw/scene_shadow.hpp>
#include <array>
#include <algorithm>
#include <cmath>

namespace mkw::redTrap {
inline constexpr float Radius=900.f,HalfWidth=1152.f;
inline constexpr unsigned Size=128;
inline bool visible(const ItemActor& a){
    return a.active&&a.kind==ItemKind::RedShell&&a.redTrap&&a.settled&&!a.explosion;
}
inline float strength(const ItemActor& a,unsigned tick){
    const float fade=a.fade?float(a.fade)/ItemActor::FadeTicks:1.f;
    return fade*(.72f-.28f*std::cos(float(tick%120)*(6.28318530718f/120.f)));
}
inline Vec3 normal(const ItemActor& a){return normalized(a.up,{0,1,0});}
inline Vec3 ground(const ItemActor& a){return a.position-normal(a)*a.terrainRadius;}
inline SceneShadowLight light(const ItemActor& a,unsigned slot,unsigned tick){
    return {ground(a)+normal(a)*76.f,2400.f,0x71000000u+slot,strength(a,tick),{},-1,4};
}
inline std::array<Vec3,4> corners(const ItemActor& a){
    const Vec3 n=normal(a),p=ground(a)+n*6.f;
    const Vec3 x=normalized(cross(n,std::fabs(n.z)<.9f?Vec3{0,0,1}:Vec3{0,1,0}),{1,0,0})*HalfWidth;
    const Vec3 y=cross(n,x);
    return {p-x-y,p+x-y,p-x+y,p+x+y};
}
// Same radial profile as the approved offline preview. Only the vertex alpha
// changes per tick. The outer edge falls to transparent before the texture seam.
inline void paint(uint8_t* pixels){
    for(unsigned y=0;y<Size;++y)for(unsigned x=0;x<Size;++x){
        const float dx=(x+.5f)*(2.f*HalfWidth/Size)-HalfWidth;
        const float dy=(y+.5f)*(2.f*HalfWidth/Size)-HalfWidth;
        const float d=std::sqrt(dx*dx+dy*dy),r=d-Radius;
        const float k=std::exp(-r*r/1150.f),g=std::exp(-r*r/9000.f);
        const float t=std::clamp((d-810.f)/115.f,0.f,1.f);
        auto* p=pixels+4*(y*Size+x);
        p[0]=255;p[1]=uint8_t(255*(.028f+.15f*k)+.5f);p[2]=uint8_t(255*(.046f+.09f*k)+.5f);
        p[3]=uint8_t(255*(.34f*k+.245f*g+.038f*(1.f-t*t*(3.f-2.f*t)))+.5f);
    }
}
}
