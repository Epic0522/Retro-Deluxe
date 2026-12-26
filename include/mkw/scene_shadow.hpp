#pragma once
#include <mkw/math.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <limits>
#include <vector>

namespace mkw {
namespace sceneShadow {
inline constexpr unsigned MapSize=64;
inline constexpr float MaxOpacity=.8f;
inline constexpr float MinOpacity=.6f;
inline constexpr float MaxLengthMultiplier=2.5f;
// A wall casting a long shadow or a small pole directly overhead is not
// a roof. Check for solid cover around the kart, only after the sun test.
template<class Blocked>
inline bool lampShelter(Vec3 target,Vec3 sun,Blocked blocked){
    if(!blocked(sun,target))return false;
    constexpr Vec3 footprint[]={{0,0,0},{-300,0,-180},{300,0,180}};
    for(Vec3 offset:footprint){
        const auto base=target+offset;
        if(!blocked(base+Vec3{0,100000,0},base))return false;
    }
    return true;
}
inline bool trafficLightsEnabled(const char* content){
    return std::strcmp(content,"rd_dx_60_0")&&std::strcmp(content,"rd_dx_60_1");
}
// Local shadow textures retain their64-square backing.
inline constexpr unsigned CaptureSize=48;
inline constexpr unsigned captureSize(float){return CaptureSize;}
}
// The resident index contains source IDs. Full light records are made by
// the visitor only after an exact radius check in the nearby spatial cells.
class SceneShadowIndex {
    using Cell=std::array<int,3>;
    std::map<Cell,std::vector<unsigned>> cells_;
    float reach_=0;
    static constexpr float CellSize=3500.f;
    static Cell cell(Vec3 p){return {int(std::floor(p.x/CellSize)),int(std::floor(p.y/CellSize)),int(std::floor(p.z/CellSize))};}
public:
    void clear(){cells_.clear();reach_=0;}
    bool empty()const{return cells_.empty();}
    void add(unsigned id,Vec3 position,float radius){
        if(!(radius>0))return;
        cells_[cell(position)].push_back(id);reach_=std::max(reach_,radius);
    }
    template<class Read,class Visit>
    void query(Vec3 target,Read read,Visit visit)const{
        const auto center=cell(target);
        const int range=int(std::ceil(reach_/CellSize));
        // High stadium lamps have long ranges. Visit occupied cells inside
        // that cube instead of issuing thousands of empty map lookups.
        if(range>2){
            const auto first=cells_.lower_bound({center[0]-range,std::numeric_limits<int>::min(),std::numeric_limits<int>::min()});
            for(auto it=first;it!=cells_.end()&&it->first[0]<=center[0]+range;++it){
                if(std::abs(it->first[1]-center[1])>range||std::abs(it->first[2]-center[2])>range)continue;
                for(unsigned id:it->second){
                    const auto& source=read(id);const Vec3 delta=source.position-target;
                    if(dot(delta,delta)<source.radius*source.radius)visit(id);
                }
            }
            return;
        }
        for(int x=-range;x<=range;++x)for(int y=-range;y<=range;++y)for(int z=-range;z<=range;++z){
            const auto found=cells_.find({center[0]+x,center[1]+y,center[2]+z});
            if(found==cells_.end())continue;
            for(unsigned id:found->second){
                const auto& source=read(id);const Vec3 delta=source.position-target;
                if(dot(delta,delta)<source.radius*source.radius)visit(id);
            }
        }
    }
};
struct SceneShadowLight {
    Vec3 position{};
    float radius=0;
    uint32_t id=0;
    float intensity=1;
    Vec3 direction{};
    float coneCos=-1;
    uint8_t kind=0; // 1 is fire/particle blast,2 is Star,3 is a native blast core, 4 is a parked red shell.
    Vec3 halfExtent{}; // Physical emitting body, used to leave its own surface for occlusion.
    float opacityLimit()const{return kind==3?1.f:sceneShadow::MaxOpacity;}
    Vec3 longestBlastProjection(Vec3 ground,Vec3 normal,float casterTop,float scale)const{
        const Vec3 source=projectionPosition();
        if(kind!=3)return source;
        // Keep the horizontal blast centre. The smallest positive clearance
        // above the complete posed caster yields its longest finite ground ray.
        const float clearance=std::max(1.f,scale);
        return source+normal*(casterTop+clearance-dot(source-ground,normal));
    }
    Vec3 projectionPosition()const{
        // A blast is a finite emitting sphere at its native centre. Sample its
        // upper luminous surface to project onto the surrounding ground.
        return kind==3?position+Vec3{0,halfExtent.y,0}:position;
    }
    Vec3 occlusionPosition(Vec3 target)const{
        if(kind==3)return projectionPosition();
        if(halfExtent.x<=0||halfExtent.y<=0||halfExtent.z<=0)return position;
        const Vec3 ray=target-position;
        const float distance=length(ray);
        if(distance<=0)return position;
        const Vec3 direction=ray*(1.f/distance);
        float exit=distance;
        const float extent[3]={halfExtent.x,halfExtent.y,halfExtent.z};
        const float component[3]={direction.x,direction.y,direction.z};
        for(unsigned axis=0;axis<3;++axis)
            if(std::fabs(component[axis])>1.e-6f)exit=std::min(exit,extent[axis]/std::fabs(component[axis]));
        return position+direction*exit;
    }
};

// Each nearby source owns one additional model capture. A change of owner
// fades through zero, so two lamps never rotate one visible shadow abruptly.
struct SceneShadowState {
    SceneShadowLight light{};
    float opacity=0;
    unsigned tick=0;
    bool started=false;

    static float influence(const SceneShadowLight& light,Vec3 origin,float scale){
        scale=std::max(scale,.001f);
        const auto position=light.projectionPosition();
        const float distance=length(position-origin);
        if(!(light.radius>0)||position.y<origin.y-100.f*scale)return 0;
        const float near=std::clamp((distance-240.f*scale)/(240.f*scale),0.f,1.f);
        const float far=std::clamp(1.f-distance/light.radius,0.f,1.f);
        float beam=1;
        if(light.coneCos>-1){
            const float axisLength=length(light.direction);
            if(distance<=0||axisLength<=0)return 0;
            const float angle=dot(origin-position,light.direction)/(distance*axisLength);
            beam=std::clamp((angle-light.coneCos)/std::max(.001f,1.f-light.coneCos),0.f,1.f);
            beam=beam*beam*(3.f-2.f*beam);
        }
        return near*near*(3.f-2.f*near)*far*far*(3.f-2.f*far)*std::clamp(light.intensity,0.f,1.f)*beam;
    }

    template<class Visible>
    void update(const SceneShadowLight* lights,unsigned count,Vec3 origin,float scale,
                unsigned now,Visible visible,const uint32_t* excluded,unsigned excludedCount){
        if(started&&tick==now)return;
        const unsigned elapsed=started?std::min(now-tick,8u):1u;
        started=true;tick=now;
        std::array<const SceneShadowLight*,3> nearest{};
        std::array<float,3> scores{};
        const SceneShadowLight* current=nullptr;
        float currentScore=0;
        for(unsigned i=0;i<count;++i){
            const auto& candidate=lights[i];
            if(std::find(excluded,excluded+excludedCount,candidate.id)!=excluded+excludedCount)continue;
            const float score=influence(candidate,origin,scale);
            if(score<=.01f)continue;
            if(candidate.id==light.id){current=&candidate;currentScore=score;}
            for(unsigned slot=0;slot<nearest.size();++slot){
                if(score<=scores[slot])continue;
                for(unsigned tail=unsigned(nearest.size())-1;tail>slot;--tail){
                    nearest[tail]=nearest[tail-1];scores[tail]=scores[tail-1];
                }
                nearest[slot]=&candidate;scores[slot]=score;break;
            }
        }
        const SceneShadowLight* best=nullptr;
        float bestScore=0;
        if(current&&currentScore>=scores[0]*.8f&&visible(current->occlusionPosition(origin),origin)){
            best=current;bestScore=currentScore;
        }else for(unsigned i=0;i<nearest.size();++i){
            if(nearest[i]&&visible(nearest[i]->occlusionPosition(origin),origin)){
                best=nearest[i];bestScore=scores[i];break;
            }
        }
        // A launched or broken shell cannot leave a stationary light behind.
        if(light.kind==4&&!current){light={};opacity=0.f;}
        const bool same=best&&best->id==light.id;
        // Ordinary lamps keep their 60% floor. Traps track the ring's full
        // pulse and distance falloff, even when the pulse goes below that floor.
        if(best&&best->kind==4&&(same||opacity<=0.f)){
            light=*best;opacity=bestScore*sceneShadow::MaxOpacity;return;
        }
        const float bestOpacity=best?(best->kind==3?1.f:std::clamp(bestScore*sceneShadow::MaxOpacity,sceneShadow::MinOpacity,sceneShadow::MaxOpacity)):0.f;
        const float target=same?bestOpacity:0.f;
        const float step=.055f*float(elapsed);
        opacity+=std::clamp(target-opacity,-step,step);
        if(same){light=*best;opacity=std::max(opacity,sceneShadow::MinOpacity);}
        if(opacity<=0.f&&best){light=*best;opacity=best->kind==4?bestScore*sceneShadow::MaxOpacity:best->kind==3?1.f:sceneShadow::MinOpacity;}
    }
};
struct SceneShadows {
    std::array<SceneShadowState,3> sources{};
    template<class Visible>
    void update(const SceneShadowLight* lights,unsigned count,Vec3 origin,float scale,
                unsigned tick,Visible visible,unsigned available=3){
        available=std::min(available,unsigned(sources.size()));
        for(unsigned i=available;i<sources.size();++i)sources[i]={};
        for(unsigned i=0;i<available;++i){
            uint32_t excluded[2]{};unsigned n=0;
            for(unsigned j=0;j<sources.size();++j)if(i!=j)excluded[n++]=sources[j].light.id;
            sources[i].update(lights,count,origin,scale,tick,visible,excluded,n);
        }
    }
    bool active()const{
        return std::any_of(sources.begin(),sources.end(),[](const auto& source){return source.opacity>0;});
    }
};
}
