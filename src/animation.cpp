#include <mkw/rd_platform_runtime.hpp>
#include <mkw/driver_look_target.hpp>
#include <mkw/driver_limb_data.hpp>
#include <mkw/driver_look_data.hpp>
#include "mkw/animation.hpp"
#include <mkw/render_metrics.hpp>
#include <mkw/animation_budget.hpp>
#include <mkw/skin_draw_reuse.hpp>
#include <mkw/asset_pack.hpp>
#include "mkw/pose_blend.hpp"
#include <3ds.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <new>
namespace mkw {
// Animation banks are CPU-only. Prefer LINEAR while it has spare capacity,
// but reserve room for GPU resources and allow banks to use the ordinary heap.
void DriverAnimation::reset(){
 if(cockpitIndices_)linearFree(cockpitIndices_);
 cockpitIndices_=nullptr;
 cockpitDrivePose_=cannonSeatPose_=nullptr;wideCockpitStunt_={};cockpitStunt_=false;
 resetLook();cockpitHead_={0,125,0};cockpitControls_={0,50,95};hasLimbs_=false;limbs_={};limbFlags_={};limbEnvelopes_.clear();bodyLook_={};lookCount_=0;lookYaw_=lookPitch_=0;beforeLookPalette_.clear();hasBraids_=braidsRacing_=false;braids_.reset();braidWorld_={1,0,0,0,0,1,0,0,0,0,1,0,1,0,0,0,1,0,0,0,1};effectRootSlot_=-2;effectRootReady_=false;effectRootTracks_={};effectRoot_=previousEffectRoot_={};if(data_){if(dataLinear_)linearFree(data_);else std::free(data_);}data_=nullptr;dataLinear_=true;ready=false;rigidParts_.clear();count_=faceCount_=hairNodeCount_=hairClipCount_=uvClipCount_=0;baseUV_.clear();lastClip_=-1;hasPreviousPose_=false;cachedVertices_=nullptr;cachedSettled_=false;poseBoundsValid_=false;usedMatrices_.fill(false);neutralUv_=nullptr;shared_={};handleDrive_=dash_=shake_=-1;gpu_=false;
 gpuWrite_={};secondGpuWrite_.reset();secondGpuModel_=nullptr;collapseHiddenBones_=false;
}
bool DriverAnimation::gpuSkin(Model& model){
    if(!ready||gpu_||matrices_>Renderer::MaxSkinBones||vertices_!=model.vertexCount)return false;
    if(skinNormals_){
        if(!model.skinBoneIndices)model.skinBoneIndices=static_cast<float*>(linearAlloc(vertices_*sizeof(float)));
        if(!model.skinBoneIndices)return false;
    }
    writeGpuLayout(model,skinNormals_);
    finishGpuSkinning();
    return true;
}
void DriverAnimation::writeGpuLayout(Model& model,bool indexed){
    for(unsigned i=0;i<vertices_;++i){
        const auto& v=source_[i];
        model.vertices[i].position={v.p[0],v.p[1],v.p[2]};
        if(indexed){model.vertices[i].normal={v.n[0],v.n[1],v.n[2]};model.skinBoneIndices[i]=float(v.matrix*3);}
        else model.vertices[i].normal={float(v.matrix*3),0,0};
    }
    if(indexed)flushGpuData(model.skinBoneIndices,vertices_*sizeof(float));
    flushGpuData(model.vertices,vertices_*sizeof(Vertex));
}
void DriverAnimation::finishGpuSkinning(){
    gpuWrite_={};cachedVertices_=nullptr;cachedSettled_=false;
    uvDisjoint_=true;
    for(unsigned i=0;i<shapes_;++i)for(unsigned j=i+1;j<shapes_;++j)
        if(ranges_[i].count&&ranges_[j].count&&ranges_[i].first<ranges_[j].first+ranges_[j].count&&ranges_[j].first<ranges_[i].first+ranges_[i].count)uvDisjoint_=false;
    // A draw before the first apply() still has a pose (the first clip's first frame).
    evaluate(clips_[0],0,0,0.f,0,1.f);poseBoundsValid_=false;
    gpu_=true;
}
bool DriverAnimation::prepareObjectSkinning(Model& model,Model* baked){
    if(!ready||gpu_||rigid()||matrices_>Renderer::MaxSkinBones||vertices_!=model.vertexCount||
       (baked&&(baked==&model||vertices_!=baked->vertexCount)))return false;

    // CPU visibility collapses hidden positions to the origin. A common
    // bone makes complete hidden triangles degenerate on the GPU as well.
    // Keep CPU skinning if a potentially hidden range can cut across a face.
    uint64_t mayHide=0;
    const unsigned stride=matrices_*84+shapes_*4;
    for(unsigned clip=0;clip<count_;++clip)for(unsigned frame=0;frame<clips_[clip].count;++frame){
        const auto* flags=reinterpret_cast<const uint32_t*>(clips_[clip].data+frame*stride+matrices_*84);
        for(unsigned i=0;i<shapes_;++i)if(!flags[i])mayHide|=uint64_t(1)<<i;
    }
    if(mayHide){
        std::vector<uint64_t> domains(vertices_,0);
        for(unsigned i=0;i<shapes_;++i)if(mayHide&(uint64_t(1)<<i)){
            for(unsigned j=ranges_[i].first;j<ranges_[i].first+ranges_[i].count;++j){
                if(domains[j])return false;
                domains[j]=uint64_t(1)<<i;
            }
        }
        const auto wholeTriangles=[&](const Model& mesh){
            for(const auto& sub:mesh.submeshes)for(unsigned i=sub.first;i+2<sub.first+sub.count;i+=3){
                const auto domain=domains[mesh.indices[i]];
                if(domains[mesh.indices[i+1]]!=domain||domains[mesh.indices[i+2]]!=domain)return false;
            }
            return true;
        };
        if(!wholeTriangles(model)||(baked&&!wholeTriangles(*baked)))return false;
    }

    std::unique_ptr<GpuWriteState> second;
    if(baked){
        second.reset(new(std::nothrow) GpuWriteState);
        if(!second)return false;
    }
    const auto lit=[](const Model& mesh){return !mesh.fixedLighting&&!mesh.staticLightingBaked;};
    const bool indexed=lit(model),secondIndexed=baked&&lit(*baked);
    const bool needIndices=indexed&&!model.skinBoneIndices;
    const bool needSecond=secondIndexed&&!baked->skinBoneIndices;
    auto* indices=needIndices?static_cast<float*>(linearAlloc(vertices_*sizeof(float))):nullptr;
    auto* secondIndices=needSecond?static_cast<float*>(linearAlloc(vertices_*sizeof(float))):nullptr;
    if((needIndices&&!indices)||(needSecond&&!secondIndices)){
        if(indices)linearFree(indices);
        if(secondIndices)linearFree(secondIndices);
        return false;
    }
    if(indices)model.skinBoneIndices=indices;
    if(secondIndices)baked->skinBoneIndices=secondIndices;
    writeGpuLayout(model,indexed);
    if(baked)writeGpuLayout(*baked,secondIndexed);
    secondGpuWrite_=std::move(second);
    secondGpuModel_=baked;
    collapseHiddenBones_=mayHide!=0;
    finishGpuSkinning();
    return true;
}
unsigned DriverAnimation::shareDrawVertices(Model& model){
    if(!ready||!gpu_||vertices_!=model.vertexCount)return 0;
    std::vector<uint64_t> domains(vertices_,0);
    for(unsigned i=0;i<shapes_;++i)for(unsigned j=ranges_[i].first;j<ranges_[i].first+ranges_[i].count;++j)domains[j]|=uint64_t(1)<<i;
    const unsigned reused=shareSkinDrawIndices(model.vertices,model.skinBoneIndices,domains.data(),vertices_,model.indices,model.indexCount);
    if(reused)flushGpuData(model.indices,model.indexCount*sizeof(uint16_t));
    return reused;
}
void DriverAnimation::skinNormals(bool on){
    skinNormals_=on;
    if(on||!ready)shared_={};else shared_.build(source_,vertices_);
}
bool DriverAnimation::prepareUnlitSkinning(Model& model){
    skinNormals_=false;
    // reset() can leave source_ pointing into the released bank allocation.
    if(!ready){shared_={};return false;}
    // gpuSkin rejects an already-converted bank; it needs no CPU fallback.
    if(gpu_||gpuSkin(model)){shared_={};return true;}
    skinNormals(false);
    return false;
}
bool DriverAnimation::prepareLitSkinning(Model& model){
    if(model.staticLightingBaked)return prepareUnlitSkinning(model);
    skinNormals(true);
    if(!ready)return false;
    if(gpu_&&model.skinBoneIndices)return true;
    gpu_=false; // An earlier unlit setup must retain normals before lit draws.
    return gpuSkin(model);
}
int DriverAnimation::find(const char* name)const {
    if(!name)return -1;
    // USA808a1bb8 descriptors37..39 prefer the large-trick bank and
    // fall back to sjump_a/b/c. State5 falls back from wait2 to wait.
    const char* preferred=name;
    if(!std::strcmp(name,"sjump_a"))preferred="sjump_la";
    else if(!std::strcmp(name,"sjump_b"))preferred="sjump_lb";
    else if(!std::strcmp(name,"sjump_c"))preferred="sjump_lc";
    for(unsigned i=0;i<count_;++i)if(!std::strcmp(preferred,clips_[i].name))return i;
    if(!std::strcmp(name,"wait2"))name="wait";
    for(unsigned i=0;i<count_;++i)if(!std::strcmp(name,clips_[i].name))return i;
    return -1;
}
int DriverAnimation::face(const char* name)const{if(name)for(unsigned i=0;i<faceCount_;++i)if(!std::strcmp(name,faces_[i].name))return i;return -1;}
bool DriverAnimation::load(const char* path,const Model& model){
    reset();
    // These banks are read by the CPU, never directly by PICA or DSP. Leave
    // LINEAR room for meshes/textures and the race sound cache.
    // Prefer ordinary heap even when early loading has spare LINEAR.
    auto allocateBank=[&](size_t bytes){
        data_=static_cast<uint8_t*>(std::malloc(bytes));
        if(data_){dataLinear_=false;return true;}
        data_=static_cast<uint8_t*>(linearAlloc(bytes));dataLinear_=true;
        return data_!=nullptr;
    };
    // Menu banks come from the open menu.pak; other banks are loose files.
    bool ok=false;size_t size=0;
    if(const long packed=pack::size(path);packed>=0){
        size=size_t(packed);if(size<28||size>12*1024*1024)return false;
        if(!allocateBank(size))return false;
        ok=pack::readInto(path,data_,size);
    }else{
        FILE* f=std::fopen(path,"rb");if(!f)return false;std::fseek(f,0,SEEK_END);long length=std::ftell(f);std::rewind(f);
        if(length<0){std::fclose(f);return false;}size=size_t(length);
        if(size<28||size>12*1024*1024){std::fclose(f);return false;}
        if(!allocateBank(size)){std::fclose(f);return false;}
        ok=std::fread(data_,1,size,f)==size;std::fclose(f);
    }
    auto u32=[](const uint8_t* p){uint32_t v;std::memcpy(&v,p,4);return v;};
    if(!ok||std::memcmp(data_,"DSKM",4)||u32(data_+4)<2||u32(data_+4)>9){reset();return false;}
    vertices_=u32(data_+8);matrices_=u32(data_+12);count_=u32(data_+16);shapes_=u32(data_+20);faceCount_=u32(data_+24);
    if(vertices_!=model.vertexCount||!matrices_||matrices_>128||!count_||count_>64||shapes_>64||faceCount_>64||model.submeshes.size()>64){reset();return false;}
    size_t cursor=28;
    if(u32(data_+4)>=5){
        if(size<32){reset();return false;}
        effectRootSlot_=int32_t(u32(data_+28));cursor=32;
        if(effectRootSlot_<-1||(effectRootSlot_>=0&&unsigned(effectRootSlot_)>=matrices_)){reset();return false;}
    }
    source_=reinterpret_cast<const SourceVertex*>(data_+cursor);cursor+=vertices_*sizeof(SourceVertex);
    ranges_=reinterpret_cast<const Range*>(data_+cursor);cursor+=shapes_*sizeof(Range);
    if(cursor>size){reset();return false;}
    for(unsigned i=0;i<vertices_;++i)if(source_[i].matrix>=matrices_){reset();return false;}
    for(unsigned i=0;i<vertices_;++i){
        const auto& v=source_[i];Vec3 p{v.p[0],v.p[1],v.p[2]};
        if(!usedMatrices_[v.matrix]){sourceBounds_[v.matrix]={p,p};usedMatrices_[v.matrix]=true;}
        else sourceBounds_[v.matrix].include(p);
    }
    for(unsigned i=0;i<shapes_;++i)if(ranges_[i].first>vertices_||ranges_[i].count>vertices_-ranges_[i].first){reset();return false;}
    for(unsigned bank=0;bank<2;++bank)for(unsigned i=0;i<(bank?faceCount_:count_);++i){
        if(cursor+44>size){reset();return false;}auto& c=(bank?faces_:clips_)[i];std::memcpy(c.name,data_+cursor,32);c.name[31]=0;
        c.duration=u32(data_+cursor+32);c.loop=u32(data_+cursor+36);c.count=u32(data_+cursor+40);cursor+=44;c.data=data_+cursor;
        if(!c.count||c.count>2000||c.duration!=c.count){reset();return false;}
        cursor+=size_t(c.count)*(bank?shapes_*4:matrices_*84+shapes_*4);if(cursor>size){reset();return false;}
    }
    if(u32(data_+4)>=3){
        if(cursor+12>size||std::memcmp(data_+cursor,"HLOC",4)){reset();return false;}
        hairNodeCount_=u32(data_+cursor+4);hairClipCount_=u32(data_+cursor+8);cursor+=12;
        if((!hairNodeCount_!=!hairClipCount_)||hairNodeCount_>hairNodes_.size()||hairClipCount_>hairClips_.size()||cursor+hairNodeCount_*8>size){reset();return false;}
        for(unsigned i=0;i<hairNodeCount_;++i){
            auto& n=hairNodes_[i];n.matrix=u32(data_+cursor);n.parent=u32(data_+cursor+4);cursor+=8;
            if(n.matrix>=matrices_||n.parent>=matrices_||n.matrix==n.parent){reset();return false;}
            for(unsigned j=0;j<i;++j)if(hairNodes_[j].matrix==n.matrix||hairNodes_[j].parent==n.matrix){reset();return false;}
        }
        for(unsigned i=0;i<hairClipCount_;++i){
            if(cursor+44>size){reset();return false;}auto& h=hairClips_[i];auto& c=h.clip;
            std::memcpy(c.name,data_+cursor,32);c.name[31]=0;c.duration=u32(data_+cursor+32);c.loop=u32(data_+cursor+36);c.count=u32(data_+cursor+40);cursor+=44;
            if(!c.count||c.count>2000||c.duration!=c.count){reset();return false;}
            h.inverseRest=reinterpret_cast<const float*>(data_+cursor);cursor+=hairNodeCount_*84;
            c.data=data_+cursor;cursor+=size_t(c.count)*hairNodeCount_*84;if(cursor>size){reset();return false;}
        }
    }
    if(u32(data_+4)>=4){
        if(cursor+8>size||std::memcmp(data_+cursor,"UVAN",4)){reset();return false;}
        uvClipCount_=u32(data_+cursor+4);cursor+=8;
        if(uvClipCount_>uvClips_.size()){reset();return false;}
        for(unsigned i=0;i<uvClipCount_;++i){
            if(cursor+44>size){reset();return false;}auto& c=uvClips_[i];
            std::memcpy(c.name,data_+cursor,32);c.name[31]=0;
            c.duration=u32(data_+cursor+32);c.loop=u32(data_+cursor+36);c.count=u32(data_+cursor+40);cursor+=44;c.data=data_+cursor;
            if(!c.count||c.count>2000||c.duration!=c.count){reset();return false;}
            cursor+=size_t(c.count)*shapes_*24;if(cursor>size){reset();return false;}
        }
        baseUV_.resize(vertices_);
        for(unsigned i=0;i<vertices_;++i)baseUV_[i]={model.vertices[i].uv[0],model.vertices[i].uv[1]};
    }
    if(u32(data_+4)>=5&&effectRootSlot_==-1){
        if(cursor+8>size||std::memcmp(data_+cursor,"ROOT",4)||u32(data_+cursor+4)!=count_){reset();return false;}
        cursor+=8;
        for(unsigned i=0;i<count_;++i){
            const size_t bytes=size_t(clips_[i].count)*12;
            if(cursor>size||bytes>size-cursor){reset();return false;}
            effectRootTracks_[i]=reinterpret_cast<const float*>(data_+cursor);
            for(unsigned j=0;j<clips_[i].count*3;++j)if(!std::isfinite(effectRootTracks_[i][j])){reset();return false;}
            cursor+=bytes;
        }
    }
    if(u32(data_+4)==6||(u32(data_+4)>=7&&cursor+4<=size&&!std::memcmp(data_+cursor,"BRAD",4))){
        if(cursor+32>size||std::memcmp(data_+cursor,"BRAD",4)){reset();return false;}
        braidHead_=u32(data_+cursor+4);
        if(braidHead_>=matrices_){reset();return false;}
        for(unsigned i=0;i<6;++i){
            braidSlots_[i]=u32(data_+cursor+8+i*4);
            if(braidSlots_[i]>=matrices_||braidSlots_[i]==braidHead_){reset();return false;}
            for(unsigned j=0;j<i;++j)if(braidSlots_[j]==braidSlots_[i]){reset();return false;}
        }
        cursor+=32;hasBraids_=true;
    }
    if(u32(data_+4)>=7){
        if(cursor+12>size||std::memcmp(data_+cursor,"LOOK",4)){reset();return false;}
        lookHead_=u32(data_+cursor+4);lookCount_=u32(data_+cursor+8);cursor+=12;
        const bool headless=u32(data_+4)>=9&&!lookCount_&&lookHead_==0xffffffff;
        if(!headless&&(lookHead_>=matrices_||!lookCount_||lookCount_>matrices_||cursor+lookCount_*4>size)){reset();return false;}
        bool hasHead=false;
        for(unsigned i=0;i<lookCount_;++i){
            const unsigned slot=u32(data_+cursor);cursor+=4;
            if(slot>=matrices_){reset();return false;}
            for(unsigned j=0;j<i;++j)if(lookSlots_[j]==slot){reset();return false;}
            lookSlots_[i]=slot;hasHead|=slot==lookHead_;
        }
        if(!hasHead&&!headless){reset();return false;}
        beforeLookPalette_.resize(matrices_*21);
    }
    if(u32(data_+4)>=8){
        if(cursor+4>size||std::memcmp(data_+cursor,"BODY",4)){reset();return false;}cursor+=4;
        for(auto& body:bodyLook_){
            if(cursor+8>size){reset();return false;}
            body.joint=u32(data_+cursor);body.count=u32(data_+cursor+4);cursor+=8;
            if(body.joint>=matrices_||!body.count||body.count>matrices_||cursor+body.count*4>size){reset();return false;}
            bool hasJoint=false;
            for(unsigned i=0;i<body.count;++i){
                const unsigned slot=u32(data_+cursor);cursor+=4;
                if(slot>=matrices_){reset();return false;}
                for(unsigned j=0;j<i;++j)if(body.slots[j]==slot){reset();return false;}
                body.slots[i]=slot;hasJoint|=slot==body.joint;
            }
            if(!hasJoint){reset();return false;}
        }
    }
    if(u32(data_+4)>=9){
        static_assert(sizeof(LimbWeight)==92);
        if(cursor+60>size||std::memcmp(data_+cursor,"LIMB",4)){reset();return false;}
        cursor+=4;limbs_.owners.fill(255);
        for(auto& joint:limbs_.joints){
            const unsigned slot=u32(data_+cursor);cursor+=4;
            if(slot>=matrices_&&slot!=255){reset();return false;}
            joint=uint8_t(slot);
        }
        const unsigned nodes=u32(data_+cursor),envelopes=u32(data_+cursor+4);cursor+=8;
        if(nodes>matrices_||envelopes>matrices_||cursor+nodes*8>size){reset();return false;}
        std::array<bool,128> written{};
        for(unsigned i=0;i<nodes;++i){
            const unsigned slot=u32(data_+cursor),owner=u32(data_+cursor+4);cursor+=8;
            if(slot>=matrices_||written[slot]||(owner>=12&&owner!=255)){reset();return false;}
            written[slot]=true;limbs_.owners[slot]=uint8_t(owner);
        }
        const auto rawNodes=written;
        for(unsigned i=0;i<limbs_.joints.size();++i){
            const unsigned slot=limbs_.joints[i];
            if(slot!=255&&(!rawNodes[slot]||limbs_.owners[slot]!=i)){reset();return false;}
        }
        for(unsigned i=0;i<envelopes;++i){
            if(cursor+8>size){reset();return false;}
            const unsigned slot=u32(data_+cursor),count=u32(data_+cursor+4);cursor+=8;
            if(slot>=matrices_||written[slot]||!count||count>128||count*sizeof(LimbWeight)>size-cursor){reset();return false;}
            written[slot]=true;
            const auto* weights=reinterpret_cast<const LimbWeight*>(data_+cursor);
            float sum=0;
            for(unsigned j=0;j<count;++j){
                const auto& w=weights[j];
                if(w.joint>=matrices_||!rawNodes[w.joint]||!std::isfinite(w.weight)||w.weight<0){reset();return false;}
                for(float value:w.inverse)if(!std::isfinite(value)){reset();return false;}
                sum+=w.weight;
            }
            if(std::fabs(sum-1)>1.e-4f){reset();return false;}
            limbEnvelopes_.push_back({slot,count,weights});cursor+=count*sizeof(LimbWeight);
        }
        if(cursor+12>size||std::memcmp(data_+cursor,"LEND",4)){reset();return false;}
        std::memcpy(kneePlane_.data(),data_+cursor+4,8);cursor+=12;
        for(float plane:kneePlane_)if(!std::isfinite(plane)){reset();return false;}
        hasLimbs_=true;
        classifyLimbClips(path);
    }
    if(cursor!=size){reset();return false;}
    for(unsigned i=0;i<model.submeshes.size();++i)baseTextures_[i]=model.submeshes[i].texture;
    handleDrive_=find("handle_drive");dash_=find("dash");shake_=find("shake");
    return ready=true;
}
namespace {
// Row-major affine/normal pair. Keeping the normal transform separate also
// preserves interpolation behavior of existing DSKM2 palettes.
void multiplyPair(float* out,const float* a,const float* b){
    float r[21];
    for(unsigned row=0;row<3;++row){
        for(unsigned col=0;col<3;++col)r[row*4+col]=a[row*4]*b[col]+a[row*4+1]*b[4+col]+a[row*4+2]*b[8+col];
        r[row*4+3]=a[row*4]*b[3]+a[row*4+1]*b[7]+a[row*4+2]*b[11]+a[row*4+3];
        for(unsigned col=0;col<3;++col)r[12+row*3+col]=a[12+row*3]*b[12+col]+a[13+row*3]*b[15+col]+a[14+row*3]*b[18+col];
    }
    std::memcpy(out,r,sizeof r);
}
bool inverse3(float* out,const float* m,unsigned stride){
    const float a=m[0],b=m[1],c=m[2],d=m[stride],e=m[stride+1],f=m[stride+2],g=m[2*stride],h=m[2*stride+1],i=m[2*stride+2];
    const float determinant=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g);
    if(!std::isfinite(determinant)||std::fabs(determinant)<1e-7f)return false;
    const float scale=1.f/determinant;
    const float r[]={e*i-f*h,c*h-b*i,b*f-c*e,f*g-d*i,a*i-c*g,c*d-a*f,d*h-e*g,b*g-a*h,a*e-b*d};
    for(unsigned j=0;j<9;++j)out[j]=r[j]*scale;
    return true;
}
bool inversePair(float* out,const float* m){
    float linear[9];if(!inverse3(linear,m,4)||!inverse3(out+12,m+12,3))return false;
    for(unsigned row=0;row<3;++row){
        for(unsigned col=0;col<3;++col)out[row*4+col]=linear[row*3+col];
        out[row*4+3]=-linear[row*3]*m[3]-linear[row*3+1]*m[7]-linear[row*3+2]*m[11];
    }
    return true;
}
}
namespace {
#include <mkw/rd_cannon_motion.inc>

constexpr float cannonSeatPitch=1.57079632679f;

float easeCannonPose(float t){
    return t*t*(3.f-2.f*t);
}

Vec3 jointPosition(const float* pose){
    return {pose[3],pose[7],pose[11]};
}

float cannonTransitionWeight(bool flying,float blend,float settle){
    if(flying)
        return easeCannonPose(std::min(4.f*blend,1.f))*
            (1.f-easeCannonPose(std::max(2.f*blend-1.f,0.f)));
    return easeCannonPose(std::min(3.f*blend,1.f))*(1.f-settle);
}

Vec3 clearCannonElbow(Vec3 shoulder,Vec3 elbow,Vec3 wrist,Vec3 outside,float weight){
    const Vec3 axis=normalized(wrist-shoulder);
    const Vec3 centre=shoulder+axis*dot(elbow-shoulder,axis);
    const Vec3 bend=elbow-centre;
    const Vec3 pole=outside-axis*dot(outside,axis);
    if(dot(pole,pole)<1.e-8f)return elbow;
    // Rotate around the shoulder-to-wrist axis. The hand and both segment
    // lengths stay fixed while the elbow passes around the torso.
    const float angle=std::atan2(dot(axis,cross(bend,pole)),dot(bend,pole))*weight;
    return centre+bend*std::cos(angle)+cross(axis,bend)*std::sin(angle);
}

std::array<float,21> pitchSeatedPose(float angle,Vec3 from,Vec3 to){
    const float c=std::cos(angle),s=std::sin(angle);
    return {
        1,0,0,to.x-from.x,
        0,c,-s,to.y-c*from.y+s*from.z,
        0,s,c,to.z-s*from.y-c*from.z,
        1,0,0,0,c,-s,0,s,c
    };
}

// The two kart-only poses between the authored bike jump and normal drive.
enum class CannonTransitionKey { Tucked, AboveSeat };

void makeCannonKey(float* out,const float* seat,unsigned joints,const DriverLimbBinding& limbs,
                   unsigned pelvis,float lift,CannonTransitionKey key){
    const bool tucked=key==CannonTransitionKey::Tucked;
    constexpr float radians=cannonSeatPitch/90.f;
    const float pitch=tucked?cannonSeatPitch:55.f*radians;
    const float thighPitch=(tucked?-102.f:-25.f)*radians;
    const float shinPitch=(tucked?-207.f:-115.f)*radians;
    const Vec3 pivot=jointPosition(seat+pelvis*21);
    const Vec3 height{0,lift*(tucked?.75f:.45f),lift*(tucked?.10f:.12f)};
    const auto turn=pitchSeatedPose(pitch,pivot,pivot+height);
    std::array<float,21> legs[6];
    bool valid[6]{};
    for(unsigned base=6;base<12;base+=3){
        if(limbs.joints[base]==255||limbs.joints[base+1]==255||limbs.joints[base+2]==255)continue;
        const auto joint=[&](unsigned index){return jointPosition(seat+limbs.joints[base+index]*21);};
        const Vec3 hip=joint(0);
        const Vec3 offset=hip-pivot;
        Vec3 point=pivot+height+Vec3{
            offset.x,std::cos(pitch)*offset.y-std::sin(pitch)*offset.z,
            std::sin(pitch)*offset.y+std::cos(pitch)*offset.z};
        for(unsigned bone=0;bone<3;++bone){
            const Vec3 origin=joint(bone);
            const unsigned index=base+bone-6;
            if(bone==2){
                // Ankle +X runs from heel to toe on the driver rig. Aim it
                // slightly down from vehicle forward in both transition keys.
                const float* ankle=seat+limbs.joints[base+2]*21;
                const float toePitch=std::atan2(ankle[4],ankle[8]);
                legs[index]=pitchSeatedPose(toePitch+10.f*radians,origin,point);
            }else{
                const Vec3 limb=joint(bone+1)-origin;
                const float angle=bone==0?thighPitch:shinPitch;
                const float radius=std::hypot(limb.y,limb.z);
                legs[index]=pitchSeatedPose(std::atan2(limb.y,limb.z)-angle,origin,point);
                point+=Vec3{limb.x,radius*std::sin(angle),radius*std::cos(angle)};
            }
            valid[index]=true;
        }
    }
    for(unsigned slot=0;slot<joints;++slot){
        const unsigned owner=limbs.owners[slot];
        const auto& transform=(owner>=6&&owner<12&&valid[owner-6])?legs[owner-6]:turn;
        multiplyPair(out+slot*21,transform.data(),seat+slot*21);
    }
}

// Both endpoint palettes are in vehicle space. Reconstruct the knees and
// ankles from segment lengths and sagittal angles so the passage between the
// legs-out and tucked poses follows an arc behind the pelvis.
void mixCannonPose(float* out,const float* flight,const float* tuck,unsigned joints,
                   const DriverLimbBinding& limbs,float blend,bool airborne){
    constexpr float pi=2.f*cannonSeatPitch;
    struct LegSegment {
        std::array<float,21> flightTurn{},tuckTurn{};
        bool valid=false;
    };
    LegSegment segments[6];
    for(unsigned base=6;base<12;base+=3){
        if(limbs.joints[base]==255||limbs.joints[base+1]==255||limbs.joints[base+2]==255)continue;
        const auto joint=[&](const float* palette,unsigned index){
            return jointPosition(palette+limbs.joints[base+index]*21);
        };
        Vec3 point=lerp(joint(flight,0),joint(tuck,0),blend);
        float flightPitch=0.f,tuckPitch=0.f,pitch=0.f;
        for(unsigned bone=0;bone<3;++bone){
            Vec3 a{},b{};
            float side=0.f,radius=0.f;
            if(bone<2){
                a=joint(flight,bone+1)-joint(flight,bone);
                b=joint(tuck,bone+1)-joint(tuck,bone);
                const float az=std::atan2(a.y,a.z),bz=std::atan2(b.y,b.z);
                if(bone==0){
                    // Unwrap via the rear of the vehicle, clear of the torso.
                    flightPitch=airborne&&az>0.f?az-2.f*pi:az;
                    tuckPitch=bz;
                }else{
                    // Preserve the signed knee bend during the thigh swing.
                    flightPitch+=std::remainder(az-flightPitch,2.f*pi);
                    tuckPitch+=std::remainder(bz-tuckPitch,2.f*pi);
                }
                pitch=flightPitch+(tuckPitch-flightPitch)*blend;
                side=a.x+(b.x-a.x)*blend;
                const float span=length(a)+(length(b)-length(a))*blend;
                radius=std::sqrt(std::max(0.f,span*span-side*side));
            }
            auto& segment=segments[base+bone-6];
            segment.flightTurn=pitchSeatedPose(bone<2?flightPitch-pitch:0.f,joint(flight,bone),point);
            segment.tuckTurn=pitchSeatedPose(bone<2?tuckPitch-pitch:0.f,joint(tuck,bone),point);
            segment.valid=true;
            point+=Vec3{side,std::sin(pitch)*radius,std::cos(pitch)*radius};
        }
    }
    for(unsigned slot=0;slot<joints;++slot){
        float* target=out+slot*21;
        const float* a=flight+slot*21;
        const float* b=tuck+slot*21;
        const unsigned owner=limbs.owners[slot];
        if(owner>=6&&owner<12&&segments[owner-6].valid){
            const auto& segment=segments[owner-6];
            float from[21],to[21];
            multiplyPair(from,segment.flightTurn.data(),a);
            multiplyPair(to,segment.tuckTurn.data(),b);
            blendPosePair(target,from,to,blend);
        }else{
            float pose[21];
            blendPosePair(pose,a,b,blend);
            std::copy_n(pose,21,target);
        }
    }
}

bool playCannonPose(float* palette,unsigned joints,const DriverLimbBinding& limbs,unsigned pelvis,
                    float frame,const float* previous,float blend){
    const unsigned character=limbs.character,vehicle=limbs.vehicle;
    if(frame<0.f||vehicle>=18||character>=std::size(CannonMotionByKart))return false;
    const auto bank=CannonMotionByKart[character][vehicle/3];
    if(bank>=std::size(CannonMotionTracks))return false;
    const auto& track=CannonMotionTracks[bank];
    if(joints!=track.joints)return false;

    std::array<float,128*21> key;
    const auto* first=track.frames+pelvis*12;
    const float lift=std::max(0.f,first[7]/64.f-palette[pelvis*21+7])*.62f;
    if(blend<=.25f){
        makeCannonKey(key.data(),palette,joints,limbs,pelvis,lift,CannonTransitionKey::AboveSeat);
        mixCannonPose(palette,previous?previous:palette,key.data(),joints,limbs,easeCannonPose(blend*4.f),false);
        return true;
    }
    if(blend<=.5f){
        makeCannonKey(key.data(),palette,joints,limbs,pelvis,lift,CannonTransitionKey::AboveSeat);
        makeCannonKey(palette,palette,joints,limbs,pelvis,lift,CannonTransitionKey::Tucked);
        mixCannonPose(palette,key.data(),palette,joints,limbs,easeCannonPose(blend*4.f-1.f),false);
        return true;
    }

    if(blend<1.f)
        makeCannonKey(key.data(),palette,joints,limbs,pelvis,lift,CannonTransitionKey::Tucked);
    const auto* packed=track.frames+(unsigned(frame)%track.framesCount)*joints*12;
    for(unsigned slot=0;slot<joints;++slot){
        float* out=palette+slot*21;
        for(unsigned i=0;i<12;++i)out[i]=packed[slot*12+i]*(i%4==3?1.f/64.f:1.f/8192.f);
        float inverse[9];
        if(inverse3(inverse,out,4))
            for(unsigned row=0;row<3;++row)
                for(unsigned col=0;col<3;++col)out[12+row*3+col]=inverse[col*3+row];
    }
    if(blend<1.f)
        mixCannonPose(palette,palette,key.data(),joints,limbs,1.f-easeCannonPose(blend*2.f-1.f),true);
    return true;
}
}

bool DriverAnimation::headTop(const C3D_Mtx& seated,Vec3& world) const {
    C3D_Mtx pivot;
    if(!headTransform(pivot))return false;
    const Vec3 head{pivot.r[0].w,pivot.r[1].w,pivot.r[2].w};
    const auto component=[&](unsigned axis){
        const auto& row=seated.r[axis];
        return row.w+dot({row.x,row.y,row.z},head);
    };
    world={component(0),component(1),component(2)};
    bool hasMesh=false;
    const Vec3 vertical{seated.r[1].x,seated.r[1].y,seated.r[1].z};
    for(unsigned i=0;i<lookCount_;++i){
        const unsigned slot=lookSlots_[i];
        if(!usedMatrices_[slot])continue;
        const float* joint=palette_.data()+slot*21;
        const Vec3 direction{
            dot(vertical,{joint[0],joint[4],joint[8]}),
            dot(vertical,{joint[1],joint[5],joint[9]}),
            dot(vertical,{joint[2],joint[6],joint[10]})};
        const auto& bounds=sourceBounds_[slot];
        const Vec3 high{direction.x>0?bounds.maximum.x:bounds.minimum.x,
            direction.y>0?bounds.maximum.y:bounds.minimum.y,
            direction.z>0?bounds.maximum.z:bounds.minimum.z};
        const float y=seated.r[1].w+dot(vertical,{joint[3],joint[7],joint[11]})+dot(direction,high);
        world.y=std::max(world.y,y);
        hasMesh=true;
    }
    if(!hasMesh)world.y+=42.f*length(vertical);
    return true;
}

uint8_t DriverAnimation::cockpitTrickMask(bool bike) const {
    if(!ready||!lookCount_||lookHead_>=matrices_)return 0;
    constexpr const char* names[]{"sjump_a","sjump_b","sjump_c","sjump_sa","sjump_sb","sjump_sc"};
    uint8_t mask=0;
    const unsigned stride=matrices_*84+shapes_*4;
    const int neutral=find("drive");
    if(neutral<0)return 0;
    const auto& drive=clips_[neutral];
    const float* reference=reinterpret_cast<const float*>(drive.data+std::min(15u,drive.count-1)*stride)+lookHead_*21;
    const Vec3 neutralUp=normalized({reference[1],reference[5],reference[9]},{0,1,0});
    for(unsigned i=0;i<std::size(names);++i){
        const int index=find(driverVehicleClipName(names[i],bike));
        if(index<0)continue;
        const auto& clip=clips_[index];
        bool seated=true;
        for(unsigned f=0;seated&&f<clip.count;++f){
            const float* joint=reinterpret_cast<const float*>(clip.data+f*stride)+lookHead_*21;
            const auto up=normalized({joint[1],joint[5],joint[9]},{0,1,0});
            seated=std::fabs(joint[3]-reference[3])<=27.f&&
                std::fabs(joint[7]-reference[7])<=27.f&&
                std::fabs(joint[11]-reference[11])<=43.f&&dot(up,neutralUp)>.58f;
        }
        if(seated)mask|=uint8_t(1u<<i);
    }
    return mask;
}

static bool wideCockpitHeadMotion(const float* reference,const float* head){
    const Vec3 delta{head[3]-reference[3],head[7]-reference[7],head[11]-reference[11]};
    if(dot(delta,delta)>42.f*42.f)return true;
    for(unsigned axis:{1u,2u}){
        const auto direction=[axis](const float* pose){
            return normalized({pose[axis],pose[4+axis],pose[8+axis]});
        };
        if(dot(direction(reference),direction(head))<.78f)return true;
    }
    return false;
}

static void attenuateCockpitPose(float* out,const float* rest,const float* previousA,const float* previousB,
        const float* nextA,const float* nextB,float fractional){
    float smooth[21];
    for(unsigned i=0;i<21;++i){
        const float before=previousA[i]+(previousB[i]-previousA[i])*fractional;
        const float after=nextA[i]+(nextB[i]-nextA[i])*fractional;
        smooth[i]=out[i]*.68f+(before+after)*.16f;
    }
    blendPosePair(out,rest,smooth,.60f);
}

void DriverAnimation::prepareCockpit(const Model& model,bool armsOnly) {
    if(!ready||vertices_!=model.vertexCount||!model.indexCount||cockpitIndices_||(armsOnly&&!hasLimbs_))return;
    const int drive=find("drive");
    if(drive>=0&&lookCount_&&lookHead_<matrices_){
        const unsigned stride=matrices_*84+shapes_*4;
        const auto& seat=clips_[drive];
        cockpitDrivePose_=reinterpret_cast<const float*>(seat.data+std::min(15u,seat.count-1)*stride);
        const float* reference=cockpitDrivePose_+lookHead_*21;
        for(unsigned i=0;i<count_;++i){
            const auto& clip=clips_[i];
            if(std::strncmp(clip.name,"sjump_",6))continue;
            for(unsigned f=0;f<clip.count;++f){
                const auto* head=reinterpret_cast<const float*>(clip.data+f*stride)+lookHead_*21;
                if(wideCockpitHeadMotion(reference,head)){wideCockpitStunt_[i]=true;break;}
            }
        }
    }
    cockpitIndices_=static_cast<uint16_t*>(linearAlloc(model.indexCount*sizeof(uint16_t)));
    if(!cockpitIndices_)return;

    std::array<bool,128> head{},arm{};
    for(unsigned i=0;i<lookCount_;++i)head[lookSlots_[i]]=true;
    if(armsOnly){
        for(unsigned slot=0;slot<matrices_;++slot)arm[slot]=limbs_.owners[slot]<6;
        for(const auto& envelope:limbEnvelopes_){
            arm[envelope.joint]=std::all_of(envelope.weights,envelope.weights+envelope.count,
                [&](const LimbWeight& weight){return arm[weight.joint];});
        }
    }

    // Weld only vertices around the neutral head joint. The head and the
    // shirt can have different skin slots or UVs at the same collar point.
    std::vector<uint16_t> collarKeys;
    std::vector<std::array<int,3>> collarPositions;
    if(!armsOnly&&cockpitDrivePose_){
        const auto* pose=cockpitDrivePose_;
        const float* face=pose+lookHead_*21;
        const Vec3 neck{face[3],face[7],face[11]};
        collarKeys.resize(vertices_);
        for(unsigned i=0;i<vertices_;++i){
            const auto& v=source_[i];
            const auto* joint=pose+v.matrix*21;
            const Vec3 p{v.p[0],v.p[1],v.p[2]};
            const Vec3 local{
                joint[3]+dot({joint[0],joint[1],joint[2]},p)-neck.x,
                joint[7]+dot({joint[4],joint[5],joint[6]},p)-neck.y,
                joint[11]+dot({joint[8],joint[9],joint[10]},p)-neck.z};
            if(std::abs(local.x)>30.f||local.y< -25.f||local.y>14.f||std::abs(local.z)>24.f)continue;
            const std::array<int,3> key{int(std::lround(local.x*10)),int(std::lround(local.y*10)),int(std::lround(local.z*10))};
            const auto found=std::find(collarPositions.begin(),collarPositions.end(),key);
            collarKeys[i]=uint16_t(found-collarPositions.begin()+1);
            if(found==collarPositions.end())collarPositions.push_back(key);
        }
    }
    struct Edge {
        uint16_t low,high,from=0,to=0;
        unsigned kept=0,hidden=0,mesh=0;
        bool used=false;
    };
    std::vector<Edge> collarEdges;
    const auto rememberEdge=[&](uint16_t from,uint16_t to,bool keep,unsigned mesh){
        const auto a=collarKeys[from],b=collarKeys[to];
        if(!a||!b||a==b)return;
        const auto [low,high]=std::minmax(a,b);
        auto edge=std::find_if(collarEdges.begin(),collarEdges.end(),
            [&](const Edge& e){return e.low==low&&e.high==high;});
        if(edge==collarEdges.end()){
            collarEdges.push_back({low,high});
            edge=collarEdges.end()-1;
        }
        if(keep){
            ++edge->kept;
            edge->from=from;edge->to=to;edge->mesh=mesh;
        }else ++edge->hidden;
    };
    for(unsigned i=0;i<model.submeshes.size();++i){
        const auto& mesh=model.submeshes[i];
        auto* output=cockpitIndices_+mesh.first;
        unsigned count=0;
        for(unsigned j=mesh.first;j+2<mesh.first+mesh.count;j+=3){
            const auto* tri=model.indices+j;
            const auto allowed=[&](uint16_t vertex){
                const auto slot=source_[vertex].matrix;
                return armsOnly?arm[slot]:!head[slot];
            };
            const bool keep=allowed(tri[0])&&allowed(tri[1])&&allowed(tri[2]);
            if(!collarKeys.empty())for(unsigned k=0;k<3;++k)
                rememberEdge(tri[k],tri[(k+1)%3],keep,i);
            if(!keep)continue;
            std::copy_n(tri,3,output+count);
            count+=3;
        }
        cockpitCounts_[i]=count;
    }
    // Cap a closed seam where the omitted head met the visible collar.
    // Wind opposite the body's boundary and reuse its animated vertices.
    const auto seam=[](const Edge& e){return e.kept==1&&e.hidden==1;};
    for(auto& first:collarEdges){
        if(first.used||!seam(first))continue;
        std::array<uint16_t,16> rim{};
        unsigned size=0;
        bool closed=false;
        auto* edge=&first;
        while(edge&&size<rim.size()&&!edge->used){
            edge->used=true;
            rim[size++]=edge->from;
            const auto next=collarKeys[edge->to];
            if(next==collarKeys[first.from]){closed=true;break;}
            const auto found=std::find_if(collarEdges.begin(),collarEdges.end(),
                [&](const Edge& e){return !e.used&&e.mesh==first.mesh&&seam(e)&&collarKeys[e.from]==next;});
            edge=found==collarEdges.end()?nullptr:&*found;
        }
        if(!closed||size<3)continue;
        const auto& mesh=model.submeshes[first.mesh];
        auto& count=cockpitCounts_[first.mesh];
        if(count+3*(size-2)>mesh.count)continue;
        auto* output=cockpitIndices_+mesh.first;
        for(unsigned i=1;i+1<size;++i){
            output[count++]=rim[0];
            output[count++]=rim[i+1];
            output[count++]=rim[i];
        }
    }
    flushGpuData(cockpitIndices_,model.indexCount*sizeof(uint16_t));
}

void DriverAnimation::classifyLimbClips(const char* path){
    const auto* option=driverLimbOptions(path);
    if(!option){hasLimbs_=false;return;}
    limbs_.character=option->character;limbs_.vehicle=option->vehicle;
    limbs_.hands=option->hands;limbs_.feet=option->feet;
    const char* names[]={"drive","dash","drift_l","drift_r","wheelie","wait2","back","wait",
        "1st","good","bad",nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,
        "gut","throw_f","throw_f_ed","throw_b","fire_f","fire_b","damage","jump_ed","sjump_ed",
        "jump_st","sjump_st","sjump_sa","sjump_sb","sjump_sc","sjump_ma","sjump_mb","sjump_mc",
        "sjump_a","sjump_b","sjump_c","jump"};
    const int driving=find("drive");
    if(driving<0){hasLimbs_=false;return;}
    const unsigned stride=matrices_*84+shapes_*4;
    const auto& drive=clips_[driving];
    const auto* reference=reinterpret_cast<const float*>(drive.data+std::min(15u,drive.count-1)*stride);
    // The neutral driving clip provides the seat anchor.
    cannonSeatPose_=reference;
    if(lookCount_&&lookHead_<matrices_){
        const float* face=reference+lookHead_*21;
        cockpitHead_={face[3],face[7]+20.f,face[11]+8.f};
    }
    const unsigned leftWrist=limbs_.joints[2],rightWrist=limbs_.joints[5];
    if(leftWrist<matrices_&&rightWrist<matrices_){
        const float* left=reference+leftWrist*21;
        const float* right=reference+rightWrist*21;
        const Vec3 controls{(left[3]+right[3])*.5f,(left[7]+right[7])*.5f,
                            (left[11]+right[11])*.5f};
        if(controls.z>cockpitHead_.z+20.f)cockpitControls_=controls;
    }
    for(unsigned side=0;side<2;++side){
        const unsigned wrist=limbs_.joints[side*3+2];
        if(wrist!=255)std::copy_n(reference+wrist*21,21,cannonGrip_[side].begin());
        const unsigned hip=limbs_.joints[6+side*3];
        if(hip!=255)cannonHipHeight_[side]=reference[hip*21+7];
    }
    footRadius_=10;
    const unsigned leftAnkle=limbs_.joints[8];
    if(limbs_.feet&&leftAnkle!=255){
        // Driver+660 = inverse(original foot attachment) * neutral ankle.
        // USA807c5ef0 uses its absolute local Y as the foot sphere radius.
        constexpr float radians=3.14159265358979323846f/180.f;
        const float x=option->footRotation[0]*radians,y=option->footRotation[1]*radians,z=option->footRotation[2]*radians;
        const float sx=std::sin(x),cx=std::cos(x),sy=std::sin(y),cy=std::cos(y),sz=std::sin(z),cz=std::cos(z);
        const Vec3 up{sx*sy*cz-cx*sz,sx*sy*sz+cx*cz,sx*cy};
        const float* ankle=reference+leftAnkle*21;
        const Vec3 relative{ankle[3]-option->footPosition[0],ankle[7]+option->seatY-option->footPosition[1],
            ankle[11]+option->seatZ-option->footPosition[2]};
        footRadius_=std::fabs(dot(relative,up));
    }
    for(unsigned state=0;state<limbFlags_.size();++state){
        uint8_t flags=originalDriverLimbFlags(state,limbs_.character,limbs_.vehicle);
        const bool kartCannon=state==40&&limbs_.vehicle<18;
        const int clip=kartCannon?driving:names[state]?find(names[state]):-1;
        if(kartCannon)flags=3u;
        if(clip<0){limbFlags_[state]=0;continue;}
        if(flags&64){
            for(unsigned limb=0;limb<4;++limb){
                const unsigned mask=limb<2?1u<<limb:(1u<<limb)|(1u<<(limb+2));
                const unsigned slot=limbs_.joints[limb*3+2];
                if((flags&mask)||slot==255)continue;
                const float* rest=reference+slot*21;
                bool fixed=true;
                for(unsigned frame=0;frame<clips_[clip].count&&fixed;++frame){
                    const auto* joint=reinterpret_cast<const float*>(clips_[clip].data+frame*stride)+slot*21;
                    float aligned=-1;
                    for(unsigned col=0;col<3;++col){
                        const Vec3 a=normalized({rest[col],rest[col+4],rest[col+8]},{1,0,0});
                        const Vec3 b=normalized({joint[col],joint[col+4],joint[col+8]},{1,0,0});
                        aligned=std::max(aligned,dot(a,b));
                    }
                    const Vec3 delta{joint[3]-rest[3],joint[7]-rest[7],joint[11]-rest[11]};
                    fixed=aligned>.8660254038f&&dot(delta,delta)<(limb<2?400.f:100.f);
                }
                if(fixed)flags|=uint8_t(1u<<limb);
            }
        }
        if(!limbs_.hands)flags&=~3u;
        if(!limbs_.feet)flags&=~12u;
        if(std::find(limbs_.joints.begin()+6,limbs_.joints.end(),255)!=limbs_.joints.end())flags&=~60u;
        for(unsigned limb=0;limb<4;++limb)
            for(unsigned joint=0;joint<3;++joint)if(limbs_.joints[limb*3+joint]==255)flags&=uint8_t(~(1u<<limb));
        limbFlags_[state]=flags;
    }
}

void DriverAnimation::applyLimbs(bool cannonPose,float gripWeight,float bodyShift){
    if(!limbWorldValid_)return;
    bool active=cannonPose||footActive_[0]||footActive_[1];
    for(unsigned limb=0;limb<4;++limb)active|=limbWeights_[limb]>0;
    if(!active)return;
    float cannonDescent=0.f;
    if(bodyShift>0.f&&limbs_.hands){
        float clearance[2]{};
        for(unsigned side=0;side<2;++side){
            const unsigned hip=limbs_.joints[6+side*3];
            if(hip!=255)clearance[side]=palette_[hip*21+7]-cannonHipHeight_[side];
        }
        cannonDescent=std::max(0.f,std::min(clearance[0],clearance[1])-10.f);
    }
    // Wii callbacks run after CalcWorld. Solving in world space also retains
    // the original segment lengths under nonuniform crush/size transforms.
    for(unsigned slot=0;slot<matrices_;++slot)
        multiplyPair(palette_.data()+slot*21,limbWorld_.data(),palette_.data()+slot*21);
    auto position=[](const float* m){return Vec3{m[3],m[7],m[11]};};
    if(bodyShift>0.f&&limbs_.hands){
        // Bring the original bike pose toward both grips as one piece before
        // solving the arms. A far grip may use the nearest reachable point.
        Vec3 shift{};
        for(unsigned pass=0;pass<4;++pass){
            for(unsigned side=0;side<2;++side){
                const unsigned base=side*3;
                if(limbs_.joints[base]==255||limbs_.joints[base+1]==255||limbs_.joints[base+2]==255)continue;
                const auto origin=position(palette_.data()+limbs_.joints[base]*21);
                const auto elbow=position(palette_.data()+limbs_.joints[base+1]*21);
                const auto tip=position(palette_.data()+limbs_.joints[base+2]*21);
                float grip[21];
                multiplyPair(grip,limbWorld_.data(),cannonGrip_[side].data());
                const auto reach=(length(elbow-origin)+length(tip-elbow))*.993f;
                const Vec3 delta=position(grip)-(origin+shift);
                const float distance=length(delta);
                if(distance>reach)shift+=delta*((distance-reach)/distance);
            }
        }
        const Vec3 up{limbWorld_[1],limbWorld_[5],limbWorld_[9]};
        const Vec3 vertical=normalized(up,{0,1,0});
        const float height=dot(shift,vertical);
        const float maxDescent=cannonDescent*length(up);
        shift+=vertical*std::max(0.f,-height-maxDescent);
        shift=shift*bodyShift;
        for(unsigned slot=0;slot<matrices_;++slot){
            float* joint=palette_.data()+slot*21;
            joint[3]+=shift.x;joint[7]+=shift.y;joint[11]+=shift.z;
        }
    }
    auto normal=[](float* m){
        float inverse[9];if(!inverse3(inverse,m,4))return false;
        for(unsigned row=0;row<3;++row)for(unsigned col=0;col<3;++col)m[12+row*3+col]=inverse[col*3+row];
        return true;
    };
    // Apply each segment's affine delta to its owned original nodes.
    // Render envelopes are rebuilt once all four chains have been solved.
    auto transform=[&](unsigned limb,unsigned segment,const float* delta){
        for(unsigned slot=0;slot<matrices_;++slot){
            const unsigned owner=limbs_.owners[slot];
            if(owner!=255&&owner/3==limb&&owner%3==segment)multiplyPair(palette_.data()+slot*21,delta,palette_.data()+slot*21);
        }
    };
    auto aim=[&](float* delta,Vec3 origin,Vec3 destination,Vec3 from,Vec3 to){
        const float oldLength=length(from),newLength=length(to);
        if(oldLength<1.e-5f||newLength<1.e-5f)return false;
        const Vec3 a=from*(1/oldLength),b=to*(1/newLength);
        const float scale=newLength/oldLength;
        std::fill_n(delta,21,0.f);
        const Vec3 columns[]={{1,0,0},{0,1,0},{0,0,1}};
        for(unsigned col=0;col<3;++col){
            const Vec3 stretched=columns[col]+a*((scale-1)*dot(a,columns[col]));
            const Vec3 v=transportDriverLimbVector(a,b,stretched);
            delta[col]=v.x;delta[col+4]=v.y;delta[col+8]=v.z;
        }
        delta[3]=destination.x-dot({delta[0],delta[1],delta[2]},origin);
        delta[7]=destination.y-dot({delta[4],delta[5],delta[6]},origin);
        delta[11]=destination.z-dot({delta[8],delta[9],delta[10]},origin);
        return normal(delta);
    };
    const bool flying=kartCannonFrame_>=0.f;
    const float elbowWeight=cannonPose?cannonTransitionWeight(flying,motionBlendWeight_,1.f-gripWeight):0.f;
    Vec3 outward{},up{};
    if(elbowWeight>0.f){
        outward=normalized({limbWorld_[0],limbWorld_[4],limbWorld_[8]},{1,0,0});
        up=normalized({limbWorld_[1],limbWorld_[5],limbWorld_[9]});
    }
    for(unsigned limb=0;limb<(cannonPose?2u:4u);++limb){
        const float weight=cannonPose?(limbs_.hands?gripWeight:0.f):limbWeights_[limb];
        const bool road=limb>=2&&footActive_[limb-2];
        if(weight<=0&&!road)continue;
        const unsigned rootSlot=limbs_.joints[limb*3],middleSlot=limbs_.joints[limb*3+1],endSlot=limbs_.joints[limb*3+2];
        if(rootSlot==255||middleSlot==255||endSlot==255)continue;
        float* root=palette_.data()+rootSlot*21;
        float* middle=palette_.data()+middleSlot*21;
        float* end=palette_.data()+endSlot*21;
        const float* reference=cannonPose?cannonGrip_[limb].data():beforeLookPalette_.data()+endSlot*21;
        float authored[21];multiplyPair(authored,limbWorld_.data(),reference);
        float target[21];
        std::copy_n(end,12,target);
        if(road){
            const unsigned side=limb-2;
            const Vec3 offset=footOffsets_[side];
            target[3]+=offset.x;target[7]+=offset.y;target[11]+=offset.z;
            const float c=std::cos(footPitches_[side]),s=std::sin(footPitches_[side]);
            for(unsigned row=0;row<3;++row){
                const float x=target[row*4],y=target[row*4+1];
                target[row*4]=x*c+y*s;target[row*4+1]=y*c-x*s;
            }
        }
        for(unsigned i=0;i<12;++i)target[i]+=(authored[i]-target[i])*weight;
        if(!normal(target))continue;
        const Vec3 origin=position(root),elbow=position(middle),tip=position(end);
        Vec3 goal=position(target);
        if(cannonPose){
            const float upper=length(elbow-origin),lower=length(tip-elbow);
            const Vec3 direction=goal-origin;
            const float reach=length(direction);
            if(reach<=.0001f||std::min(upper,lower)<=.0001f)continue;
            const float margin=std::min(upper,lower)*.005f;
            const float bounded=std::clamp(reach,std::fabs(upper-lower)+margin,upper+lower-margin);
            goal=origin+direction*(bounded/reach);
            target[3]=goal.x;target[7]=goal.y;target[11]=goal.z;
        }
        auto solution=solveDriverLimb(origin,elbow,tip,goal,{root[1],root[5],root[9]},!cannonPose);
        if(!solution.valid)continue;
        if(elbowWeight>0.f&&limb<2){
            const float side=limb==0?1.f:-1.f;
            const Vec3 pole=outward*side-up*.6f;
            solution.middle=clearCannonElbow(origin,solution.middle,goal,pole,elbowWeight);
        }
        if(limb>=2){
            // USA807c7370..807c73f4 keeps knees on their authored side of
            // the vehicle centre plane. Its signed limit follows scale X.
            const Vec3 axis{limbWorld_[0],limbWorld_[4],limbWorld_[8]};
            const float scaleX=length(axis);
            const Vec3 right=axis*(1/scaleX);
            const Vec3 centre{limbWorld_[3],limbWorld_[7],limbWorld_[11]};
            const float limit=kneePlane_[limb-2]*scaleX;
            const float distance=dot(solution.middle-centre,right);
            if(distance*distance<limit*limit)solution.middle+=right*(.75f*(limit-distance));
        }
        float upper[21],lower[21],inverse[21],delta[21];
        if(!aim(upper,origin,origin,elbow-origin,solution.middle-origin)||
                !aim(lower,elbow,solution.middle,tip-elbow,goal-solution.middle))continue;
        if(!inversePair(inverse,end))continue;
        multiplyPair(delta,target,inverse);
        transform(limb,0,upper);transform(limb,1,lower);transform(limb,2,delta);
    }
    for(const auto& envelope:limbEnvelopes_){
        float result[21]{};
        for(unsigned i=0;i<envelope.count;++i){
            const auto& source=envelope.weights[i];float matrix[21];
            multiplyPair(matrix,palette_.data()+source.joint*21,source.inverse.data());
            for(unsigned j=0;j<12;++j)result[j]+=matrix[j]*source.weight;
        }
        if(normal(result))std::memcpy(palette_.data()+envelope.joint*21,result,sizeof result);
    }
    for(unsigned slot=0;slot<matrices_;++slot)
        multiplyPair(palette_.data()+slot*21,limbInverseWorld_.data(),palette_.data()+slot*21);
}

void DriverAnimation::capturePoseTransition(int clip,unsigned tick,bool stateChanged){
    const bool cannon=kartCannonFrame_>=0.f;
    if(!stateChanged&&lastClip_==clip&&previousKartCannon_==cannon)return;
    hasPreviousPose_=lastClip_>=0;
    kartCannonLanding_=hasPreviousPose_&&previousKartCannon_&&!cannon&&hasLimbs_;
    previousKartCannon_=cannon;
    previousPalette_=palette_;
    // Start landing at the rendered hip height, including the flight grip adjustment.
    if(!kartCannonLanding_&&(lookCount_||hasLimbs_))
        std::copy_n(beforeLookPalette_.data(),matrices_*21,previousPalette_.data());
    previousEffectRoot_=effectRoot_;transitionTick_=tick;lastClip_=clip;
}

float DriverAnimation::blendCannonLanding(float blend){
    const unsigned pelvis=bodyLook_[0].joint;
    const auto* seated=cannonSeatPose_;
    const auto* from=previousPalette_.data();
    const Vec3 seat=jointPosition(seated+pelvis*21);
    const Vec3 start=jointPosition(from+pelvis*21);
    const float lift=std::max(0.f,start.y-seat.y);
    if(cannonExitEntryBlend_<=.25f){
        // A launch interrupted before the above-seat key returns directly.
        const float settle=easeCannonPose(blend);
        mixCannonPose(palette_.data(),from,palette_.data(),matrices_,limbs_,settle,false);
        return settle;
    }

    std::array<float,128*21> key;
    const float phase=cannonExitEntryBlend_<=.5f?1.f+2.f*blend:3.f*blend;
    if(phase<=1.f){
        makeCannonKey(key.data(),seated,matrices_,limbs_,pelvis,lift,CannonTransitionKey::Tucked);
        mixCannonPose(palette_.data(),from,key.data(),matrices_,limbs_,easeCannonPose(phase),true);
        return 0.f;
    }
    if(phase<=2.f){
        if(cannonExitEntryBlend_>.5f){
            makeCannonKey(palette_.data(),seated,matrices_,limbs_,pelvis,lift,CannonTransitionKey::Tucked);
            from=palette_.data();
        }
        makeCannonKey(key.data(),seated,matrices_,limbs_,pelvis,lift,CannonTransitionKey::AboveSeat);
        mixCannonPose(palette_.data(),from,key.data(),matrices_,limbs_,easeCannonPose(phase-1.f),false);
        return 0.f;
    }

    makeCannonKey(key.data(),seated,matrices_,limbs_,pelvis,lift,CannonTransitionKey::AboveSeat);
    const float settle=easeCannonPose(phase-2.f);
    mixCannonPose(palette_.data(),key.data(),palette_.data(),matrices_,limbs_,settle,false);
    return settle;
}

void DriverAnimation::evaluate(const Clip& c,unsigned a,unsigned b,float t,unsigned tick,float blend,bool simulateBraids){
    const unsigned stride=matrices_*84+shapes_*4;
    auto x=reinterpret_cast<const float*>(c.data+a*stride);auto y=reinterpret_cast<const float*>(c.data+b*stride);
    if(gpu_&&!lookCount_&&!hasLimbs_&&!hairClipCount_&&!hasBraids_&&!rigid()&&blend>=1.f){
        // GPU skinning consumes only the affine rows. Hair composition needs
        // the normal pair, so keep its full path (and all transition math).
        for(unsigned bone=0;bone<matrices_;++bone)for(unsigned i=0;i<12;++i){
            const unsigned at=bone*21+i;
            palette_[at]=x[at]+(y[at]-x[at])*t;
        }
    }else for(unsigned i=0;i<matrices_*21;++i)palette_[i]=x[i]+(y[i]-x[i])*t;
    if(cockpitStunt_&&cockpitDrivePose_&&wideCockpitStunt_[size_t(&c-clips_.data())]){
        // Center the smoothing window on this authored frame, including at
        // fractional samples. Both the head camera and skin consume it.
        const auto before=[&](unsigned f){return f?f-1:c.loop?c.count-1:0u;};
        const auto after=[&](unsigned f){return f+1<c.count?f+1:c.loop?0u:f;};
        const auto* previousA=reinterpret_cast<const float*>(c.data+before(a)*stride);
        const auto* previousB=reinterpret_cast<const float*>(c.data+before(b)*stride);
        const auto* nextA=reinterpret_cast<const float*>(c.data+after(a)*stride);
        const auto* nextB=reinterpret_cast<const float*>(c.data+after(b)*stride);
        for(unsigned i=0;i<matrices_*21;i+=21)
            attenuateCockpitPose(palette_.data()+i,cockpitDrivePose_+i,previousA+i,previousB+i,nextA+i,nextB+i,t);
    }
    const bool cannon=hasLimbs_&&playCannonPose(palette_.data(),matrices_,limbs_,bodyLook_[0].joint,
        kartCannonFrame_,hasPreviousPose_?previousPalette_.data():nullptr,blend);
    if(!cannon)applyHair(c,tick);
    const bool landing=kartCannonLanding_&&!cannon&&blend<1.f;
    float procedural=1.f;
    if(landing)procedural=blendCannonLanding(blend);
    else if(!cannon&&blend<1.f)for(unsigned i=0;i<matrices_;++i){
        float result[21];
        blendPosePair(result,previousPalette_.data()+i*21,palette_.data()+i*21,blend);
        std::copy_n(result,21,palette_.data()+i*21);
    }
    if(lookCount_||hasLimbs_){
        std::copy_n(palette_.data(),matrices_*21,beforeLookPalette_.data());
        if(!cannon&&hasLimbs_&&motionBlendValid_)for(unsigned slot=0;slot<matrices_;++slot){
            float* joint=palette_.data()+slot*21;
            joint[3]+=footRootOffset_.x*procedural;joint[7]+=footRootOffset_.y*procedural;joint[11]+=footRootOffset_.z*procedural;
        }
        if(!cannon){
            const auto angles=lookMotion_.angles();
            const auto& response=vehicleResponse_.angles();
            applyDriverBodyLookPalette(palette_.data(),bodyLook_[0].joint,bodyLook_[0].slots.data(),bodyLook_[0].count,angles.root*procedural,response.pitch[0]*procedural,(response.roll[0]+footRootTurn_)*procedural);
            applyDriverBodyLookPalette(palette_.data(),bodyLook_[1].joint,bodyLook_[1].slots.data(),bodyLook_[1].count,angles.spine*procedural,response.pitch[1]*procedural,response.roll[1]*procedural);
            if(lookCount_)applyDriverLookPalette(palette_.data(),lookHead_,lookSlots_.data(),lookCount_,lookYaw_*procedural,(lookPitch_+response.pitch[2])*procedural,response.roll[2]*procedural);
        }
    }
    const float headLift=(cannon||landing)?cannonTransitionWeight(cannon,blend,procedural):0.f;
    if(headLift>0.f&&lookCount_){
        constexpr float degrees=90.f/cannonSeatPitch;
        const auto* rest=cannonSeatPose_+lookHead_*21;
        const auto* head=palette_.data()+lookHead_*21;
        const auto& spine=bodyLook_[1];
        const Vec3 pivot=jointPosition(palette_.data()+spine.joint*21);
        const Vec3 neck=jointPosition(head)-pivot;
        float floor=rest[7]-14.f;
        for(unsigned side=0;side<2;++side){
            if(limbs_.joints[side*3+2]!=255)
                floor=std::max(floor,cannonGrip_[side][7]+8.f);
        }
        floor=std::min(floor,rest[7]-2.f);
        if(head[7]<floor&&neck.z>0.f){
            // Raise a low neck on its existing spine arc before turning the
            // head. The hand solve below keeps the wrists at the grips.
            const float radius=std::hypot(neck.y,neck.z);
            const float needed=std::acos(std::clamp((floor-pivot.y)/radius,-1.f,1.f));
            const float straighten=std::clamp(std::atan2(neck.z,neck.y)-needed,0.f,cannonSeatPitch*.5f);
            applyDriverBodyLookPalette(palette_.data(),spine.joint,spine.slots.data(),spine.count,
                0.f,-straighten*degrees*headLift);
        }
        const Vec3 restUp{rest[4],rest[5],rest[6]};
        const float currentPitch=std::atan2(dot({head[8],head[9],head[10]},restUp),
            dot({head[4],head[5],head[6]},restUp))*degrees;
        // Look ahead through both keys, then return to the actual seated
        // angle over the last part of the descent.
        applyDriverLookPalette(palette_.data(),lookHead_,lookSlots_.data(),lookCount_,0.f,
            (-6.f-currentPitch)*headLift);
    }
    if(hasLimbs_)for(unsigned side=0;side<2;++side){
        const unsigned slot=limbs_.joints[side*3+8];
        if(slot!=255)std::copy_n(palette_.data()+slot*21,21,footInputs_[side].data());
    }
    if(hasLimbs_&&motionBlendValid_){
        const float grip=cannon?easeCannonPose(std::min(4.f*blend,1.f)):landing?1.f-procedural:0.f;
        const float shift=cannon?easeCannonPose(std::max(2.f*blend-1.f,0.f)):0.f;
        applyLimbs(cannon||landing,grip,shift);
    }
    if(simulateBraids)applyBraids(tick);
    if(effectRootSlot_>=0){
        const float* m=palette_.data()+unsigned(effectRootSlot_)*21;
        effectRoot_={m[3],m[7],m[11]};effectRootReady_=true;
    }else if(effectRootSlot_==-1){
        const float* p=effectRootTracks_[size_t(&c-clips_.data())];
        if(p){
            const auto mix=[&](unsigned axis){return p[a*3+axis]+(p[b*3+axis]-p[a*3+axis])*t;};
            effectRoot_={mix(0),mix(1),mix(2)};
            if(blend<1)effectRoot_=previousEffectRoot_+(effectRoot_-previousEffectRoot_)*blend;
            effectRootReady_=true;
        }
    }
}
void DriverAnimation::setBraidWorld(const C3D_Mtx& world){
    if(!hasBraids_)return;
    if(!braidsRacing_)braids_.reset();
    for(unsigned r=0;r<3;++r){
        braidWorld_[r*4]=world.r[r].x;braidWorld_[r*4+1]=world.r[r].y;
        braidWorld_[r*4+2]=world.r[r].z;braidWorld_[r*4+3]=world.r[r].w;
    }
    float inverse[9];
    if(inverse3(inverse,braidWorld_.data(),4))for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)braidWorld_[12+r*3+c]=inverse[c*3+r];
    braidsRacing_=true;
}
void DriverAnimation::applyBraids(unsigned tick){
    if(!hasBraids_)return;
    float inverse[21];if(!inversePair(inverse,braidWorld_.data()))return;
    ToadetteBraids::Frames rest;
    for(unsigned i=0;i<6;++i){
        float m[21];multiplyPair(m,braidWorld_.data(),palette_.data()+braidSlots_[i]*21);
        rest[i]={{m[3],m[7],m[11]},{m[0],m[4],m[8]},{m[1],m[5],m[9]},{m[2],m[6],m[10]}};
    }
    float head[21];multiplyPair(head,braidWorld_.data(),palette_.data()+braidHead_*21);
    const auto& posed=braids_.step(rest,{head[3],head[7],head[11]},tick,braidsRacing_);
    for(unsigned i=0;i<6;++i){
        const auto& b=posed[i];float m[21]={b.x.x,b.y.x,b.z.x,b.p.x,b.x.y,b.y.y,b.z.y,b.p.y,b.x.z,b.y.z,b.z.z,b.p.z};
        float inv[9];if(!inverse3(inv,m,4))continue;
        for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)m[12+r*3+c]=inv[c*3+r];
        multiplyPair(palette_.data()+braidSlots_[i]*21,inverse,m);
    }
}
void DriverAnimation::applyHair(const Clip& primary,unsigned tick){
    if(!hairClipCount_)return;
    const bool waiting=!std::strcmp(primary.name,"wait");
    const bool driving=!std::strcmp(primary.name,"drive")||!std::strcmp(primary.name,"back")||!std::strcmp(primary.name,"dash")||!std::strcmp(primary.name,"drift_l")||!std::strcmp(primary.name,"drift_r");
    if(!waiting&&!driving)return; // Keep authored trick/reaction/finish hair.
    const char* name=waiting?"pc_hair_wait":"pc_hair_drive";const HairClip* selected=nullptr;
    for(unsigned i=0;i<hairClipCount_;++i)if(!std::strcmp(hairClips_[i].clip.name,name)){selected=&hairClips_[i];break;}
    if(!selected)return;
    const auto& clip=selected->clip;const unsigned frame=clip.loop?tick%clip.count:std::min(tick,clip.count-1);
    const float* secondary=reinterpret_cast<const float*>(clip.data+frame*hairNodeCount_*84);
    std::array<float,8*21> corrected{};
    // Wait uses the authored local hair loop. Driving retains primary steering
    // and adds secondary local motion relative to its frame-zero rest pose.
    // The latter is an explicit native composition policy, not recovered Wii
    // hair blend logic. Both chains remain attached to the animated head.
    for(unsigned i=0;i<hairNodeCount_;++i){
        const auto& node=hairNodes_[i];const float* parent=palette_.data()+node.parent*21;
        const float* correctedParent=parent;
        for(unsigned j=0;j<i;++j)if(hairNodes_[j].matrix==node.parent)correctedParent=corrected.data()+j*21;
        float* output=corrected.data()+i*21;
        if(waiting)multiplyPair(output,correctedParent,secondary+i*21);
        else{
            float inverse[21],local[21],delta[21];if(!inversePair(inverse,parent))return;
            multiplyPair(local,inverse,palette_.data()+node.matrix*21);
            multiplyPair(delta,selected->inverseRest+i*21,secondary+i*21);
            multiplyPair(local,local,delta);multiplyPair(output,correctedParent,local);
        }
        for(unsigned j=0;j<21;++j)if(!std::isfinite(output[j]))return;
    }
    for(unsigned i=0;i<hairNodeCount_;++i)std::memcpy(palette_.data()+hairNodes_[i].matrix*21,corrected.data()+i*21,84);
}
Bounds DriverAnimation::posedBounds() const{
    Bounds result{{0,0,0},{0,0,0}};
    for(unsigned i=0;i<matrices_;++i)if(usedMatrices_[i]){
        const auto bounds=transformBoundsPadded(sourceBounds_[i],palette_.data()+i*21);
        result.include(bounds.minimum);result.include(bounds.maximum);
    }
    return result;
}
unsigned DriverAnimation::posedJointBounds(std::span<Bounds> out) const{
    if(!ready||lastClip_<0)return 0;
    unsigned count=0;
    for(unsigned i=0;i<matrices_&&count<out.size();++i)if(usedMatrices_[i])
        out[count++]=transformBoundsPadded(sourceBounds_[i],palette_.data()+i*21);
    return count;
}
unsigned DriverAnimation::forecastGliderBounds(std::span<Bounds> out,unsigned character,
                                                unsigned vehicle,float seatY,float seatZ){
    if(!ready)return 0;
    std::array<Bounds,128> posed;
    unsigned count=0;
    DriverLookParameters look{};
    driverLookParameters(character,vehicle,look);
    C3D_Mtx seated;
    Mtx_Identity(&seated);
    Mtx_Translate(&seated,0,seatY,seatZ,true);
    bool first=true;
    for(unsigned takeoffLength:{16u,96u}){
        resetLook();
        clearPoseTransition();
        DriverController controller;
        DriverSignals signals;
        signals.bike=vehicle>=18;
        signals.vehicleId=vehicle;
        signals.accelerating=true;
        signals.speed=65.f;
        for(const char* name:DriverController::names){
            const int clip=find(driverVehicleClipName(name,signals.bike));
            if(clip>=0)controller.setDuration(name,duration(clip));
        }
        for(unsigned tick=1;tick<takeoffLength+32;++tick){
            signals.inCannon=tick>=10&&tick<10+takeoffLength;
            signals.airborne=signals.inCannon;
            const auto motion=controller.step(signals);
            const int clip=find(driverVehicleClipName(motion.clipName,signals.bike));
            if(clip<0)continue;
            // Race setup uses the same transition and grip solving as the
            // race. Foot contacts and braids remain inactive in the forecast.
            stepLook(clip,motion.frame,tick,false,{},seated,true,look,motion,
                     false,0,0,.7f,false,false,true);
            if(!lookCount_&&!hasLimbs_)pose(clip,motion.frame,tick,false);
            count=posedJointBounds(std::span(posed).first(std::min(posed.size(),out.size())));
            for(unsigned i=0;i<count;++i){
                const auto& box=posed[i];
                if(first)out[i]=box;
                else{out[i].include(box.minimum);out[i].include(box.maximum);}
            }
            first=false;
        }
    }
    resetLook();
    clearPoseTransition();
    return first?0:count;
}
bool DriverAnimation::apply(Model& model,int clip,float frame,unsigned tick,int expression,float expressionFrame,const ClipFrustum* frustum){
    if(!ready||clip<0||unsigned(clip)>=count_)return true;
    auto sample=[](const Clip& c,float t){return c.loop?std::fmod(std::max(t,0.f),float(c.count)):std::clamp(t,0.f,float(c.count-1));};
    const auto& c=clips_[clip];frame=sample(c,frame);unsigned a=unsigned(frame),b=a+1<c.count?a+1:(c.loop?0:a);float t=frame-a;
    capturePoseTransition(clip,tick);
    float blend=motionBlendValid_?motionBlendWeight_:(hasPreviousPose_?std::clamp(float(tick-transitionTick_+1)/6.f,0.f,1.f):1.f);
    const float faceFrame=expression>=0&&unsigned(expression)<faceCount_?sample(faces_[expression],expressionFrame):0.f;
    auto poseVisible=[&](){
        if(!frustum)return true;
        if(!poseBoundsValid_){
            // Matrix-local vertex AABBs conservatively contain every skinned
            // vertex, including fractional samples, transition blends and hair.
            poseBounds_=posedBounds();
            poseBoundsValid_=true;
        }
        return frustum->intersects(poseBounds_);
    };
    const unsigned step=fullRate?1:animationStep();
    if(step>1&&cachedSettled_&&blend>=1&&cachedVertices_==model.vertices&&cachedClip_==clip&&
       cachedExpression_==expression&&tick>=cachedTick_&&tick/step==cachedTick_/step){
        ++renderMetrics.animationHolds;return poseVisible();
    }
    if(cachedSettled_&&blend>=1&&cachedVertices_==model.vertices&&cachedClip_==clip&&
       cachedFrame_==frame&&cachedExpression_==expression&&cachedExpressionFrame_==faceFrame&&
       ((!hairClipCount_&&!hasBraids_)||cachedTick_==tick)){++renderMetrics.poseReuses;return poseVisible();}
    unsigned stride=matrices_*84+shapes_*4;
    evaluate(c,a,b,t,tick,blend);
    poseBoundsValid_=false;
    if(!poseVisible()){cachedSettled_=false;return false;}
    ++renderMetrics.poseEvaluations;renderMetrics.skinnedVertices+=vertices_;
    cachedVertices_=model.vertices;cachedClip_=clip;cachedFrame_=frame;
    cachedExpression_=expression;cachedExpressionFrame_=faceFrame;cachedTick_=tick;cachedSettled_=blend>=1;
    const auto shown=reinterpret_cast<const uint32_t*>(c.data+a*stride+matrices_*84);
    const int32_t* textures=nullptr;
    if(expression>=0&&unsigned(expression)<faceCount_){const auto& f=faces_[expression];textures=reinterpret_cast<const int32_t*>(f.data+unsigned(sample(f,expressionFrame))*shapes_*4);}
    const float* uv=nullptr;
    if(expression>=0&&unsigned(expression)<faceCount_)for(unsigned i=0;i<uvClipCount_;++i){
        const auto& uc=uvClips_[i];if(!std::strcmp(uc.name,faces_[expression].name)){
            uv=reinterpret_cast<const float*>(uc.data+unsigned(sample(uc,expressionFrame))*shapes_*24);break;
        }
    }
    if(auto* deferred=deferredWrites()){
        // Bank data is immutable; the CPU path's pose is copied.
        struct Write {DriverAnimation* bank;Model* model;const uint32_t* shown;const int32_t* textures;const float* uv;float* palette;};
        const std::size_t paletteBytes=gpu_?0:std::size_t(matrices_)*84;
        auto* w=static_cast<Write*>(deferred->allocate(sizeof(Write)+paletteBytes));
        *w={this,&model,shown,textures,uv,gpu_?nullptr:reinterpret_cast<float*>(w+1)};
        if(paletteBytes)std::memcpy(w->palette,palette_.data(),paletteBytes);
        deferred->queue([](void* p){auto& w=*static_cast<Write*>(p);w.bank->write(*w.model,w.shown,w.textures,w.uv,w.palette);},w);
    }else write(model,shown,textures,uv,palette_.data());
    return true;
}
void DriverAnimation::write(Model& model,const uint32_t* shown,const int32_t* textures,const float* uv,const float* palette){
    if(gpu_){
        // The GPU applies palette_. Hidden shapes collapse to one point (no
        // fragments, as the CPU path's zeroed positions); writes only on change.
        auto& state=&model==secondGpuModel_?*secondGpuWrite_:gpuWrite_;
        const bool indexed=model.skinBoneIndices&&!model.fixedLighting&&!model.staticLightingBaked;
        unsigned lo=vertices_,hi=0,boneLo=vertices_,boneHi=0;
        auto touch=[&](unsigned first,unsigned count){if(count){lo=std::min(lo,first);hi=std::max(hi,first+count);}};
        for(unsigned i=0;i<shapes_;++i){
            const bool hide=!shown[i];if(hide==state.hidden[i])continue;
            for(unsigned j=ranges_[i].first;j<ranges_[i].first+ranges_[i].count;++j){
                const auto& v=source_[j];model.vertices[j].position=hide?Vec3{0,0,0}:Vec3{v.p[0],v.p[1],v.p[2]};
                if(collapseHiddenBones_){
                    const float index=hide?0.f:float(v.matrix*3);
                    if(indexed)model.skinBoneIndices[j]=index;
                    else model.vertices[j].normal.x=index;
                }
            }
            if(collapseHiddenBones_&&indexed&&ranges_[i].count){
                boneLo=std::min<unsigned>(boneLo,ranges_[i].first);
                boneHi=std::max<unsigned>(boneHi,ranges_[i].first+ranges_[i].count);
            }
            state.hidden[i]=hide;touch(ranges_[i].first,ranges_[i].count);
        }
        // UV0 = baseUV_ outside the shape ranges and each shape's transform of
        // baseUV_ inside its range (later shapes win). A buffer whose state
        // is known rewrites only shapes whose 2x3 transform bits changed.
        auto transform=[&](unsigned j){const auto* m=uv+j*6;
            for(unsigned i=ranges_[j].first;i<ranges_[j].first+ranges_[j].count;++i){
                const auto& p=baseUV_[i];model.vertices[i].uv[0]=m[0]*p[0]+m[1]*p[1]+m[2];model.vertices[i].uv[1]=m[3]*p[0]+m[4]*p[1]+m[5];
            }
            touch(ranges_[j].first,ranges_[j].count);
        };
        const bool known=state.uvBuffer==model.vertices;
        if(!known||(!uv&&!state.uvNeutral)){
            for(unsigned i=0;i<baseUV_.size();++i){model.vertices[i].uv[0]=baseUV_[i][0];model.vertices[i].uv[1]=baseUV_[i][1];}
            touch(0,unsigned(baseUV_.size()));
            if(uv)for(unsigned j=0;j<shapes_;++j)transform(j);
        }else if(uv&&state.uvNeutral){
            for(unsigned j=0;j<shapes_;++j)transform(j);
        }else if(uv){
            if(uvDisjoint_){for(unsigned j=0;j<shapes_;++j)if(std::memcmp(state.appliedUv.data()+j*6,uv+j*6,24))transform(j);}
            else if(std::memcmp(state.appliedUv.data(),uv,shapes_*24))for(unsigned j=0;j<shapes_;++j)transform(j);
        }
        if(uv)std::memcpy(state.appliedUv.data(),uv,shapes_*24);
        state.uvBuffer=model.vertices;state.uvNeutral=!uv;
        for(unsigned i=0;i<model.submeshes.size();++i){auto& sub=model.submeshes[i];sub.texture=baseTextures_[i];if(textures)for(unsigned j=0;j<shapes_;++j)if(sub.first>=ranges_[j].first&&sub.first<ranges_[j].first+ranges_[j].count&&textures[j]>=0&&unsigned(textures[j])<model.textures.size()){sub.texture=textures[j];break;}}
        if(hi>lo)flushGpuData(model.vertices+lo,(hi-lo)*sizeof(Vertex));
        if(boneHi>boneLo)flushGpuData(model.skinBoneIndices+boneLo,(boneHi-boneLo)*sizeof(float));
        return;
    }
    if(!skinNormals_&&shared_.ready()){
        auto& unique=sharedPositionScratch();
        for(unsigned u=0;u<shared_.first.size();++u){
            const auto& v=source_[shared_.first[u]];auto m=palette+v.matrix*21;
            unique[u]={m[0]*v.p[0]+m[1]*v.p[1]+m[2]*v.p[2]+m[3],m[4]*v.p[0]+m[5]*v.p[1]+m[6]*v.p[2]+m[7],m[8]*v.p[0]+m[9]*v.p[1]+m[10]*v.p[2]+m[11]};
        }
        for(unsigned i=0;i<vertices_;++i)model.vertices[i].position=unique[shared_.of[i]];
    }else for(unsigned i=0;i<vertices_;++i){
        const auto& v=source_[i];auto m=palette+v.matrix*21;
        Vec3 p{m[0]*v.p[0]+m[1]*v.p[1]+m[2]*v.p[2]+m[3],m[4]*v.p[0]+m[5]*v.p[1]+m[6]*v.p[2]+m[7],m[8]*v.p[0]+m[9]*v.p[1]+m[10]*v.p[2]+m[11]};
        model.vertices[i].position=p;
        if(skinNormals_&&!model.staticLightingBaked){
            Vec3 n{m[12]*v.n[0]+m[13]*v.n[1]+m[14]*v.n[2],m[15]*v.n[0]+m[16]*v.n[1]+m[17]*v.n[2],m[18]*v.n[0]+m[19]*v.n[1]+m[20]*v.n[2]};
            model.vertices[i].normal=normalized(n);
        }
    }
    for(unsigned i=0;i<shapes_;++i)if(!shown[i])for(unsigned j=ranges_[i].first;j<ranges_[i].first+ranges_[i].count;++j)model.vertices[j].position={0,0,0};
    // Always restore neutral UVs first: blinking or leaving reverse must not
    // inherit the preceding expression's atlas offset or accumulate transforms.
    // A buffer this bank left neutral (and nothing else writes UV0) already is.
    if(uv||neutralUv_!=model.vertices)
        for(unsigned i=0;i<baseUV_.size();++i){model.vertices[i].uv[0]=baseUV_[i][0];model.vertices[i].uv[1]=baseUV_[i][1];}
    if(uv)for(unsigned j=0;j<shapes_;++j){const auto* m=uv+j*6;
        for(unsigned i=ranges_[j].first;i<ranges_[j].first+ranges_[j].count;++i){
            const auto& p=baseUV_[i];model.vertices[i].uv[0]=m[0]*p[0]+m[1]*p[1]+m[2];model.vertices[i].uv[1]=m[3]*p[0]+m[4]*p[1]+m[5];
        }
    }
    neutralUv_=uv?nullptr:model.vertices;
    for(unsigned i=0;i<model.submeshes.size();++i){auto& sub=model.submeshes[i];sub.texture=baseTextures_[i];if(textures)for(unsigned j=0;j<shapes_;++j)if(sub.first>=ranges_[j].first&&sub.first<ranges_[j].first+ranges_[j].count&&textures[j]>=0&&unsigned(textures[j])<model.textures.size()){sub.texture=textures[j];break;}}
    flushGpuData(model.vertices,vertices_*sizeof(Vertex));
}
void DriverAnimation::cockpitLean(Vec3& offset) const {
    if(!ready||!lookCount_||lookHead_>=matrices_||lastClip_<0)return;
    // Stunts use the same-tick rendered head instead of the driving lean.
    const auto& clip=clips_[lastClip_];
    if(!std::strncmp(clip.name,"sjump_",6))return;
    const float* face=beforeLookPalette_.data()+lookHead_*21;
    offset.y=std::clamp(face[7]+20.f-cockpitHead_.y,-35.f,18.f);
    offset.z=std::clamp(face[11]+8.f-cockpitHead_.z,-20.f,38.f);
}
bool DriverAnimation::cockpitStuntEye(Vec3& eye,float& pitch) const {
    if(!ready||!lookCount_||lookHead_>=matrices_||lastClip_<0)return false;
    const float* face=palette_.data()+lookHead_*21;
    Vec3 offset{0,29.f,12.f},forward{0,0,1};
    if(cockpitDrivePose_){
        // Face joints have character-specific axis order and signs. Express
        // the driving eye in the rest joint's basis before moving that eye
        // with the authored head; a raw joint column need not point upward.
        const float* rest=cockpitDrivePose_+lookHead_*21;
        const auto basis=[](const float* pose){
            const Vec3 x=normalized({pose[0],pose[4],pose[8]},{1,0,0});
            const Vec3 z=normalized(cross(x,{pose[1],pose[5],pose[9]}),{0,0,1});
            const float handedness=dot(z,{pose[2],pose[6],pose[10]})<0.f?-1.f:1.f;
            return std::array<Vec3,3>{x,cross(z,x),z*handedness};
        };
        const auto from=basis(rest),to=basis(face);
        Vec3 posedOffset{},posedForward{};
        for(unsigned axis=0;axis<3;++axis){
            posedOffset+=to[axis]*dot(from[axis],offset);
            posedForward+=to[axis]*from[axis].z;
        }
        offset=posedOffset;forward=normalized(posedForward,{0,0,1});
    }
    eye=Vec3{face[3],face[7],face[11]}+offset;
    pitch=std::clamp(std::asin(std::clamp(forward.y,-1.f,1.f)),-.20f,.20f);
    return std::isfinite(eye.x)&&std::isfinite(eye.y)&&std::isfinite(eye.z)&&std::isfinite(pitch);
}
void DriverAnimation::stepLook(int clip,float frame,unsigned tick,bool active,Vec3 target,
        const C3D_Mtx& seated,bool body,const DriverLookParameters& parameters,
        const DriverPose& motion,bool handleRelativeBike,float xAxisY,float zAxisY,float lookResponse,bool reducedFootNoise,bool feetAllowed,bool suspendLook){
    if(lookTickValid_&&lookTick_==tick)return;
    lookTick_=tick;lookTickValid_=true;
    if((!lookCount_&&!hasLimbs_)||!ready){resetLook();return;}
    if(suspendLook){lookMotion_.reset();setLookAngles(0,0);}
    const bool holdFeet=motion.kartCannonFrame>=0.f||
        (motion.transitioning&&(kartCannonFrame_>=0.f||kartCannonLanding_));
    if(kartCannonFrame_>=0.f&&motion.kartCannonFrame<0.f)
        cannonExitEntryBlend_=motionBlendWeight_;
    if(kartCannonFrame_!=motion.kartCannonFrame)cachedSettled_=false;
    kartCannonFrame_=motion.kartCannonFrame;
    // States such as wait and wait2 can resolve to the same clip. Start their
    // blend from the live pose once, before look and render sample the new state.
    if(motionBlendValid_&&motion.state!=motionState_&&clip>=0&&clip==lastClip_){
        capturePoseTransition(clip,tick,true);
        cachedSettled_=false;
    }
    motionState_=motion.state;
    motionBlendValid_=true;motionBlendWeight_=motion.blendWeight;
    float world[12];for(unsigned row=0;row<3;++row){world[row*4]=seated.r[row].x;world[row*4+1]=seated.r[row].y;world[row*4+2]=seated.r[row].z;world[row*4+3]=seated.r[row].w;}
    float inverse[9];const bool invertible=inverse3(inverse,world,4);
    limbWorldValid_=invertible;
    if(invertible){
        std::copy_n(world,12,limbWorld_.data());
        for(unsigned row=0;row<3;++row)for(unsigned col=0;col<3;++col)limbWorld_[12+row*3+col]=inverse[col*3+row];
        limbWorldValid_=inversePair(limbInverseWorld_.data(),limbWorld_.data());
    }
    const float scale=std::max(length({world[1],world[5],world[9]}),.0001f);
    auto localVector=[&](Vec3 v){return Vec3{dot({inverse[0],inverse[1],inverse[2]},v),
        dot({inverse[3],inverse[4],inverse[5]},v),dot({inverse[6],inverse[7],inverse[8]},v)};};
    uint8_t flags=0;
    if(hasLimbs_){
        const auto flag=[&](unsigned state){return state<limbFlags_.size()?limbFlags_[state]:uint8_t(0);};
        flags=flag(motion.state);
        if(!feetAllowed)flags&=~60u;
        if(limbWeights_.step(tick,flags,flag(motion.previousState),motion.transitioning))cachedSettled_=false;
        Vec3 shift{};footRootTurn_=0;
        const Vec3 forward=normalized({world[2],world[6],world[10]});
        for(unsigned side=0;side<2;++side){
            if(holdFeet){
                feet_[side].reset();
                footPreviousValid_[side]=false;
            }
            footActive_[side]=!holdFeet&&invertible&&limbs_.joints[side*3+8]!=255&&
                ((flags&(16u<<side))||feet_[side].active(side));
            if(footActive_[side]){
                shift+=feet_[side].rootStep(forward,scale);
                footRootTurn_+=feet_[side].rootTurn(scale)*(side==0?1.f:-1.f);
            }
        }
        footRootOffset_=invertible?localVector(shift):Vec3{};
    }
    vehicleResponse_.step(motion.state,motion.previousState,motion.transitioning,
        motion.blendWeight,handleRelativeBike,xAxisY,zAxisY,parameters);
    // Evaluate the same transition as the rendered pose, without skin uploads.
    // beforeLookPalette_ excludes last tick's procedural rotations.
    // This query computes head targeting before the render transform is set.
    // Advance world-space braid physics only with the final rendered pose.
    const unsigned step=fullRate?1:animationStep();
    const bool hold=!hasLimbs_&&step>1&&cachedSettled_&&cachedClip_==clip&&tick>=cachedTick_&&tick/step==cachedTick_/step;
    if(hold)return;
    if(!pose(clip,frame,tick,false)){resetLook();return;}
    if(hasLimbs_&&invertible)for(unsigned side=0;side<2;++side){
        footOffsets_[side]={};footPitches_[side]=0;
        if(!footActive_[side])continue;
        const auto& foot=footInputs_[side];
        const Vec3 local{foot[3],foot[7],foot[11]};
        const Vec3 position{dot({world[0],world[1],world[2]},local)+world[3],
            dot({world[4],world[5],world[6]},local)+world[7],dot({world[8],world[9],world[10]},local)+world[11]};
        if(!footPreviousValid_[side]||length(position-footPrevious_[side])>2000.f){
            feet_[side].reset();footPrevious_[side]=position;footPreviousValid_[side]=true;
        }
        const bool planting=flags&(16u<<side);
        const auto hit=planting?queryDriverFoot(footRadius_*scale,position,footPrevious_[side]):DriverFootHit{};
        const bool impulse=feet_[side].needsImpulse(planting,hit);
        feet_[side].step(planting,hit,scale,reducedFootNoise,impulse,impulse?sampleDriverFootNoise():DriverFootNoise{});
        footOffsets_[side]=feet_[side].offset();footPitches_[side]=feet_[side].pitch(scale);
        footPrevious_[side]=position;
    }
    if(!lookCount_||suspendLook){cachedSettled_=false;return;}
    auto a=driverLookTargetAngles(world,palette_.data()+lookHead_*21,target);
    const auto angles=lookMotion_.step(active&&a.valid&&kartCannonFrame_<0.f,body,a.yaw,a.pitch,a.kartYaw,
        0,vehicleResponse_.angles().pitchSum(),parameters,lookResponse);
    cachedSettled_=false;setLookAngles(angles.yaw,angles.pitch);
}

const float* DriverAnimation::pose(int clip,float frame,unsigned tick,bool simulateBraids){
    if(!ready||clip<0||unsigned(clip)>=count_)return nullptr;
    auto sample=[](const Clip& c,float t){return c.loop?std::fmod(std::max(t,0.f),float(c.count)):std::clamp(t,0.f,float(c.count-1));};
    const auto& c=clips_[clip];frame=sample(c,frame);unsigned a=unsigned(frame),b=a+1<c.count?a+1:(c.loop?0:a);float t=frame-a;
    capturePoseTransition(clip,tick);
    const float blend=motionBlendValid_?motionBlendWeight_:(hasPreviousPose_?std::clamp(float(tick-transitionTick_+1)/6.f,0.f,1.f):1.f);
    evaluate(c,a,b,t,tick,blend,simulateBraids);
    ++renderMetrics.poseEvaluations;
    return palette_.data();
}
bool DriverAnimation::makeRigid(Model& model){
    if(!ready||rigid()||hairClipCount_||hasBraids_||vertices_!=model.vertexCount)return false;
    const unsigned stride=matrices_*84+shapes_*4;
    // Shape visibility must be constant: a hidden shape is simply not drawn.
    std::vector<uint32_t> visible(shapes_,1);
    for(unsigned clip=0;clip<count_;++clip)for(unsigned frame=0;frame<clips_[clip].count;++frame){
        const auto flags=reinterpret_cast<const uint32_t*>(clips_[clip].data+frame*stride+matrices_*84);
        for(unsigned i=0;i<shapes_;++i){if(clip==0&&frame==0)visible[i]=flags[i];else if(bool(flags[i])!=bool(visible[i]))return false;}
    }
    std::vector<uint8_t> hidden(vertices_,0);
    for(unsigned i=0;i<shapes_;++i)if(!visible[i])for(unsigned j=ranges_[i].first;j<ranges_[i].first+ranges_[i].count;++j)hidden[j]=1;
    for(const auto& s:model.submeshes)for(unsigned i=s.first;i<s.first+s.count;i+=3){
        const auto m=source_[model.indices[i]].matrix;
        if(source_[model.indices[i+1]].matrix!=m||source_[model.indices[i+2]].matrix!=m)return false;
    }
    std::vector<std::vector<RigidPart>> parts(model.submeshes.size());
    std::vector<std::array<uint16_t,3>> triangles;
    for(size_t n=0;n<model.submeshes.size();++n){
        const auto& s=model.submeshes[n];
        triangles.clear();
        for(unsigned i=s.first;i<s.first+s.count;i+=3)triangles.push_back({model.indices[i],model.indices[i+1],model.indices[i+2]});
        // Group by matrix (stable, preserving authored order within a group);
        // triangles of hidden shapes sort last and are never drawn.
        auto key=[&](const std::array<uint16_t,3>& t){return hidden[t[0]]?~0u:source_[t[0]].matrix;};
        std::stable_sort(triangles.begin(),triangles.end(),[&](const auto& a,const auto& b){return key(a)<key(b);});
        for(size_t k=0;k<triangles.size();++k){
            const unsigned at=s.first+unsigned(k)*3;std::memcpy(model.indices+at,triangles[k].data(),6);
            const unsigned matrix=key(triangles[k]);if(matrix==~0u)continue;
            if(parts[n].empty()||parts[n].back().matrix!=matrix)parts[n].push_back({at,0,matrix});
            parts[n].back().count+=3;
        }
    }
    for(unsigned i=0;i<vertices_;++i){
        const auto& v=source_[i];
        model.vertices[i].position={v.p[0],v.p[1],v.p[2]};model.vertices[i].normal={v.n[0],v.n[1],v.n[2]};
    }
    // Each part's bone-local bounds, for culling parts where they are drawn.
    for(auto& list:parts)for(auto& part:list){
        part.bounds.minimum=part.bounds.maximum=model.vertices[model.indices[part.first]].position;
        for(unsigned k=part.first;k<part.first+part.count;++k)part.bounds.include(model.vertices[model.indices[k]].position);
    }
    flushGpuData(model.vertices,model.vertexCount*sizeof(Vertex));
    flushGpuData(model.indices,model.indexCount*sizeof(uint16_t));
    rigidParts_=std::move(parts);
    return true;
}
}
