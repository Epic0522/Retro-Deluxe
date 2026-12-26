#pragma once
#include <array>
#include <memory>
#include <mkw/rd_water_propeller_state.hpp>
#include <mkw/rd_water_propeller_mount.hpp>
#include <mkw/renderer.hpp>
#include <mkw/render_metrics.hpp>
#include <mkw/race_effects.hpp>
#include <mkw/retail_lighting.hpp>

namespace mkw {
class WaterPropellers {
public:
    void reset() {
        states_={};
    }

    void load(bool wetCourse) {
        release();
        if(!wetCourse)return;
        for(unsigned extended=0;extended<playerModels_.size();++extended){
            playerModels_[extended]=loadModel(extended!=0,true);
            opponentModels_[extended]=loadModel(extended!=0,false);
            if(!playerModels_[extended]||!opponentModels_[extended]){
                release();
                return;
            }
        }
        ready_=true;
    }

    void release() {
        ready_=false;
        playerModels_={};
        opponentModels_={};
        reset();
    }

    bool ready() const {return ready_;}
    bool emitting(unsigned slot) const {return ready_&&states_[slot].deployed;}
    void syncWheel(unsigned slot,float rearRoll,float rearStep) {states_[slot].syncWheel(rearRoll,rearStep);}

    void step(unsigned slot,bool underwater,bool suppressed) {
        if(ready_)states_[slot].step(underwater,suppressed);
    }

    void emit(RaceEffects& effects,int current,int bubble,unsigned tick,unsigned slot,
              const C3D_Mtx& body,const WaterPropellerMount& mount,Vec3 velocity,
              float speedRatio,Vec3 camera) const {
        if(!emitting(slot))return;
        const auto& state=states_[slot];
        if(state.scale<.08f||std::fabs(state.wheelStep)<.005f)return;
        const float speed=std::clamp(speedRatio,0.f,1.f);
        const unsigned interval=(slot?4u:2u)+unsigned(2.f*(1.f-speed));
        const unsigned time=tick+slot;
        if(time%interval)return;
        C3D_Mtx screw;
        if(!pose(slot,body,mount,screw))return;

        // The original short speed streak gives the flow a thin, moving core.
        // Add a less frequent rk_awa bubble at the same rotating blade.
        constexpr Vec3 blades[]={{-.313f,4.708f,-3.8f},{-3.920f,-2.625f,-3.8f},{4.234f,-2.083f,-3.8f}};
        EffectFrame frame;
        frame.origin=point(screw,blades[time/interval%3]);
        const Vec3 cameraOffset=camera-frame.origin;
        if(dot(cameraOffset,cameraOffset)>4200.f*4200.f)return;
        const Vec3 back=normalized(vector(screw,{0.f,0.f,-1.f}),{0,0,-1});
        const float unit=mount.unit*length({body.r[0].z,body.r[1].z,body.r[2].z});
        const Vec3 jet=back*(.3f*std::max(0.f,-dot(back,velocity))+.6f*unit);
        frame.z=back;
        frame.x=normalized(cross(vector(body,{0,1,0}),back),{1,0,0});
        frame.y=cross(back,frame.x);
        frame.scale=.035f*unit;
        effects.burstParticle(current,frame,jet);
        if(time/interval%3==0){
            frame.scale=.4f*unit;
            effects.burstParticle(bubble,frame,jet);
        }
    }

    // Drawing and the dynamic shadow use the exact same animated pose.
    const Model* pose(unsigned slot,const C3D_Mtx& body,const WaterPropellerMount& mount,
                      C3D_Mtx& screw) const {
        if(!ready_||!states_[slot].visible()||mount.unit<=0.f)return nullptr;
        screw=body;
        Mtx_Translate(&screw,mount.point.x,mount.point.y,mount.point.z,true);
        if(mount.pitch!=0.f)Mtx_RotateX(&screw,mount.pitch,true);
        Mtx_RotateZ(&screw,states_[slot].rotation(),true);
        const float scale=states_[slot].scale*mount.unit;
        Mtx_Scale(&screw,scale,scale,scale);
        const auto& models=slot==0?playerModels_:opponentModels_;
        return models[mount.extendedShaft].get();
    }

    void draw(Renderer& renderer,unsigned slot,const C3D_Mtx& body,const WaterPropellerMount& mount) const {
        C3D_Mtx screw;
        if(const auto* model=pose(slot,body,mount,screw);model&&renderer.visible(*model,screw))
            renderer.draw(*model,screw);
    }

private:
    static std::unique_ptr<Model> loadModel(bool extended,bool dynamicLighting) {
        auto model=std::make_unique<Model>();
        if(!model->load("models/mk7_water_propeller.gmdl",true))return {};

        // The standard Wii chassis use GX light set 0 with clamped diffuse
        // and white material ambient. Keep the rotor's own texture and normals.
        constexpr uint32_t chassisLighting=retail::Retail|retail::Menu|retail::Fog|
            (1u<<retail::ChannelShift)|(2u<<retail::DiffuseShift);
        for(auto& part:model->submeshes){
            part.lighting=chassisLighting;
            part.ambient=0xffffffff;
        }
        if(extended){
            // Extend only the end of the spindle that enters the fairing.
            for(unsigned i=0;i<model->vertexCount;++i){
                auto& vertex=model->vertices[i];
                if(vertex.position.z>0.f)vertex.position.z+=WaterPropellerShaftExtension;
            }
            model->maximum.z+=WaterPropellerShaftExtension;
        }
        // The full-detail player is lit per frame, while the opponent bodies
        // bake the same course light on load.
        if(dynamicLighting){
            if(extended)flushGpuData(model->vertices,model->vertexCount*sizeof(Vertex));
        }else model->bakeStaticLighting();
        return model;
    }

    static Vec3 vector(const C3D_Mtx& a,Vec3 p){
        return {
            a.r[0].x*p.x+a.r[0].y*p.y+a.r[0].z*p.z,
            a.r[1].x*p.x+a.r[1].y*p.y+a.r[1].z*p.z,
            a.r[2].x*p.x+a.r[2].y*p.y+a.r[2].z*p.z,
        };
    }
    static Vec3 point(const C3D_Mtx& a,Vec3 p){
        return vector(a,p)+Vec3{a.r[0].w,a.r[1].w,a.r[2].w};
    }
    bool ready_=false;
    std::array<WaterPropellerState,12> states_{};
    std::array<std::unique_ptr<Model>,2> playerModels_,opponentModels_;
};
}
