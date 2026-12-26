#pragma once
#include <array>
#include <mkw/animation.hpp>
#include <mkw/asset_pack.hpp>
#include <mkw/rd_glider_flight.hpp>
#include <mkw/rd_glider_mount.hpp>
#include <mkw/rd_glider_wii_livery.hpp>
#include <mkw/renderer.hpp>
#include <mkw/retail_lighting.hpp>

namespace mkw::rd_glider {

class StandardGliders {
public:
    bool load(bool enabled) {
        release();
        if(!enabled)return true;
        pole_=std::make_unique<Model>();
        sheet_=std::make_unique<Model>();
        if(!pole_->load("models/rd_mk7_glider_pole.gmdl",true)||
           !sheet_->load("models/rd_mk7_glider_sheet.gmdl",true)||pole_->textures.size()!=1){
            release();
            return false;
        }
        // Use the course light that illuminates the Wii rider and vehicle,
        // including the current world-space normals of the moving wing.
        constexpr uint32_t courseLight=retail::Retail|retail::Menu|
            (2u<<retail::ChannelShift)|(2u<<retail::DiffuseShift);
        sleeve_=makeSleeve();
        if(!sleeve_){release();return false;}
        for(auto* model:{pole_.get(),sheet_.get(),sleeve_.get()}){
            model->dynamicLightTextures=true;
            for(auto& part:model->submeshes){
                part.lighting|=courseLight;
                part.ambient=0xffffffff;
            }
        }
        // The larger stock wing keeps its narrow mounting foot inside the
        // surveyed engine pad instead of stretching that hardware sideways.
        for(unsigned i=0;i<pole_->vertexCount;++i){
            auto& p=pole_->vertices[i].position;
            if(p.y>PoleFootY+.01f)continue;
            p.x*=GliderMastUnit/GliderSpanUnit;
            p.z=PoleFootZ+(p.z-PoleFootZ)*(GliderMastUnit/GliderSpanUnit);
        }
        flushGpuData(pole_->vertices,pole_->vertexCount*sizeof(Vertex));
        constexpr unsigned sheetVertices=18;
        std::array<uint8_t,sheetVertices> joints{};
        if(sheet_->vertexCount!=sheetVertices||
           !pack::readInto("models/rd_mk7_glider_sheet_joints.bin",joints.data(),joints.size())||
           std::any_of(joints.begin(),joints.end(),[](uint8_t joint){return joint>1;})){
            release();
            return false;
        }
        sheet_->skinBoneIndices=static_cast<float*>(linearAlloc(joints.size()*sizeof(float)));
        if(!sheet_->skinBoneIndices){
            release();
            return false;
        }
        for(unsigned i=0;i<joints.size();++i)sheet_->skinBoneIndices[i]=3.f*joints[i];
        flushGpuData(sheet_->skinBoneIndices,joints.size()*sizeof(float));
        // Include both ends of the stock flutter range in the view bounds.
        sheet_->minimum.x-=.5f;sheet_->maximum.x+=.5f;
        sheet_->minimum.y-=1.f;sheet_->maximum.y+=6.f;
        return true;
    }

    void release() {
        pole_.reset();
        sheet_.reset();
        sleeve_.reset();
        badges_={};
        livery_={};
        reset();
    }

    void reset() {flights_={};}
    bool ready() const {return bool(sheet_);}
    const Flight& flight(unsigned slot) const {return flights_[slot];}
    float aftBracket(unsigned slot) const {return livery_[slot].placement.rearExtension;}
    uint16_t detailedOpponentBodies() const {
        uint16_t mask=0;
        if(ready())for(unsigned i=1;i<flights_.size();++i)
            if(flights_[i].visible()&&livery_[i].mount.detailedChassis)mask|=1u<<(i-1);
        return mask;
    }

    bool setLivery(unsigned slot,unsigned driver,unsigned retailCharacter,
                   uint32_t clothing,unsigned vehicle,float seatY,float seatZ,
                   DriverAnimation* animation,const Model* rider,const Model* chassis) {
        const unsigned badgeIndex=driver<24?driver:24+(retailCharacter&1);
        const auto primary=wiiGliderColors(driver,clothing)[0];
        // Only the local Mii can use a custom clothing palette. Opponents
        // can share the textures keyed by stock driver or Mii badge.
        auto& badge=badges_[(slot==0&&driver>=24&&clothing)?26:badgeIndex];
        if(!badge.texture||badge.index!=badgeIndex||badge.color!=primary){
            auto texture=std::make_unique<Texture>();
            if(!texture->load(WiiEmblemPaths[badgeIndex])||texture->gpu.fmt!=GPU_RGBA8||
               texture->gpu.maxLevel!=0)return false;
            // The Wii kart work already contains the emblem and surrounding
            // paint in one opaque image. Do that composition once per RD
            // livery so the GPU samples the finished fabric across the edge.
            auto* texel=static_cast<uint8_t*>(texture->gpu.data);
            const auto bytes=texture->bytes();
            for(unsigned i=0;i<bytes;i+=4){
                const unsigned uncovered=255-texel[i];
                for(unsigned ch=0;ch<3;++ch){
                    const unsigned cloth=(primary>>(8*ch))&255u;
                    texel[i+ch+1]=uint8_t(std::min(255u,texel[i+ch+1]+(cloth*uncovered+127)/255));
                }
                texel[i]=255;
            }
            C3D_TexFlush(&texture->gpu);
            C3D_TexSetWrap(&texture->gpu,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
            badge={std::move(texture),badgeIndex,primary};
        }
        const auto mount=installWing(vehicle,retailCharacter,seatY,seatZ);
        std::array<Bounds,129> envelope;
        unsigned count=animation?animation->forecastGliderBounds(std::span(envelope).first(128),
                                            retailCharacter,vehicle,seatY,seatZ):0;
        if(rider)envelope[count++]={rider->minimum,rider->maximum};
        auto placement=planMast(mount,std::span(envelope.data(),count),vehicle,retailCharacter,seatY,seatZ);
        Vec3 socket=mount.engine;
        if(placement.lowerSocket&&chassis){
            socket.y=lowerEngineSocket(mount.engine,*chassis);
            const float movement=mount.engine.y-socket.y;
            placement.verticalUnit+=movement/(CanopyHingeY-PoleFootY);
        }
        livery_[slot]={badge.texture.get(),mount,placement,socket};
        return true;
    }

    void step(unsigned slot,bool flying,float steering,float speed) {
        flights_[slot].step(flying,steering,speed);
    }

    void draw(Renderer& renderer,unsigned slot,const C3D_Mtx& kart) {
        const auto& state=flights_[slot];
        const auto& art=livery_[slot];
        if(!ready()||!state.visible()||!art.emblem)return;
        const auto& mount=art.mount;
        const auto& placement=art.placement;
        const float aft=placement.rearExtension;
        const Vec3 anchor=art.socket+Vec3{0,placement.rise,-aft};
        if(aft>.1f)drawSleeve(renderer,kart,art.socket,anchor);
        C3D_Mtx root=kart;
        Mtx_Translate(&root,anchor.x,anchor.y,anchor.z,true);
        // Reach and fore-aft rake are installed at their final values.
        // Deployment still fans the wing sideways into the airstream.
        Mtx_Scale(&root,state.width*mount.spanUnit,placement.verticalUnit,mount.spanUnit);
        const float lean=placement.rake/(mount.spanUnit*(CanopyHingeY-PoleFootY));
        for(auto& row:root.r)row.y-=row.z*lean;
        Mtx_Translate(&root,0.f,-PoleFootY,-PoleFootZ,true);
        if(renderer.visible(*pole_,root))
            renderer.draw(*pole_,root,false,bindPole,pole_->textures[0].get());

        if(renderer.visible(*sheet_,root)){
            // The authentic bind weights leave hems on the rigid frame and
            // let only the wing joint's cloth vertices respond to the wind.
            std::array<float,24> palette{1,0,0,0, 0,1,0,0, 0,0,1,0};
            const auto warp=wingDeformation(state.flutter,state.shear);
            std::copy(warp.begin(),warp.end(),palette.begin()+12);
            renderer.setSkinPalette(palette.data(),2,12);
            renderer.draw(*sheet_,root,false,bindFabric,art.emblem);
            renderer.setSkinPalette(nullptr,0,12);
        }
    }

private:
    struct Livery {Texture* emblem=nullptr;InstalledWing mount{};MastPlacement placement{};Vec3 socket{};};
    struct PaintedBadge {std::unique_ptr<Texture> texture;unsigned index=0;uint32_t color=0;};
    std::unique_ptr<Model> pole_,sheet_,sleeve_;
    std::array<PaintedBadge,27> badges_;
    std::array<Livery,12> livery_{};
    std::array<Flight,12> flights_{};

    static float lowerEngineSocket(Vec3 top,const Model& chassis){
        float bottom=top.y;
        for(unsigned i=0;i<chassis.indexCount;i+=3){
            const auto a=chassis.vertices[chassis.indices[i]].position;
            const auto b=chassis.vertices[chassis.indices[i+1]].position-a;
            const auto c=chassis.vertices[chassis.indices[i+2]].position-a;
            const float det=b.x*c.z-c.x*b.z;
            if(std::fabs(det)<.001f)continue;
            const float u=((top.x-a.x)*c.z-(top.z-a.z)*c.x)/det;
            const float v=(b.x*(top.z-a.z)-b.z*(top.x-a.x))/det;
            if(u<0.f||v<0.f||u+v>1.f)continue;
            bottom=std::min(bottom,a.y+u*b.y+v*c.y);
        }
        // Seat the short link inside the physical case instead of opening
        // a gap under the cowl. Leave room under a laid-back skirt.
        return std::min(top.y,std::max(bottom+3.f,top.y-36.f));
    }

    static std::unique_ptr<Model> makeSleeve(){
        auto model=std::make_unique<Model>();
        if(!model->load("models/rd_mk7_glider_pole.gmdl",true))return {};
        unsigned count=0;
        for(unsigned i=0;i<model->indexCount;i+=3){
            const auto* face=model->indices+i;
            if(model->vertices[face[0]].position.y>PoleFootY+.01f&&
               model->vertices[face[1]].position.y>PoleFootY+.01f&&
               model->vertices[face[2]].position.y>PoleFootY+.01f)continue;
            for(unsigned j=0;j<3;++j)model->indices[count++]=face[j];
        }
        if(!count)return {};
        model->indexCount=model->submeshes.front().count=count;
        for(unsigned i=0;i<model->vertexCount;++i){
            auto& p=model->vertices[i].position;
            const float t=std::clamp((p.y-PoleFootY)/(12.66f-PoleFootY),0.f,1.f);
            p.z-=std::lerp(PoleFootZ,-5.25f,t);
            p.y=t;
        }
        model->minimum={-1.f,0.f,-1.f};model->maximum={1.f,1.f,1.f};
        flushGpuData(model->vertices,model->vertexCount*sizeof(Vertex));
        flushGpuData(model->indices,count*sizeof(uint16_t));
        return model;
    }

    void drawSleeve(Renderer& renderer,const C3D_Mtx& kart,Vec3 from,Vec3 to) const {
        const Vec3 span=to-from;
        if(dot(span,span)<.04f)return;
        const Vec3 axis=normalized(span);
        const Vec3 side=normalized(Vec3{1,0,0}-axis*axis.x,{0,0,1})*3.f;
        const Vec3 across=normalized(cross(side,axis))*3.f;
        C3D_Mtx local,world;
        Mtx_Identity(&local);
        local.r[0].x=side.x;local.r[1].x=side.y;local.r[2].x=side.z;
        local.r[0].y=span.x;local.r[1].y=span.y;local.r[2].y=span.z;
        local.r[0].z=across.x;local.r[1].z=across.y;local.r[2].z=across.z;
        local.r[0].w=from.x;local.r[1].w=from.y;local.r[2].w=from.z;
        Mtx_Multiply(&world,&kart,&local);
        if(renderer.visible(*sleeve_,world))
            renderer.draw(*sleeve_,world,false,bindPole,sleeve_->textures[0].get());
    }

    static void bindPole(void* context,std::size_t){
        // Supply the complete combiner state so neither fog nor any
        // character tint leaks from the previous draw onto the metal.
        C3D_TexEnvBufUpdate(C3D_Both,0);
        for(unsigned i=0;i<6;++i)C3D_TexEnvInit(C3D_GetTexEnv(i));
        auto* base=(*static_cast<Texture* const*>(context))->sampledGpu();
        C3D_TexSetWrap(base,GPU_MIRRORED_REPEAT,GPU_MIRRORED_REPEAT);
        C3D_TexBind(0,base);
        // The original spar's alpha controls its specular mask. Unit 2
        // is lm_1, already bound by the same renderer path as the rider.
        auto* surface=C3D_GetTexEnv(0);
        C3D_TexEnvSrc(surface,C3D_RGB,GPU_TEXTURE2,GPU_TEXTURE0,GPU_TEXTURE0);
        C3D_TexEnvOpRgb(surface,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_ALPHA,GPU_TEVOP_RGB_SRC_COLOR);
        C3D_TexEnvFunc(surface,C3D_RGB,GPU_MULTIPLY_ADD);
        finishLighting(1);
    }
    static void bindFabric(void* context,std::size_t) {
        C3D_TexEnvBufUpdate(C3D_Both,0);
        for(unsigned i=0;i<6;++i)C3D_TexEnvInit(C3D_GetTexEnv(i));
        C3D_TexBind(0,(*static_cast<Texture* const*>(context))->sampledGpu());
        auto* sheen=C3D_GetTexEnv(0);
        C3D_TexEnvColor(sheen,0xff808080);
        C3D_TexEnvSrc(sheen,C3D_RGB,GPU_TEXTURE2,GPU_CONSTANT,GPU_TEXTURE0);
        C3D_TexEnvFunc(sheen,C3D_RGB,GPU_MULTIPLY_ADD);
        finishLighting(1);
        C3D_CullFace(GPU_CULL_NONE);
    }
    static void finishLighting(unsigned stage){
        auto* shade=C3D_GetTexEnv(stage);
        C3D_TexEnvSrc(shade,C3D_RGB,GPU_PREVIOUS,GPU_PRIMARY_COLOR);
        C3D_TexEnvFunc(shade,C3D_RGB,GPU_MODULATE);
    }
};
}
