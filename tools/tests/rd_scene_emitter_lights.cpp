#include <mkw/scene_shadow_effects.hpp>
#include <cassert>
#include <cstring>
#include <memory>
#include <cstdio>
using namespace mkw;
int main(){
    SceneShadowLight head{{0,500,0},4000,1,1,{0,0,1},.5f};
    assert(SceneShadowState::influence(head,{0,100,1000},1)>0);
    assert(SceneShadowState::influence(head,{0,100,-1000},1)==0);
    assert(SceneShadowState::influence(head,{1000,100,0},1)==0);
    head.direction={1,0,0};
    assert(SceneShadowState::influence(head,{1000,100,0},1)>0);
    assert(SceneShadowState::influence(head,{0,100,1000},1)==0);
    head.direction={0,0,0};assert(SceneShadowState::influence(head,{1000,100,0},1)==0);
    head.coneCos=-1;assert(SceneShadowState::influence(head,{1000,100,0},1)>0);

    auto system=std::make_unique<ef::System>();system->reset();
    auto* effect=system->effects.alloc();effect->life=ef::Active;effect->serial=42;
    system->active.append(effect);
    auto* emitter=system->emitters.alloc();emitter->life=ef::Active;emitter->effect=effect;
    ef::EmitterResource resource{};
    const auto& binding=sceneShadowData::EffectBindings[0];
    std::strncpy(resource.name,binding.name,31);emitter->res=&resource;
    auto* manager=system->managers.alloc();manager->life=ef::Active;
    manager->res=&resource;manager->emitter=emitter;manager->mtxDirty=false;
    manager->mtx=ef::Mtx34::identity();manager->mtx.m[0][3]=900;manager->mtx.m[1][3]=500;
    effect->drawHead=manager;
    auto* particle=system->particles.alloc();particle->life=ef::Active;particle->manager=manager;
    particle->p.size[0]=particle->p.size[1]=50;particle->p.scale[0]=particle->p.scale[1]=1;
    std::fill_n(particle->p.color[0][0],4,255);manager->particles.append(particle);
    std::vector<SceneShadowLight> lights;
    ef::Material material{};material.valid=true;material.stages=1;
    material.vertex={ef::RegC0,ef::RegC0};
    material.stage[0].rgbSrc[0]=material.stage[0].alphaSrc[0]=ef::Src::Vertex;
    resource.desc.draw.colorInput[1]=resource.desc.draw.alphaInput[1]=1;
    EffectTexture textures[2]{};std::strcpy(textures[0].name,"fx_mr_Fireanim00");std::strcpy(textures[1].name,"fx_smoke0");
    auto collect=[&](){lights.clear();sceneShadow::appendEffectLights(*system,binding.content,{0,100,0},lights,textures,2,&material,1);};
    collect();assert(lights.size()==1&&lights[0].kind==1);
    assert(lights[0].position.x==900&&lights[0].position.y==500);
    const auto identity=lights[0].id;
    manager->mtx.m[0][3]=1200;collect();assert(lights[0].id==identity&&lights[0].position.x==1200);
    particle->p.color[0][0][3]=0;collect();assert(lights.empty());particle->p.color[0][0][3]=255;
    particle->life=ef::Closing;collect();assert(lights.empty());particle->life=ef::Active;
    effect->flags=2;collect();assert(lights.empty());effect->flags=0;
    system->drawGroups=0;collect();assert(lights.empty());system->drawGroups=~0u;
    system->cameraSpaceGroups=1;collect();assert(lights.empty());system->cameraSpaceGroups=0;
    resource.desc.draw.flags=ef::DrawSetting::Hidden;collect();assert(lights.empty());resource.desc.draw.flags=0;
    emitter->prm.comFlags=ef::EmitterDesc::DisableDraw;collect();assert(lights.empty());emitter->prm.comFlags=0;
    std::strcpy(resource.name,"rk_smoke2");collect();assert(lights.empty());std::strncpy(resource.name,binding.name,31);
    manager->mtx.m[0][3]=100000;collect();assert(lights.empty());manager->mtx.m[0][3]=1200;
    collect();assert(lights.size()==1);
    sceneShadow::appendEffectLights(*system,binding.content,{0,100,0},lights,textures,2,&material,1);assert(lights.size()==1);
    lights.clear();sceneShadow::appendEffectLights(*system,"invalid-course",{0,100,0},lights,textures,2,&material,1);assert(lights.empty());
    collect();effect->serial++;collect();assert(lights[0].id!=identity);
    // Actual sampled layers and current animated texture index determine light eligibility.
    std::strcpy(resource.name,"unregistered");resource.desc.draw.flags=ef::DrawSetting::Tex1;
    material.sampledTextures=1;particle->p.texture[0]=0;
    collect();assert(lights.size()==1&&lights[0].kind==1);
    particle->p.texture[0]=1;collect();assert(lights.empty());particle->p.texture[0]=0;
    material.sampledTextures=2;collect();assert(lights.empty());material.sampledTextures=1;
    resource.desc.draw.flags=0;collect();assert(lights.empty());resource.desc.draw.flags=ef::DrawSetting::Tex1;
    material.valid=false;collect();assert(lights.empty());material.valid=true;
    std::strcpy(textures[0].name,"fx_corona0");collect();assert(lights.size()==1&&lights[0].kind==0);
    std::strcpy(textures[0].name,"fx_rk_star");collect();assert(lights.size()==1&&lights[0].kind==2);
    std::strcpy(textures[0].name,"fx__1_2");std::strcpy(resource.name,"rk_bombBlue");
    collect();assert(lights.size()==1&&lights[0].kind==1);
    std::strcpy(resource.name,"unregistered");collect();assert(lights.empty());
    std::strcpy(textures[0].name,"fx_mr_Fireanim00");
    // A large transformed fire keeps its authored visual reach.
    manager->mtx.m[0][0]=manager->mtx.m[1][1]=manager->mtx.m[2][2]=20;
    manager->mtx.m[0][3]=3500;collect();assert(lights.size()==1&&lights[0].radius==4000);
    // Secondary register colour can supply a visible flame even when primary is black.
    std::fill_n(particle->p.color[0][0],4,0);std::fill_n(particle->p.color[0][1],4,255);
    resource.desc.draw.colorInput[1]=resource.desc.draw.alphaInput[1]=2;
    collect();assert(lights.size()==1);
    particle->p.color[0][1][3]=0;collect();assert(lights.empty());
    puts("PASS directional lamp cones and live native particle light position, alpha, visibility, expiry, identity and flame-shell deduplication");
}
