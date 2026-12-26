#include <mkw/scene_shadow.hpp>
#include <mkw/course_shadow_lights.hpp>
#include <mkw/scene_shadow_lights.hpp>
#include <mkw/scene_shadow_occlusion.hpp>
#include <mkw/star_power.hpp>
#include <cassert>
#include <set>
#include <vector>
#include <cstdio>
using namespace mkw;

int main(){
    static_assert(std::size(courseShadowLight::Sources)==410);
    const auto* ridge=courseShadowLight::find("rd_dx_79_2");
    assert(ridge&&ridge->kind==1&&ridge->object==31);
    const Vec3 old=normalized(Vec3{.119735f,0,.557371f});
    const Vec3 away=normalized(Vec3{ridge->center.x-ridge->position.x,0,ridge->center.z-ridge->position.z});
    assert(dot(old,away)<-.99f);
    unsigned calibrated=0;
    for(const auto& source:courseShadowLight::Sources)if(source.kind==2){
        ++calibrated;assert(!std::strcmp(source.content,"rd_dx_101_0"));
    }
    assert(calibrated==1);
    SceneShadowLight area{{0,0,0},6500};area.halfExtent={1000,300,30};
    const auto exit=area.occlusionPosition({0,-1500,300});
    assert(std::fabs(exit.z-30)<.001f&&std::fabs(exit.y+150)<.001f);
    assert(length(area.occlusionPosition({0,0,0}))==0);
    SceneShadowLight bubble{{0,0,0},3000};bubble.halfExtent={112,112,112};
    assert(std::fabs(bubble.occlusionPosition({0,-1000,0}).y+112)<.001f);
    bubble.halfExtent={};assert(length(bubble.occlusionPosition({1000,0,0}))==0);
    std::vector<SceneShadowLight> lights;
    for(unsigned i=0;i<12;++i)lights.push_back({{float(i)*110.f-500.f,850,600},3500,i+1});
    SceneShadows shadows;
    auto visible=[](Vec3,Vec3){return true;};
    for(unsigned tick=0;tick<80;++tick)shadows.update(lights.data(),lights.size(),{},1,tick,visible);
    std::set<unsigned> ids;
    for(const auto& source:shadows.sources){
        assert(source.opacity>0&&source.opacity<=sceneShadow::MaxOpacity);ids.insert(source.light.id);
    }
    assert(ids.size()==3);
    std::reverse(lights.begin(),lights.end());
    for(unsigned tick=80;tick<120;++tick)shadows.update(lights.data(),lights.size(),{},1,tick,visible);
    for(const auto& source:shadows.sources)assert(ids.count(source.light.id));
    const float paused=shadows.sources[0].opacity;
    shadows.update(nullptr,0,{},1,119,visible);
    assert(shadows.sources[0].opacity==paused);
    // Source identity follows a moving emitter; the position is never averaged
    // with a different lamp, and its ownership change fades through zero.
    for(auto& light:lights)light.position.x+=150;
    shadows.update(lights.data(),lights.size(),{},1,120,visible);
    for(const auto& source:shadows.sources){
        const auto it=std::find_if(lights.begin(),lights.end(),[&](const auto& p){return p.id==source.light.id;});
        if(it!=lights.end())assert(source.light.position.x==it->position.x);
    }
    for(unsigned tick=121;tick<150;++tick)shadows.update(nullptr,0,{},1,tick,visible);
    assert(!shadows.active());
    auto leftOnly=[](Vec3 source,Vec3){return source.x<0;};
    for(unsigned tick=150;tick<200;++tick)shadows.update(lights.data(),lights.size(),{},1,tick,leftOnly);
    for(const auto& source:shadows.sources)if(source.opacity>0)assert(source.light.position.x<0);
    shadows.update(lights.data(),lights.size(),{},1,201,visible,1);
    assert(shadows.sources[1].opacity==0&&shadows.sources[2].opacity==0);
    shadows.update(lights.data(),lights.size(),{},1,202,visible,99);
    assert(std::isfinite(SceneShadowState::influence(lights[0],{},0)));
    assert(starMaterialColor(0)==0&&starMaterialColor(1)==0);
    assert(starMaterialColor(200)!=0);
    SceneShadowLight star{{600,160,0},2400,0x40000001u,0};
    assert(SceneShadowState::influence(star,{},1)==0);
    star.intensity=1;assert(SceneShadowState::influence(star,{},1)>0);
    // Actual production segment/triangle and block traversal helpers.
    Vertex vertices[]={{{-100,-100,0}},{{100,-100,0}},{{0,100,0}}};uint16_t indices[]={0,1,2};
    Model wall;wall.minimum={-100,-100,0};wall.maximum={100,100,0};
    wall.vertices=vertices;wall.indices=indices;wall.submeshes.push_back({});
    wall.visibility.push_back({{{{wall.minimum,wall.maximum},{0,3}}}});
    const Model* models[]={&wall};
    assert(sceneShadow::blocked(models,1,{0,0,-1000},{0,0,1000}));
    assert(!sceneShadow::blocked(models,1,{200,0,-1000},{200,0,1000}));
    assert(sceneShadow::blocked(models,1,{0,0,-100000},{0,0,100000}));
    wall.submeshes[0].flags=2;
    assert(!sceneShadow::blocked(models,1,{0,0,-1000},{0,0,1000}));
    wall.submeshes[0].flags=0;
    Renderer::ShadowReceiver object;object.model=&wall;object.first=0;object.count=3;
    object.transform.r[0].x=object.transform.r[1].y=object.transform.r[2].z=1;
    object.bounds={wall.minimum,wall.maximum};
    assert(sceneShadow::blockedObjects(&object,1,{0,0,-1000},{0,0,1000}));
    object.transform.r[0].w=500;object.bounds={{400,-100,0},{600,100,0}};
    assert(!sceneShadow::blockedObjects(&object,1,{0,0,-1000},{0,0,1000}));
    assert(sceneShadow::blockedObjects(&object,1,{500,0,-1000},{500,0,1000}));
    float palette[12]={1,0,0,-500,0,1,0,0,0,0,1,0};
    object.palette=palette;object.bones=1;object.bounds={wall.minimum,wall.maximum};
    assert(sceneShadow::blockedObjects(&object,1,{0,0,-1000},{0,0,1000}));
    puts("PASS 410 solar bindings, Shroom Ridge reversal, three unique local slots, fade, moving/expired/occluded sources, star state and production ray helpers");
}
