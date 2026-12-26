#pragma once
#include <mkw/nw4r_ef_internal.hpp>
#include <mkw/nw4r_ef_draw.hpp>
#include <mkw/race_effects.hpp>
#include <mkw/scene_shadow.hpp>
#include <mkw/scene_shadow_lights.hpp>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <vector>

namespace mkw::sceneShadow {
// Texture names are cooked with a namespace prefix. Inspect only the layers
// consumed by the translated draw material and enabled by the native draw flags.
inline bool excludedParticleLightSource(const ef::Emitter* emitter){
    // These native kart effects reuse fire/glow/star textures as decorative
    // feedback. Their texture names do not make their owners scene lights.
    static constexpr const char* excluded[]={
        "rk_hitA","rk_crash","rk_kouraBrk","rk_kyodai",
        "rk_driftSpark","rk_blueSpark","rk_blueChip","rk_orangeSpark","rk_orangeChip",
        "rk_jumpSeikou","rk_startSeikou","rk_startMiss","rk_hangOn",
        "rk_spin","rk_pow","rk_itemBox","rk_niseBox","rk_slipStream",
        "rk_miniTurbo","rk_koukasen","rk_wheelie","rk_ac_","rk_coin"
    };
    for(auto* current=emitter;current;current=current->parent){
        if(!current->res)continue;
        const char* name=current->res->name;
        for(const char* prefix:excluded)
            if(!std::strncmp(name,prefix,std::strlen(prefix)))return true;
    }
    return false;
}
inline unsigned textureLightKind(const char* name){
    if(std::strstr(name,"_1_2"))return 4;
    char lower[33]{};
    for(unsigned i=0;i<32&&name[i];++i)lower[i]=char(std::tolower(static_cast<unsigned char>(name[i])));
    const auto has=[&](const char* token){return std::strstr(lower,token)!=nullptr;};
    if(has("smoke")||has("steam")||has("dust")||has("water")||has("snow"))return 0;
    if(has("fire")||has("flame")||has("yogan")||has("lava")||has("explos")||has("bomb"))return 1;
    if(has("star")||has("starkira"))return 2;
    if(has("corona")||has("glow")||has("flash")||has("flare")||has("spark")||has("kira")||has("hanabi"))return 3;
    return 0;
}

inline unsigned particleLightKind(const ef::Particle& particle,const ef::Material& material,
                                  const EffectTexture* textures,unsigned textureCount,const uint8_t* cachedKinds=nullptr){
    const auto& flags=particle.manager->res->desc.draw.flags;
    unsigned kind=0;
    for(unsigned layer=0;layer<2;++layer){
        if(!(material.sampledTextures>>layer&1u)||
           !(flags&(layer?ef::DrawSetting::Tex2:ef::DrawSetting::Tex1)))continue;
        const auto index=particle.p.texture[layer];
        if(index>=textureCount)continue;
        auto candidate=cachedKinds?cachedKinds[index]:textureLightKind(textures[index].name);
        // Native bomb spheres use the shared white #1_2 texture. Its sampled
        // layer and emitter identity together distinguish the luminous blast.
        const auto* emitterName=particle.manager->res->name;
        if(candidate==4)candidate=!std::strncmp(emitterName,"rk_bomb",7)?1:0;
        if(candidate&&!std::strncmp(emitterName,"rk_star",7))candidate=2;
        if(candidate&&!std::strncmp(emitterName,"rk_bomb",7))candidate=1;
        if(candidate&&(!kind||candidate<kind))kind=candidate;
    }
    return kind;
}

// Live native draw lists retain fading particles until their actual retirement.
// Each effect contributes one area-weighted source. Its layers and nearby model
// shells share one shadow owner, so a fire or explosion cannot consume all slots.
inline void appendEffectLights(ef::System& system,const char* content,Vec3 target,
                               std::vector<SceneShadowLight>& lights,
                               const EffectTexture* textures,unsigned textureCount,
                               const ef::Material* materials,unsigned materialCount,const uint8_t* cachedKinds=nullptr){
    const auto* first=std::begin(sceneShadowData::EffectBindings);
    const auto* end=std::end(sceneShadowData::EffectBindings);
    while(first!=end&&std::strcmp(content,first->content))++first;
    const auto* last=first;
    while(last!=end&&!std::strcmp(content,last->content))++last;
    for(auto* effect=system.active.head;effect;effect=effect->next){
        if((effect->flags&2u)||!(system.drawGroups>>effect->group&1u)||
           (system.cameraSpaceGroups>>effect->group&1u))continue;
        Vec3 weighted{};float weight=0,strength=0,radius=0;unsigned kind=0;bool blast=false;
        for(auto* manager=effect->drawHead;manager;manager=manager->drawNext){
            if(!manager->res||!manager->emitter||manager->res->index>=materialCount||
               (manager->res->desc.draw.flags&ef::DrawSetting::Hidden)||
               (manager->emitter->prm.comFlags&ef::EmitterDesc::DisableDraw))continue;
            if(excludedParticleLightSource(manager->emitter))continue;
            // The local racer's Star surrounds its own caster. Opponents'
            // Stars retain their native effect and dedicated material source.
            if(effect->group==2&&!std::strncmp(manager->res->name,"rk_star",7))continue;
            const char* emitterName=manager->res->name;
            if(!trafficLightsEnabled(content)&&
               (std::strstr(emitterName,"car")||std::strstr(emitterName,"truck"))&&
               !std::strstr(emitterName,"bomb"))continue;
            const auto& material=materials[manager->res->index];
            if(!material.valid)continue;
            float registeredReach=0;
            for(const auto* source=first;source!=last;++source)
                if(!std::strcmp(source->name,manager->res->name)){registeredReach=source->radius;break;}
            const auto matrix=ef::managerGlobalMtx(*manager);
            float worldScale=0;
            for(unsigned column=0;column<3;++column){
                float squared=0;for(unsigned row=0;row<3;++row)squared+=matrix.m[row][column]*matrix.m[row][column];
                worldScale=std::max(worldScale,std::sqrt(squared));
            }
            for(auto* particle=manager->particles.head;particle;particle=particle->next){
                if(particle->life!=ef::Active)continue;
                const unsigned sampledKind=particleLightKind(*particle,material,textures,textureCount,cachedKinds);
                if(!sampledKind&&registeredReach<=0)continue;
                const auto& p=particle->p;
                const float width=std::fabs(p.size[0]*p.scale[0])*worldScale;
                const float height=std::fabs(p.size[1]*p.scale[1])*worldScale;
                const float area=width*height;
                if(!std::isfinite(area)||area<=.001f)continue;
                const float reach=std::max({2400.f,registeredReach,4.f*std::max(width,height)});
                const Vec3 position=ef::transformCoord(matrix,p.position);
                if(length(position-target)>reach)continue;
                const float emission=ef::particleLightIntensity(*particle,material);
                if(emission<=.01f)continue;
                const float mass=std::min(area,250000.f)*emission;
                weighted=weighted+position*mass;weight+=mass;
                strength=std::max(strength,emission);radius=std::max(radius,reach);
                if(!std::strncmp(emitterName,"rk_bomb",7))blast=true;
                const unsigned current=sampledKind?sampledKind:1;
                if(!kind||current<kind)kind=current;
            }
        }
        if(weight<=0)continue;
        const Vec3 position=weighted*(1.f/weight);
        const bool insideExplosion=std::any_of(lights.begin(),lights.end(),[&](const auto& light){
            return light.kind==3&&length(light.position-position)<std::max(400.f,light.halfExtent.y);
        });
        if(insideExplosion)continue;
        const uint8_t category=blast?3:kind==3?0:uint8_t(kind);
        auto represented=std::find_if(lights.begin(),lights.end(),[&](const auto& light){
            return light.coneCos<=-1&&light.kind==category&&length(light.position-position)<400.f;
        });
        if(represented!=lights.end()){
            represented->radius=std::max(represented->radius,radius);
            represented->intensity=std::max(represented->intensity,strength);
            continue;
        }
        SceneShadowLight light{position,radius,
            0x20000000u|(uint32_t(effect->serial)<<8)|uint32_t(effect-system.effects.items.data()),strength};
        light.kind=category;lights.push_back(light);
    }
}
}
