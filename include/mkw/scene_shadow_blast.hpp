#pragma once
#include <mkw/scene_shadow.hpp>
#include <mkw/bomb_blast.hpp>
namespace mkw::sceneShadow {
// Native bombCore CHR0 posed sphere radii, frames0..55, assets/common/bombCore.brres.
inline constexpr float BlastRadii[]={87.000000000f,239.394683838f,364.187683105f,464.366638184f,542.919067383f,602.832641602f,647.094909668f,678.693481445f,700.615966797f,715.849914551f,728.380004883f,740.212463379f,751.367248535f,761.864257812f,771.723632812f,780.965148926f,789.608886719f,797.674804688f,805.182861328f,812.152954102f,818.605224609f,824.559509277f,830.035766602f,835.054016113f,839.634216309f,843.796386719f,847.560363770f,850.946289062f,853.973937988f,856.663452148f,859.034667969f,861.107666016f,862.902343750f,864.438720703f,865.736694336f,866.816284180f,867.697509766f,868.400268555f,868.944458008f,869.350219727f,869.637390137f,869.825988770f,869.935974121f,869.987304688f,870.000000000f,870.000000000f,870.000000000f,870.000000000f,870.000000000f,870.000000000f,870.000000000f,870.000000000f,870.000000000f,870.000000000f,870.000000000f,870.000000000f};
inline SceneShadowLight explosionLight(Vec3 center,float frame,float scale,uint32_t id,bool blue=false){
    SceneShadowLight light{center,0,id,0};light.kind=3;
    if(!(frame>=0)||frame>=BombBlastFrames||!(scale>0)||!std::isfinite(scale))return light;
    const auto index=unsigned(frame);
    const auto& color=(blue?BombBlastBlue:BombBlastRed)[index];
    const float brightness=float(std::max({color[0],color[1],color[2],color[4],color[5],color[6]}))/255.f;
    light.intensity=brightness*(255.f-color[7])/255.f;
    const float radius=BlastRadii[index]*scale;
    light.radius=std::max(2400.f,radius*4.f);light.halfExtent={radius,radius,radius};
    return light;
}
}
