#pragma once
#include <mkw/renderer.hpp>
#include <mkw/player_shadow.hpp>

namespace mkw::sceneShadow {
inline bool segmentBounds(Vec3 start,Vec3 delta,Vec3 lo,Vec3 hi){
    float first=0,last=1;
    for(unsigned axis=0;axis<3;++axis){
        const float p=axis==0?start.x:axis==1?start.y:start.z;
        const float d=axis==0?delta.x:axis==1?delta.y:delta.z;
        const float a=axis==0?lo.x:axis==1?lo.y:lo.z;
        const float b=axis==0?hi.x:axis==1?hi.y:hi.z;
        if(std::fabs(d)<1e-5f){if(p<a||p>b)return false;continue;}
        const float t0=(a-p)/d,t1=(b-p)/d;
        first=std::max(first,std::min(t0,t1));last=std::min(last,std::max(t0,t1));
        if(first>last)return false;
    }
    return true;
}
inline bool segmentTriangle(Vec3 start,Vec3 delta,Vec3 a,Vec3 b,Vec3 c){
    const Vec3 ab=b-a,ac=c-a,h=cross(delta,ac);
    const float determinant=dot(ab,h);
    if(std::fabs(determinant)<1e-5f)return false;
    const Vec3 relative=start-a,q=cross(relative,ab);
    const float u=dot(relative,h)/determinant,v=dot(delta,q)/determinant;
    const float t=dot(ac,q)/determinant;
    return u>=0&&v>=0&&u+v<=1&&t>0&&t<1;
}
// Reuse the current meshes' block bounds. No extra collision cache or
// mutation of the driving simulation is needed for these short light rays.
inline bool blocked(const Model* const* models,unsigned count,Vec3 source,Vec3 target){
    const Vec3 ray=target-source;
    const float distance=length(ray);
    if(distance<160.f)return false;
    const Vec3 start=source+ray*(64.f/distance);
    const Vec3 delta=ray*(1.f-128.f/distance);
    for(unsigned i=0;i<count;++i){
        const auto& model=*models[i];
        if(!segmentBounds(start,delta,model.minimum,model.maximum))continue;
        // The terrain already owns spatially ordered shadow indices. Their
        // smaller boxes avoid tracing whole distant strips on dense courses.
        const bool spatial=model.contactIndices&&model.contactVisibility.size()==model.visibility.size();
        const auto* indices=spatial?model.contactIndices:model.indices;
        const auto& meshes=spatial?model.contactVisibility:model.visibility;
        for(unsigned sub=model.firstShadowReceiver;sub<meshes.size();++sub){
            const auto& material=model.submeshes[sub];
            if((material.lighting&retail::CullAll)||(material.flags&1)||!playerShadow::receives(material.flags))continue;
            if(!segmentBounds(start,delta,meshes[sub].bounds.minimum,meshes[sub].bounds.maximum))continue;
            const auto intersects=[&](const Bounds& box){return segmentBounds(start,delta,box.minimum,box.maximum);};
            if(anyVisibilityBlock(meshes[sub],intersects,[&](const VisibilityBlock& block){
                const auto end=block.indices.first+block.indices.count;
                for(unsigned index=block.indices.first;index+2<end;index+=3){
                    const Vec3 a=model.vertices[indices[index]].position;
                    const Vec3 b=model.vertices[indices[index+1]].position;
                    const Vec3 c=model.vertices[indices[index+2]].position;
                    if(segmentTriangle(start,delta,a,b,c))return true;
                }
                return false;
            }))return true;
        }
    }
    return false;
}
inline bool blockedObjects(const Renderer::ShadowReceiver* objects,unsigned count,Vec3 source,Vec3 target){
    const Vec3 ray=target-source;const float distance=length(ray);
    if(distance<160.f)return false;
    const Vec3 start=source+ray*(64.f/distance),delta=ray*(1.f-128.f/distance);
    for(unsigned i=0;i<count;++i){
        const auto& object=objects[i];
        if(!object.model||!segmentBounds(start,delta,object.bounds.minimum,object.bounds.maximum))continue;
        const auto& model=*object.model;
        auto position=[&](unsigned index){
            Vec3 p=model.vertices[index].position;
            if(object.palette&&object.bones&&object.bones<=Renderer::MaxSkinBones){
                const bool indexed=model.skinBoneIndices&&!model.fixedLighting&&!model.staticLightingBaked;
                const float coordinate=indexed?model.skinBoneIndices[index]:model.vertices[index].normal.x;
                if(coordinate>=0.f&&coordinate<=float(object.bones*3-3)){
                    const unsigned row=unsigned(coordinate);
                    const float* m=object.palette+row*4;
                    p={m[0]*p.x+m[1]*p.y+m[2]*p.z+m[3],m[4]*p.x+m[5]*p.y+m[6]*p.z+m[7],m[8]*p.x+m[9]*p.y+m[10]*p.z+m[11]};
                }
            }
            const auto& m=object.transform;
            return Vec3{m.r[0].x*p.x+m.r[0].y*p.y+m.r[0].z*p.z+m.r[0].w,
                        m.r[1].x*p.x+m.r[1].y*p.y+m.r[1].z*p.z+m.r[1].w,
                        m.r[2].x*p.x+m.r[2].y*p.y+m.r[2].z*p.z+m.r[2].w};
        };
        for(unsigned n=object.first;n+2<object.first+object.count;n+=3)
            if(segmentTriangle(start,delta,position(model.indices[n]),position(model.indices[n+1]),position(model.indices[n+2])))return true;
    }
    return false;
}
}
