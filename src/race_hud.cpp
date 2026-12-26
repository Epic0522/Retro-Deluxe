#include <mkw/rd_glider_audio.hpp>
#include <mkw/rd_glider_flight.hpp>
#include <game/system/CourseMap.hh>
#include <mkw/kart_item_effects.hpp>
#include <mkw/rd_platform_effect_pose.hpp>
#include <mkw/rd_hover_glow.hpp>
#include <mkw/vehicle_exhaust.hpp>
#include <mkw/rd_hit_badge_art.hpp>
#include <mkw/rd_giant_banana_art.hpp>
#include <mkw/race_chase_warning.hpp>
#include <mkw/race_warning_range.hpp>
#include <mkw/render_quality.hpp>
#include <mkw/hud_feedback.hpp>
#include <mkw/race_hud.hpp>
#include <mkw/race_map_assets.hpp>
#include <mkw/asset_pack.hpp>
#include <mkw/rd_platform_runtime.hpp>
#include <mkw/rd_speedometer_art.hpp>
#include <mkw/sound_system.hpp>
#include <mkw/menu_ui.hpp>
#include <mkw/battle_hud_assets.hpp>
#include <mkw/battle_hud_motion.hpp>
#include <mkw/coin_hud_camera.hpp>
#include <mkw/object_bank.hpp>
#include <mkw/render_metrics.hpp>
#include <mkw/race_items.hpp>
#include <mkw/red_trap_visual.hpp>
#include <mkw/item_box.hpp>
#include <mkw/item_box_uv.hpp>
#include <mkw/bomb_blast.hpp>
#include <mkw/blast_renderer.hpp>
#include <mkw/race_balloon.hpp>
#include <mkw/bullet_bill.hpp>
#include <mkw/bullet_shadow_art.hpp>
#include <mkw/blooper.hpp>
#include <mkw/cockpit_framing.hpp>
#include <mkw/cockpit_ground.hpp>
#include <optional>
#include <mkw/thunder_cloud.hpp>
#include <mkw/item_rules.hpp>
#include <mkw/item_visual.hpp>
#include <game/kart/KartMove.hh>
#include <game/kart/KartState.hh>
#include <game/kart/KartSuspensionPhysics.hh>
#include <mkw/race_assets.hpp>
#include <mkw/renderer.hpp>
#include <mkw/animation.hpp>
#include <mkw/vehicle_exhaust.hpp>
#include <mkw/vehicle_animation.hpp>
#include <mkw/racer_visuals.hpp>
#include <game/kart/KartBody.hh>
#include <game/field/CollisionDirector.hh>
#include <mkw/pose_compaction.hpp>
#include <game/kart/KartObjectManager.hh>
#include <game/system/RaceConfig.hh>
#include <game/system/RaceManager.hh>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
namespace mkw {
namespace {
constexpr unsigned CornerSize=32;
constexpr float ItemWindowUnit=2.1f*240.f/456.f;
constexpr float ItemWindowCenterX=HudItemFrame.x+HudItemFrame.w*.5f;
constexpr float ItemWindowHomeY=HudItemFrame.y+HudItemFrame.h*.5f;

// Wii PowObj has three outer contours in two shapes. Use the original
// contour vertices as the endpoints of the stretched faces.
float powRearOffset(const Model& model){
    return 2.f*model.maximum.z-(model.maximum.x-model.minimum.x);
}
std::unique_ptr<Model> makeCockpitPowSides(const Model& source){
    if(source.submeshes.size()!=2)return {};
    struct Edge {uint16_t a,b;unsigned count;};
    struct Panel {Vec3 a,b;bool rim;};
    std::vector<Panel> panels;
    const auto same=[](Vec3 a,Vec3 b){return dot(a-b,a-b)<1e-6f;};
    for(unsigned shape=0;shape<2;++shape){
        const auto& sub=source.submeshes[shape];
        // The lettering and the trim share shape 1, but their base Z differs.
        const float plane=shape?1.107311f:source.minimum.z;
        std::vector<Edge> edges;
        for(unsigned i=sub.first;i<sub.first+sub.count;i+=3){
            for(unsigned side=0;side<3;++side){
                const auto a=source.indices[i+side],b=source.indices[i+(side+1)%3];
                const Vec3 p=source.vertices[a].position,q=source.vertices[b].position;
                if(std::fabs(p.z-plane)>.001f||std::fabs(q.z-plane)>.001f||same(p,q))continue;
                const auto shared=std::find_if(edges.begin(),edges.end(),[&](const Edge& edge){
                    const Vec3 x=source.vertices[edge.a].position,y=source.vertices[edge.b].position;
                    return (same(p,x)&&same(q,y))||(same(p,y)&&same(q,x));
                });
                if(shared!=edges.end())++shared->count;
                else edges.push_back({a,b,1});
            }
        }
        const size_t before=panels.size();
        for(const auto& edge:edges)if(edge.count==1)
            panels.push_back({source.vertices[edge.a].position,source.vertices[edge.b].position,shape!=0});
        if(panels.size()-before!=(shape?44u:12u))return {};
    }
    auto model=std::make_unique<Model>();
    model->vertexCount=panels.size()*4;
    model->indexCount=panels.size()*6;
    model->vertices=static_cast<Vertex*>(linearAlloc(model->vertexCount*sizeof(Vertex)));
    model->indices=static_cast<uint16_t*>(linearAlloc(model->indexCount*sizeof(uint16_t)));
    if(!model->vertices||!model->indices)return {};
    const float rear=powRearOffset(source);
    constexpr unsigned triangles[]={0,1,2,0,2,3};
    for(unsigned i=0;i<panels.size();++i){
        const auto& panel=panels[i];
        // GMDL is baked at the first attack frame (Y -400). Store sides in
        // the single CHR0 bone's local space for the authored stomp poses.
        const Vec3 a=panel.a+Vec3{0,400,0},b=panel.b+Vec3{0,400,0};
        const Vec3 quad[]={a,b,{b.x,b.y,rear-b.z},{a.x,a.y,rear-a.z}};
        const Vec3 normal=normalized(cross(b-a,quad[3]-a),{1,0,0});
        const float light=std::clamp(.88f+normal.y*.13f+normal.x*.06f,.70f,1.f);
        const uint8_t r=uint8_t((panel.rim?136.f:34.f)*light);
        const uint8_t g=uint8_t((panel.rim?184.f:34.f)*light);
        const uint8_t blue=uint8_t((panel.rim?202.f:36.f)*light);
        for(unsigned j=0;j<4;++j)
            model->vertices[i*4+j]={quad[j],normal,{0,0},{0,0},{r,g,blue,255}};
        for(unsigned j=0;j<std::size(triangles);++j)model->indices[i*6+j]=i*4+triangles[j];
    }
    model->submeshes.push_back({0,model->indexCount,-1,4,-1,0xffffffff,{},0});
    flushGpuData(model->vertices,model->vertexCount*sizeof(Vertex));
    flushGpuData(model->indices,model->indexCount*sizeof(uint16_t));
    return model;
}

float itemWindowCenterY(float slide){
    // CtrlRaceBase slide (0x807e2960): first dip, then move off the top.
    const float s=slide*slide;
    return ItemWindowHomeY-400.f*1.0005f*(s>=.1f?s-.1f:-s)*ItemWindowUnit;
}
constexpr float ItemRollTravel=20.f*ItemWindowUnit;
struct ItemWindowRoll {float phase,nextOffset,nextSquash,currentOffset,currentSquash;};
ItemWindowRoll itemWindowRoll(float phase){
    const float t=std::clamp(phase,0.f,1.f),angle=t*float(M_PI)*.5f;
    const float vertical=std::sin(angle),horizontal=std::cos(angle);
    return {t,-ItemRollTravel*horizontal,vertical,ItemRollTravel*vertical,horizontal};
}
float itemWindowPop(unsigned frame){
    const float n=float(std::min(frame,9u));
    return frame<9?1.f-2.f*n*(n-8.f)/96.f:1.f;
}
constexpr unsigned HitFeedReturnTicks=12;
float hitFeedY(unsigned returnTicks,float itemBottom){
    constexpr float gap=10.f;
    constexpr float frameHalf=HudItemFrame.h*.5f;
    constexpr float homeBottom=ItemWindowHomeY+frameHalf;
    // Use the settled roll envelope. CtrlRaceBase's brief entrance dip
    // doesn't move or resize the hit notification.
    static const float rollingBottom=ItemWindowHomeY+
        std::sqrt(ItemRollTravel*ItemRollTravel+frameHalf*frameHalf);
    const float t=float(returnTicks)/HitFeedReturnTicks;
    return std::max(itemBottom,std::lerp(homeBottom,rollingBottom,t*t*(3.f-2.f*t)))+gap;
}
constexpr auto driftCornerPixels(){
    std::array<uint8_t,CornerSize*CornerSize*4> pixels{};
    for(unsigned y=0;y<CornerSize;++y)for(unsigned x=0;x<CornerSize;++x){
        const float dx=float(x)/(CornerSize-1),dy=float(CornerSize-1-y)/(CornerSize-1);
        const float strength=std::max(0.f,1.f-dx*dx-dy*dy);
        const unsigned i=(y*CornerSize+x)*4;
        pixels[i]=pixels[i+1]=pixels[i+2]=255;
        pixels[i+3]=uint8_t(strength*strength*255.f+.5f);
    }
    return pixels;
}
// Retail itembox / itemBoxNise materials (layout generated from the BRRES).
struct BoxMaterial { Renderer* renderer; const Model* model; const ItemBoxLayout* layout;
    const std::array<std::array<float,6>,300>* inner; C3D_Mtx transform; unsigned frame; bool sparkle; float environmentBlend,opacity=1.f; };
constexpr float BoxEnvironmentNear=6000.f;
float boxEnvironmentBlend(Vec3 position,Vec3 viewer){
    const Vec3 delta=position-viewer;
    // Full retail EnvCamera inside the original detail radius, fixed baked UVs far
    // away. Smoothstep supplies the colour crossfade weight.
    const float t=std::clamp((7800.f*7800.f-dot(delta,delta))/(7800.f*7800.f-BoxEnvironmentNear*BoxEnvironmentNear),0.f,1.f);
    return t*t*(3.f-2.f*t);
}
bool fullBoxDetail(Vec3 position,Vec3 viewer){return boxEnvironmentBlend(position,viewer)>0.f;}
float boxSparkleBlend(float ratio,float threshold,float environmentBlend){
    if(threshold<=0.f)return 1.f;
    const float t=std::clamp((ratio-threshold*.75f)/(threshold*.5f),0.f,1.f);
    return std::max(environmentBlend,t*t*(3.f-2.f*t));
}
constexpr float IdentitySRT[6]={1,0,0,0,1,0};
uint32_t abgr(const unsigned char (&c)[3]){return 0xff000000u|c[0]|uint32_t(c[1])<<8|uint32_t(c[2])<<16;}
void bindBox(void* context,std::size_t submesh){
    auto& m=*static_cast<BoxMaterial*>(context);const auto& L=*m.layout;
    for(int stage=0;stage<6;++stage)C3D_TexEnvInit(C3D_GetTexEnv(stage));
    auto* e0=C3D_GetTexEnv(0);auto* e1=C3D_GetTexEnv(1);
    auto environment=[&](const float (&srt)[6]){
        if(m.model->staticLightingBaked&&m.environmentBlend<=0.f){m.renderer->clearEnvironmentUv();m.renderer->setUv1Transform(srt);}
        else m.renderer->setEnvironmentUv(m.transform,srt,false,m.environmentBlend);
    };
    auto texture=[&](int index,GPU_TEXTURE_WRAP_PARAM wrap){auto* t=&m.model->textures[index]->gpu;C3D_TexSetWrap(t,wrap,wrap);return t;};
    C3D_AlphaTest(false,GPU_ALWAYS,0);
    C3D_TexEnvColor(e0,0xffffffff);C3D_TexEnvSrc(e0,C3D_Alpha,GPU_CONSTANT);C3D_TexEnvFunc(e0,C3D_Alpha,GPU_REPLACE);
    if(submesh==L.inner){
        // mat_boxin: weight*TEXC, environment mapped; GX cull front shows the far inner walls.
        float srt[6];const auto& f=(*m.inner)[m.frame%m.inner->size()];for(unsigned i=0;i<6;++i)srt[i]=f[i];
        environment(srt);
        C3D_TexBind(1,texture(L.innerTexture,GPU_REPEAT));
        C3D_TexEnvColor(e0,0xff000000u|L.innerWeight*0x010101u);
        C3D_TexEnvSrc(e0,C3D_RGB,GPU_TEXTURE1,GPU_CONSTANT);C3D_TexEnvFunc(e0,C3D_RGB,GPU_MODULATE);
        m.renderer->setMaterialCullNow(GPU_CULL_BACK_CCW);
        C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
        C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_ALL);
    }else if(submesh==L.question){
        // mat_question: lerp(low, high, TEXC), alpha TEXA tested >= reference.
        C3D_TexBind(0,texture(L.questionTexture,GPU_CLAMP_TO_EDGE));
        C3D_TexEnvColor(e0,abgr(L.questionLow));
        C3D_TexEnvSrc(e0,C3D_RGB,GPU_CONSTANT);C3D_TexEnvFunc(e0,C3D_RGB,GPU_REPLACE);
        C3D_TexEnvSrc(e0,C3D_Alpha,GPU_TEXTURE0);
        C3D_TexEnvColor(e1,abgr(L.questionHigh));
        C3D_TexEnvSrc(e1,C3D_RGB,GPU_CONSTANT,GPU_PREVIOUS,GPU_TEXTURE0);C3D_TexEnvFunc(e1,C3D_RGB,GPU_INTERPOLATE);
        C3D_AlphaTest(true,GPU_GEQUAL,L.questionAlpha);
        C3D_CullFace(GPU_CULL_NONE);
        C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
        C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_ALL);
        if(m.layout==&ItemBoxMaterials){const auto& uv=ItemBoxQuestionUV[m.frame%ItemBoxQuestionUV.size()];m.renderer->setUvOffset(uv[2],uv[5]);}
    }else if(submesh==L.outer){
        // mat_boxout: additive, no depth write, GX cull back.
        m.renderer->setMaterialCullNow(GPU_CULL_FRONT_CCW);
        C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ONE,GPU_ZERO,GPU_ONE);
        C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_COLOR);
        if(!m.sparkle){
            environment(IdentitySRT);
            C3D_TexBind(1,texture(L.shell,GPU_CLAMP_TO_EDGE));
            C3D_TexEnvSrc(e0,C3D_RGB,GPU_TEXTURE1);C3D_TexEnvFunc(e0,C3D_RGB,GPU_REPLACE);
        }else{
            // GX stage 1 has SUBHALF before SCALE_2. Omitting that bias
            // lights up most of the mask instead of only its narrow peaks.
            // Clamping the first subtraction is safe: negative values cannot
            // survive the following subtraction of 1/2.
            environment(L.noiseSRT);
            C3D_TexBind(0,texture(L.mask,GPU_REPEAT));C3D_TexBind(1,texture(L.noise,GPU_REPEAT));
            C3D_TexEnvColor(e0,0xffbfbfbf);
            C3D_TexEnvSrc(e0,C3D_RGB,GPU_TEXTURE1,GPU_CONSTANT);C3D_TexEnvFunc(e0,C3D_RGB,GPU_MODULATE);
            C3D_TexEnvSrc(e1,C3D_RGB,GPU_PREVIOUS,GPU_TEXTURE0);
            C3D_TexEnvOpRgb(e1,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_ONE_MINUS_SRC_COLOR);
            C3D_TexEnvFunc(e1,C3D_RGB,GPU_SUBTRACT);
            auto* e2=C3D_GetTexEnv(2);
            C3D_TexEnvColor(e2,0xff808080);
            C3D_TexEnvSrc(e2,C3D_RGB,GPU_PREVIOUS,GPU_CONSTANT);
            C3D_TexEnvFunc(e2,C3D_RGB,GPU_SUBTRACT);C3D_TexEnvScale(e2,C3D_RGB,GPU_TEVSCALE_2);
        }
    }
    if(m.opacity<1.f){
        // Mix sampled colours, never slide UVs through unrelated texels.
        auto* coverage=C3D_GetTexEnv(3);
        C3D_TexEnvColor(coverage,uint32_t(std::lround(255.f*m.opacity))<<24);
        C3D_TexEnvSrc(coverage,C3D_Alpha,GPU_CONSTANT);C3D_TexEnvFunc(coverage,C3D_Alpha,GPU_REPLACE);
        C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,
            submesh==L.outer?GPU_ONE:GPU_ONE_MINUS_SRC_ALPHA,GPU_ZERO,GPU_ONE);
    }
}
bool outerOnly(void* context,std::size_t submesh){return submesh==static_cast<BoxMaterial*>(context)->layout->outer;}
bool innerOnly(void* context,std::size_t submesh){return submesh==static_cast<BoxMaterial*>(context)->layout->inner;}
bool questionOnly(void* context,std::size_t submesh){return submesh==static_cast<BoxMaterial*>(context)->layout->question;}
C3D_Mtx questionBillboard(const Renderer& renderer,const C3D_Mtx& model){
    // Both original BRRES files mark hatenaPlane as NW4R ROT, not a rigid
    // child of the spinning cube. Keep its roll, scale and center, but face
    // the camera plane so its reverse side never mirrors the question mark.
    C3D_Mtx result=renderer.cameraFacing({model.r[0].w,model.r[1].w,model.r[2].w},1.f);
    const Vec3 right{result.r[0].x,result.r[1].x,result.r[2].x};
    const Vec3 up{result.r[0].y,result.r[1].y,result.r[2].y};
    const Vec3 back{result.r[0].z,result.r[1].z,result.r[2].z};
    const Vec3 modelUp{model.r[0].y,model.r[1].y,model.r[2].y};
    float rollX=dot(modelUp,right),rollY=dot(modelUp,up);
    const float length=std::hypot(rollX,rollY);
    if(length>1e-6f){rollX/=length;rollY/=length;}else{rollX=0;rollY=1;}
    const float sx=std::sqrt(model.r[0].x*model.r[0].x+model.r[1].x*model.r[1].x+model.r[2].x*model.r[2].x);
    const float sy=std::sqrt(dot(modelUp,modelUp));
    const float sz=std::sqrt(model.r[0].z*model.r[0].z+model.r[1].z*model.r[1].z+model.r[2].z*model.r[2].z);
    const Vec3 x=(right*rollY-up*rollX)*sx,y=(right*rollX+up*rollY)*sy,z=back*sz;
    result.r[0].x=x.x;result.r[1].x=x.y;result.r[2].x=x.z;
    result.r[0].y=y.x;result.r[1].y=y.y;result.r[2].y=y.z;
    result.r[0].z=z.x;result.r[1].z=z.y;result.r[2].z=z.z;
    return result;
}
void bakeBoxEnvironment(Model& model,const ItemBoxLayout& layout){
    for(unsigned shape:{unsigned(layout.inner),unsigned(layout.outer)}){
        const auto& sub=model.submeshes[shape];
        for(unsigned j=sub.first;j<sub.first+sub.count;++j){auto& v=model.vertices[model.indices[j]];const auto n=normalized(v.normal);
            v.uv1[0]=.5f-.5f*n.x;v.uv1[1]=.5f+.5f*(.948683298f*n.y+.316227766f*n.z);
        }
    }
    flushGpuData(model.vertices,model.vertexCount*sizeof(Vertex));
}
void drawBox(Renderer& renderer,const Model& model,const ItemBoxLayout& layout,const std::array<std::array<float,6>,300>& inner,const C3D_Mtx& t,unsigned frame,float sparkle=1.f,float environmentBlend=1.f){
    const float blend=std::clamp(environmentBlend,0.f,1.f);
    BoxMaterial m{&renderer,&model,&layout,&inner,t,frame,false,0.f};
    if(blend<1.f)renderer.draw(model,t,false,bindBox,m,innerOnly);
    if(blend>0.f){m.environmentBlend=1.f;m.opacity=blend;renderer.draw(model,t,false,bindBox,m,innerOnly);}
    m.opacity=1.f;
    renderer.clearEnvironmentUv();
    const C3D_Mtx question=questionBillboard(renderer,t);
    renderer.draw(model,question,false,bindBox,m,questionOnly);
    renderer.setUvOffset(0,0);
    auto outer=[&](float environment,float weight){
        if(weight<=0.f)return;
        m.environmentBlend=environment;m.opacity=weight;m.sparkle=false;
        renderer.draw(model,t,false,bindBox,m,outerOnly);
        if(sparkle>0.f){m.sparkle=true;m.opacity=weight*sparkle;renderer.draw(model,t,false,bindBox,m,outerOnly);}
    };
    outer(0.f,1.f-blend);outer(1.f,blend);
    renderer.clearEnvironmentUv();renderer.setUvOffset(0,0);
}
// The fake box mask samples TEX0 through a static SRT; bake it into UV0.
void bakeMaskUv(Model& model,const ItemBoxLayout& L){
    if(L.outer>=model.submeshes.size())return;
    const float* r=L.maskSRT;const auto& s=model.submeshes[L.outer];std::vector<bool> done(model.vertexCount);
    for(unsigned n=s.first;n<s.first+s.count;++n){const auto i=model.indices[n];if(done[i])continue;done[i]=true;
        auto& v=model.vertices[i];const float u=v.uv[0],w=v.uv[1];
        v.uv[0]=r[0]*u-r[1]*w+r[1]+r[2];v.uv[1]=-r[3]*u+r[4]*w+1-r[4]-r[5];}
    flushGpuData(model.vertices,model.vertexCount*sizeof(Vertex));
}
// Retail ItemObjFakeBox draw (PAL 0x807A7FEC): 0.4x object scale, 2 deg/frame about X and Z.
void fakeBoxTransform(C3D_Mtx& t,Vec3 p,Vec3 scale,unsigned counter){
    const float a=float(counter%180)*2.f*float(M_PI)/180.f;
    Mtx_Identity(&t);Mtx_Translate(&t,p.x,p.y,p.z,true);Mtx_RotateZ(&t,a,true);Mtx_RotateX(&t,a,true);
    Mtx_Scale(&t,.4f*scale.x,.4f*scale.y,.4f*scale.z);
}
}
struct RaceHud::Impl {
    std::array<std::unique_ptr<Model>,21> models,staticModels,rainModels;
    std::array<std::unique_ptr<Model>,2> itemShadows;
    std::unique_ptr<Model> bulletShadow,powSides;
    std::array<Vec3,12> bulletUp{};
    std::array<bool,12> wasBullet{};
    std::array<ThunderCloudVisual,12> clouds{};
    ObjectBank cloudMaterials;int cloudColor=-1;std::vector<SubmeshOverride> cloudOverrides;
    std::array<uint16_t,12> previousCloud{};
    std::array<std::unique_ptr<DriverAnimation>,21> animations;
    std::unique_ptr<Model> box;
    std::unique_ptr<Model> bombCore;
    bool blastMaterials=false; // raw-UV models/bomb_blast.gmdl with the retail binder
    Vertex* bombFrames=nullptr;
    unsigned bombFrameCount=0;
    std::array<Bounds,86> bombBounds{};
    enum Comic:unsigned {Crash,Spin,Hop,Land,DriftV,DriftE,Bomb,Blue,ComicCount};
    static bool comicEnabled(unsigned kind){
        constexpr N64Effect categories[]{N64Effect::Collision,N64Effect::Spin,N64Effect::Boing,N64Effect::Poomp,
            N64Effect::Drift,N64Effect::Drift,N64Effect::Explosion,N64Effect::Explosion};
        return n64EffectEnabled(categories[kind]);
    }
    struct ComicWord {
        Vec3 at,velocity;unsigned kind=0,remaining=0,duration=0;uint32_t tint=0xffffffff;int racer=-1;
        bool drifting()const{return kind==DriftV||kind==DriftE;}
    };
    struct KartComic {unsigned driftSpawn=0,air=0;bool hopping=false,rampAir=false,hitAir=false,driftCharged=false;};
    struct HitLine {unsigned racer=0,remaining=0;bool incoming=false;ItemKind item=ItemKind::None;};
    std::array<Texture,ComicCount> comicTextures;
    std::array<ComicWord,48> comicWords{};
    std::array<ComicWord,12> primaryWords{};
    std::array<KartComic,12> kartComic{};
    struct ComicSpin {unsigned mask=0,age=0;bool left=false;};
    std::array<ComicSpin,12> comicSpins{};
    std::array<HitLine,2> hitLines{};
    Texture hitBadge;
    Texture cockpitDrift,speedArt;
    Vec3 cockpitDriftColor{};
    float cockpitDriftAlpha=0;
    std::array<unsigned,12> hitActionSerial{};
    enum PlatformCue : unsigned {HoverEnter,HoverExit,UltraCharge,UltraRelease,NoCue};
    struct PlatformClip {s16* pcm=nullptr;const s16* loop=nullptr;unsigned samples=0,rate=32728,loopStart=0;};
    unsigned wordCursor=0,hoverAudioWait=0,ultraReleaseWait=0;
    unsigned platformAttackWait=0;
    bool wasHovering=false,wasUltra=false;
    bool ultraAttackPending=false,shortUltraAttack=false;
    uint32_t lastUltraTurbo=0;
    std::optional<Vec3> comicHead;
    bool platformAudioPaused=false,channelRequested=false;
    int platformChannel=-1;
    PlatformCue pendingHover=NoCue,playingCue=NoCue;
    std::array<PlatformClip,NoCue> platformClips{};
    rd_glider::Audio gliderAudio;
    bool gliderPlaying=false,gliderFlying=false;
    Texture hoverGlow,trapRing;
    std::array<ndspWaveBuf,2> platformWaves{};
    ~Impl(){
        releasePlatformChannel();
        for(const auto& clip:platformClips)if(clip.pcm)linearFree(clip.pcm);
        if(bombFrames)linearFree(bombFrames);
    }
    void releasePlatformChannel(){
        if(channelRequested){
            SoundSystem::instance().cancelChannelReservation();
            channelRequested=false;
        }
        if(platformChannel<0)return;
        if(SoundSystem::instance().available()){
            ndspChnWaveBufClear(platformChannel);
            ndspChnReset(platformChannel);
            SoundSystem::instance().releaseChannel(platformChannel);
        }
        platformChannel=-1;
    }
    void word(unsigned kind,Vec3 position,unsigned ticks,uint32_t tint=0xffffffff,int racer=-1,Vec3 velocity={}){
        if(!comicEnabled(kind))return;
        // Preserve the original fixed per-kart slot independently of exhaust
        // particles and World blast captions.
        if(racer>=0){
            auto& label=primaryWords[racer];
            label={position,velocity,kind,ticks,ticks,tint,racer};
        }else comicWords[wordCursor++%comicWords.size()]={position,velocity,kind,ticks,ticks,tint,racer};
    }
    void hit(unsigned racer,bool incoming,ItemKind item){
        for(auto& line:hitLines)if(line.remaining&&line.racer==racer&&line.incoming==incoming){
            line={racer,120,incoming,item};return;
        }
        const auto slot=std::min_element(hitLines.begin(),hitLines.end(),[](const auto& a,const auto& b){
            return a.remaining<b.remaining;
        });
        *slot={racer,120,incoming,item};
    }
    bool loadPlatformClip(PlatformCue id,const char* path){
        std::vector<uint8_t> data;
        if(!pack::read(path,data)||data.empty()||data.size()%2||data.size()>32728*4)return false;
        auto& clip=platformClips[id];
        unsigned offset=0;
        if(id>=UltraCharge){
            if(data.size()<16||std::memcmp(data.data(),"UMT1",4)!=0)return false;
            uint32_t fields[3];
            std::memcpy(fields,data.data()+4,sizeof fields);
            clip.rate=fields[0];clip.samples=fields[1];clip.loopStart=fields[2];
            offset=16;
            if(clip.rate!=32000||clip.samples!=(data.size()-offset)/sizeof(s16)||
               clip.loopStart>=clip.samples||
               (id==UltraCharge)!=(clip.loopStart!=0))return false;
        }else clip.samples=data.size()/sizeof(s16);
        const auto bytes=data.size()-offset;
        const unsigned attackBytes=clip.loopStart*sizeof(s16);
        const unsigned padding=(32u-attackBytes%32u)%32u;
        clip.pcm=static_cast<s16*>(linearMemAlign(bytes+padding,32));
        if(!clip.pcm)return false;
        if(clip.loopStart){
            // Keep the start of each DSP buffer aligned without moving the
            // original loop boundary or including the padding in playback.
            auto* alignedLoop=clip.pcm+(attackBytes+padding)/sizeof(s16);
            std::memcpy(clip.pcm,data.data()+offset,attackBytes);
            std::memcpy(alignedLoop,data.data()+offset+attackBytes,bytes-attackBytes);
            clip.loop=alignedLoop;
        }else std::memcpy(clip.pcm,data.data()+offset,bytes);
        DSP_FlushDataCache(clip.pcm,bytes+padding);
        return true;
    }
    bool loadPlatformAssets(){
        const auto* map=Kinoko::System::CourseMap::Instance();
        const bool hoverCannon=racePlatformFeature(PlatformFeature::AntiGravity)&&
            rd_glider::cannonKeepsHover(ActiveHoverCoursePolicy);
        if(map&&map->getCannonPointCount()&&!hoverCannon&&!gliderAudio.load())return false;

        speedArt.loadMemory(SpeedometerTextureData,sizeof(SpeedometerTextureData));
        if(racePlatformFeature(PlatformFeature::FirstPerson)){
            static constexpr auto pixels=driftCornerPixels();
            cockpitDrift.initRgba8(CornerSize,CornerSize,pixels.data(),pixels.size());
        }
        if(racePlatformFeature(PlatformFeature::HitFeed))
            hitBadge.loadMemory(HitBadgeTextureData,sizeof(HitBadgeTextureData));
        if(racePlatformFeature(PlatformFeature::AntiGravity)){
            static constexpr auto pixels=hoverGlowPixels();
            if(!loadPlatformClip(HoverEnter,"textures/rd_hover_enter.bin")||
               !loadPlatformClip(HoverExit,"textures/rd_hover_exit.bin")||
               !hoverGlow.initRgba8(HoverGlowTextureSize,HoverGlowTextureSize,pixels.data(),pixels.size()))return false;
        }
        if(racePlatformFeature(PlatformFeature::PurpleDrift)){
            if(!loadPlatformClip(UltraCharge,"textures/rd_umt_charge.bin")||
               !loadPlatformClip(UltraRelease,"textures/rd_umt_release.bin"))return false;
        }
        if(!racePlatformFeature(PlatformFeature::ComicWords))return true;
        const char* keys[]={"crash","spin","hop","land","v","e","bomb","blue"};
        for(unsigned i=0;i<ComicCount;++i){
            if(!comicEnabled(i))continue;
            char path[64];std::snprintf(path,sizeof path,"textures/rd_comic_%s.t3x",keys[i]);
            if(!comicTextures[i].load(path))return false;
        }
        return true;
    }
    bool stepGliderAudio(const rd_glider::Flight* flight,float speed){
        const bool flying=flight&&flight->open;
        if(!gliderAudio.ready())return false;
        if(flying&&!gliderFlying){
            releasePlatformChannel();
            pendingHover=playingCue=NoCue;
            hoverAudioWait=platformAttackWait=0;
            shortUltraAttack=false;
            gliderPlaying=true;
            gliderAudio.begin();
        }else if(!flying&&gliderFlying)gliderAudio.close();
        gliderFlying=flying;
        if(!gliderPlaying)return false;
        if(gliderAudio.finished()){
            releasePlatformChannel();
            gliderPlaying=false;
            return false;
        }
        if(platformChannel<0){
            const int channel=SoundSystem::instance().reserveChannel(64+64);
            channelRequested=channel==-2;
            if(channel<0)return true;
            platformChannel=channel;
            rd_glider::Audio::configureChannel(channel);
        }
        gliderAudio.step(platformChannel,speed,flight);
        return true;
    }
    void stepPlatformAudio(bool hovering,bool ultra,uint32_t ultraTurbo,bool gliderOwnsAudio){
        if(!SoundSystem::instance().available()||platformAudioPaused)return;
        if(ultraTurbo!=lastUltraTurbo&&platformClips[UltraRelease].pcm)ultraReleaseWait=18;
        lastUltraTurbo=ultraTurbo;
        if(ultra&&!wasUltra&&platformClips[UltraCharge].pcm)ultraAttackPending=true;
        if(!ultra&&!ultraReleaseWait)ultraAttackPending=false;
        wasUltra=ultra;
        if(gliderOwnsAudio){
            if(ultraReleaseWait)--ultraReleaseWait;
            return;
        }
        if(platformClips[HoverEnter].pcm&&hovering!=wasHovering){
            pendingHover=hovering?HoverEnter:HoverExit;
            hoverAudioWait=18;
        }
        wasHovering=hovering;

        // Give a newly submitted purple attack a chance to reach the DSP
        // before a very quick release replaces its looping buffer.
        const auto chargeStatus=platformWaves[0].status;
        const bool chargeAttack=playingCue==UltraCharge&&platformAttackWait&&
            (chargeStatus==NDSP_WBUF_QUEUED||(shortUltraAttack&&chargeStatus==NDSP_WBUF_PLAYING));
        const bool releaseAttack=playingCue==UltraRelease&&platformAttackWait;
        if(platformAttackWait)--platformAttackWait;
        const unsigned endBuffer=playingCue==UltraCharge&&!shortUltraAttack?1:0;
        if(playingCue!=NoCue&&(platformWaves[endBuffer].status==NDSP_WBUF_DONE||
                               (playingCue==UltraCharge&&!ultra&&!chargeAttack))){
            ndspChnWaveBufClear(platformChannel);
            playingCue=NoCue;
        }

        PlatformCue next=NoCue;
        if(ultraReleaseWait&&!chargeAttack)next=ultraAttackPending&&!ultra?UltraCharge:UltraRelease;
        else if(ultra&&!ultraReleaseWait&&playingCue!=UltraCharge&&!releaseAttack&&
                platformClips[UltraCharge].pcm)next=UltraCharge;
        else if(!ultra&&!ultraReleaseWait&&!chargeAttack&&playingCue!=UltraRelease&&hoverAudioWait)next=pendingHover;
        if(ultraReleaseWait)--ultraReleaseWait;
        if(hoverAudioWait&&!--hoverAudioWait)pendingHover=NoCue;
        if(next==NoCue){
            if(playingCue==NoCue)releasePlatformChannel();
            return;
        }
        if(platformChannel<0){
            // A brief purple drift can be over by the time a free channel
            // appears. Reserve at the existing ordinary effect priority.
            constexpr int platformEffectPriority=64+64;
            const int channel=SoundSystem::instance().reserveChannel(platformEffectPriority);
            channelRequested=channel==-2;
            if(channel<0)return;
            platformChannel=channel;
        }
        if(next==UltraRelease)ultraReleaseWait=0;
        else if(next==UltraCharge)ultraAttackPending=false;
        else if(next==pendingHover){pendingHover=NoCue;hoverAudioWait=0;}
        playingCue=next;
        shortUltraAttack=next==UltraCharge&&!ultra;
        // If the channel arrived after R was released, play the opening
        // of the charge clip once, then hand it over to the release clip.
        if(shortUltraAttack)ultraReleaseWait=std::max(ultraReleaseWait,6u);
        platformAttackWait=next==UltraCharge?(shortUltraAttack?5:3):next==UltraRelease?6:0;
        ndspChnWaveBufClear(platformChannel);ndspChnReset(platformChannel);
        ndspChnSetInterp(platformChannel,NDSP_INTERP_POLYPHASE);
        const auto& clip=platformClips[playingCue];
        ndspChnSetRate(platformChannel,clip.rate);
        ndspChnSetFormat(platformChannel,NDSP_FORMAT_MONO_PCM16);
        // The imported PCM plays directly on NDSP and needs its own cue mix.
        constexpr float cueGains[NoCue] = {.43f, .32f, .18f, .25f};
        const float gain = cueGains[playingCue];
        float mix[12] = {gain, gain};
        ndspChnSetMix(platformChannel, mix);
        platformWaves={};
        platformWaves[0].data_pcm16=clip.pcm;
        constexpr unsigned QuickChargeSamples=1536;
        platformWaves[0].nsamples=shortUltraAttack?std::min(clip.loopStart,QuickChargeSamples):
            clip.loopStart?clip.loopStart:clip.samples;
        ndspChnWaveBufAdd(platformChannel,&platformWaves[0]);
        if(clip.loopStart&&!shortUltraAttack){
            platformWaves[1].data_vaddr=clip.loop;
            platformWaves[1].nsamples=clip.samples-clip.loopStart;
            platformWaves[1].looping=true;
            ndspChnWaveBufAdd(platformChannel,&platformWaves[1]);
        }
    }
    struct BoxUV { uint16_t index;float u,v; };
    std::vector<BoxUV> boxUV;
    unsigned boxUVTick=~0u;
    Vec3 blooperEndOffset{};unsigned blooperEndAge=~0u;
    CockpitGroundMotion blooperGround;
    std::array<Texture,21> icons;
    Texture giantBananaIcon;
    std::array<std::vector<SubmeshOverride>,2> giantBananaMaterials;
    std::array<Texture,13> ranks;
    std::array<Texture,10> digits;
    std::array<Texture,HudExtraCount> extras;
    BattleHudView battle;BattleHudMotion battleMotion;
    std::array<std::array<Texture,2>,2> battleSigns;
    std::array<std::array<Texture,10>,2> battleDigits,battlePersonal;
    Texture battleDash;
    std::unique_ptr<Model> coinStack;
    ObjectBank coinStackBank;
    std::array<std::vector<SubmeshOverride>,10> coinStackMaterials;
    // Player 0's CtrlRaceItemWindow (USA 0x807e4c54) inside CtrlRaceBase's
    // show/hide slide (0x807e2b34): state 1 hidden, 2 showing, 3 shown, 0 hiding.
    struct ItemWindow {
        int state=1;float slide=-1,phase=0;
        unsigned pop=9,popFrame=9,picture=~0u,hitFeedReturn=0;
        bool roulette=false,giantBanana=false;
        ItemKind curr=ItemKind::None,next=ItemKind::None;
        ItemKind kind=ItemKind::None;uint8_t charges=0; // last picture, kept while sliding out
        uint16_t mushroomUses=0;
    } window;
    // Lap and position counters (CtrlRaceLap / CtrlRaceRankNum): the same
    // slide, shown once HasStarted (USA 0x807E2B18: the Raceinfo frame counter
    // runs, i.e. from the countdown after the start pan).
    struct BaseSlide {int state=1;float slide=-1;} base;
    // CtrlRaceRankNum (USA 0x807ea3e0): eRankTransition eClose -> eOpen -> eWait;
    // the digit changes on eOpen's first frame.
    struct RankSpin { int anim=2;unsigned frame=0,shown=0,lastTick=0; } rankSpin;
    // CtrlRaceNameBalloon x3 (USA 0x807e60c0) and its candidate list (0x807e6d04).
    struct Balloon { int racer=-1,shown=-1;float alpha=0; };
    std::array<Balloon,3> balloons{};
    unsigned balloonTick=0;
    std::array<Texture,25> names;
    Texture balloonLine;
    int warning=-1,warningRacer=-1;unsigned warningAge=0;float warningAlpha=0;
    Vec3 warningPosition{};ChaseWarningMotion warningMotion;
    bool warningAudible=false;float warningPan=0,warningRate=0;
};
RaceHud::RaceHud():impl_(std::make_unique<Impl>()){}
RaceHud::~RaceHud()=default;
void RaceHud::reset(){speedometer=false;impl_=std::make_unique<Impl>();}
void RaceHud::stepCockpitDrift(bool cockpit,unsigned driftState){
    if(!impl_->cockpitDrift.ready)return;
    constexpr Vec3 colors[]{{.20f,.58f,1.f},{1.f,.40f,.10f},{.85f,.30f,1.f}};
    const bool charged=cockpit&&driftState>=2;
    if(charged){
        const auto color=colors[std::min(driftState,4u)-2];
        impl_->cockpitDriftColor=impl_->cockpitDriftAlpha<.005f?color:lerp(impl_->cockpitDriftColor,color,.13f);
    }
    impl_->cockpitDriftAlpha+=.13f*((charged?1.f:0.f)-impl_->cockpitDriftAlpha);
}
void RaceHud::drawCockpitDrift(Renderer& renderer,unsigned tick){
    if(impl_->cockpitDriftAlpha<.005f)return;
    const auto rgb=impl_->cockpitDriftColor;
    const uint32_t tint=(uint32_t(rgb.x*255.f)<<24)|(uint32_t(rgb.y*255.f)<<16)|(uint32_t(rgb.z*255.f)<<8)|0xff;
    const float pulse=.47f-.17f*std::cos(float(tick%108)*(6.2831853f/108.f));
    const float alpha=impl_->cockpitDriftAlpha*pulse;
    constexpr float width=175,height=104;
    renderer.drawScreenSpriteRegion(impl_->cockpitDrift,0,240-height,width,height,0,0,1,1,alpha,tint);
    renderer.drawScreenSpriteRegion(impl_->cockpitDrift,400-width,240-height,width,height,1,0,0,1,alpha,tint);
}
void RaceHud::resetBattleView(){impl_->battleMotion.reset();impl_->battle.points=impl_->battle.red=impl_->battle.blue=0;}
void RaceHud::setBattleView(BattleHudView view,unsigned tick){impl_->battle=view;
    if(view.enabled)impl_->battleMotion.step(view.points,view.red,view.blue,tick);}
uint8_t RaceHud::takeBattleCues(){return impl_->battleMotion.takeCues();}
bool RaceHud::load(){
    reset();bool valid=impl_->loadPlatformAssets();
    const auto& scenario=Kinoko::System::RaceConfig::Instance()->raceScenario();
    const bool battle=scenario.gameMode==Kinoko::System::RaceConfig::Scenario::GameMode::Battle;
    auto model=[](const char* path,bool dynamic=false){auto m=std::make_unique<Model>();if(!path||!m->load(path,dynamic))m.reset();return m;};
    impl_->box=model(ItemBoxModel);
    valid&=bool(impl_->box);
    if(impl_->box)bakeBoxEnvironment(*impl_->box,ItemBoxMaterials);
    impl_->itemShadows[0]=model("models/item_shadow_shell.gmdl");
    impl_->itemShadows[1]=model("models/item_shadow_banana.gmdl");
    for(const auto& shadow:impl_->itemShadows)valid&=bool(shadow);
    impl_->bulletShadow=std::make_unique<Model>();
    auto& shadow=*impl_->bulletShadow;
    shadow.vertexCount=BulletShadowPositions.size();shadow.indexCount=BulletShadowIndices.size();
    shadow.vertices=static_cast<Vertex*>(linearAlloc(shadow.vertexCount*sizeof(Vertex)));
    shadow.indices=static_cast<uint16_t*>(linearAlloc(shadow.indexCount*sizeof(uint16_t)));
    if(shadow.vertices&&shadow.indices){
        shadow.minimum=shadow.maximum=BulletShadowPositions[0];
        for(unsigned i=0;i<shadow.vertexCount;++i){
            const auto p=BulletShadowPositions[i];
            shadow.vertices[i]={p,{0,1,0},{0,0},{0,0},{255,255,255,255}};
            shadow.minimum={std::min(shadow.minimum.x,p.x),std::min(shadow.minimum.y,p.y),std::min(shadow.minimum.z,p.z)};
            shadow.maximum={std::max(shadow.maximum.x,p.x),std::max(shadow.maximum.y,p.y),std::max(shadow.maximum.z,p.z)};
        }
        std::memcpy(shadow.indices,BulletShadowIndices.data(),shadow.indexCount*sizeof(uint16_t));
        flushGpuData(shadow.vertices,shadow.vertexCount*sizeof(Vertex));
        flushGpuData(shadow.indices,shadow.indexCount*sizeof(uint16_t));
    }else impl_->bulletShadow.reset();
    impl_->bombCore=model("models/bomb_blast.gmdl");impl_->blastMaterials=bool(impl_->bombCore);
    valid&=bool(impl_->bombCore);
    if(impl_->bombCore){
        auto animation=std::make_unique<DriverAnimation>();
        if(animation->load("models/bomb_core.dskm",*impl_->bombCore)){
            // GPU commands consume vertex pointers after submission. Immutable
            // poses let concurrent explosions select different ages safely.
            impl_->bombFrameCount=std::min(86u,unsigned(animation->duration(0))+1);
            const size_t bytes=impl_->bombCore->vertexCount*sizeof(Vertex);
            impl_->bombFrames=static_cast<Vertex*>(linearAlloc(bytes*impl_->bombFrameCount));
            if(impl_->bombFrames){
                for(unsigned frame=0;frame<impl_->bombFrameCount;++frame){
                    animation->apply(*impl_->bombCore,0,float(frame),frame);
                    const auto& core=impl_->bombCore->submeshes[BombCoreSubmesh];
                    const Vec3 first=impl_->bombCore->vertices[impl_->bombCore->indices[core.first]].position;
                    Bounds bounds{first,first};
                    for(unsigned i=core.first+1;i<core.first+core.count;++i)
                        bounds.include(impl_->bombCore->vertices[impl_->bombCore->indices[i]].position);
                    impl_->bombBounds[frame]=bounds;
                    std::memcpy(impl_->bombFrames+frame*impl_->bombCore->vertexCount,impl_->bombCore->vertices,bytes);
                }
                // Losslessly weld vertices only when all pre-sampled ages
                // agree byte-for-byte. Independent explosions still use their
                // own immutable pose; no animation age or triangle is removed.
                auto& model=*impl_->bombCore;
                const auto remap=compactPoses(impl_->bombFrames,model.vertexCount,impl_->bombFrameCount);
                const unsigned unique=*std::max_element(remap.begin(),remap.end())+1;
                const size_t compactBytes=size_t(unique)*sizeof(Vertex)*impl_->bombFrameCount;
                if(auto* compact=static_cast<Vertex*>(linearAlloc(compactBytes))){
                    std::memcpy(compact,impl_->bombFrames,compactBytes);
                    linearFree(impl_->bombFrames);impl_->bombFrames=compact;
                } // Allocation failure retains the already compacted larger buffer.
                for(unsigned i=0;i<model.indexCount;++i)model.indices[i]=remap[model.indices[i]];
                if(model.staticEnvironment2){
                    std::vector<float> remapped(size_t(unique)*2);
                    for(unsigned i=0;i<model.vertexCount;++i){remapped[2*remap[i]]=model.staticEnvironment2[2*i];remapped[2*remap[i]+1]=model.staticEnvironment2[2*i+1];}
                    std::memcpy(model.staticEnvironment2,remapped.data(),remapped.size()*sizeof(float));
                    flushGpuData(model.staticEnvironment2,remapped.size()*sizeof(float));
                }
                model.vertexCount=unique;
                flushGpuData(model.indices,model.indexCount*sizeof(uint16_t));
                flushGpuData(impl_->bombFrames,compactBytes);
            }else valid=false;
        }else valid=false;
    }
    for(unsigned i=0;i<21;++i){
        const char* itemPath=i==12?"models/item_12.gmdl":ItemModels[i];
        if(itemPath){impl_->models[i]=model(itemPath,true);impl_->staticModels[i]=model(itemPath);valid&=bool(impl_->models[i])&&bool(impl_->staticModels[i]);}
        if(HudItems[i].path&&(i!=unsigned(ItemKind::Feather)||racePlatformFeature(PlatformFeature::Feather)))
            valid&=impl_->icons[i].load(HudItems[i].path);
        if((i==6||i==7||i==12||i==13||i==14||i==15)&&impl_->models[i]){
            char path[96];std::snprintf(path,sizeof path,"models/item_%u.dskm",i);
            auto animation=std::make_unique<DriverAnimation>();
            if(animation->load(path,*impl_->models[i])){animation->skinNormals(true);impl_->animations[i]=std::move(animation);}
            else valid=false;
        }
    }
    const bool meltdown=!battle&&scenario.itemMode==MeltdownItemMode;
    if((meltdown||racePlatformFeature(PlatformFeature::RedShellTrap))&&!impl_->trapRing.ready){
        constexpr unsigned n=redTrap::Size;
        auto pixels=std::make_unique<uint8_t[]>(4*n*n);
        redTrap::paint(pixels.get());
        impl_->trapRing.initRgba8(n,n,pixels.get(),4*n*n);
    }
    if((meltdown||racePlatformFeature(PlatformFeature::FirstPerson))&&impl_->staticModels[13]&&
       impl_->animations[13]&&impl_->animations[13]->matrixCount()==1)
        impl_->powSides=makeCockpitPowSides(*impl_->staticModels[13]);
    for(unsigned kind:{6u,7u,12u,13u,15u})if(impl_->animations[kind]&&impl_->staticModels[kind])
        impl_->animations[kind]->prepareObjectSkinning(*impl_->models[kind],impl_->staticModels[kind].get());
    if(meltdown){
        // Keep pickup meshes immutable while the same power acts on a racer.
        for(unsigned kind:{7u,8u,10u,11u,12u,13u,14u,15u}){
            const char* name=kind==8?"models/rain_8_000.gmdl":kind==10?"models/rain_10_000.gmdl":
                kind==11?"models/rain_11_000.gmdl":kind==12?"models/item_12.gmdl":ItemModels[kind];
            impl_->rainModels[kind]=model(name);
            valid&=bool(impl_->rainModels[kind]);
        }
        valid&=bool(impl_->powSides);
        if(auto& face=impl_->rainModels[13]){
            // Centre and cull the complete cockpit block, not just its front face.
            face->minimum.z=powRearOffset(*face)-face->maximum.z;
        }
    }
    if(meltdown||racePlatformFeature(PlatformFeature::GiantBanana)){
        auto peel=std::make_shared<Texture>();
        valid&=impl_->giantBananaIcon.loadMemory(GiantBananaIconData,sizeof(GiantBananaIconData));
        const bool peelReady=peel->loadMemory(GiantBananaPeelData,sizeof(GiantBananaPeelData));
        valid&=peelReady;
        constexpr unsigned banana=unsigned(ItemKind::Banana);
        Model* models[]{impl_->models[banana].get(),impl_->staticModels[banana].get()};
        for(unsigned i=0;i<std::size(models);++i){
            auto* source=models[i];if(!source||!peelReady)continue;
            auto& materials=impl_->giantBananaMaterials[i];
            materials.resize(source->submeshes.size());
            const int slot=int(source->textures.size());
            source->textures.push_back(peel);
            for(unsigned j=0;j<materials.size();++j)if(source->submeshes[j].texture==0){
                materials[j].flags=SubmeshOverride::Texture;
                materials[j].texture[0]=slot;materials[j].texture[1]=-1;
            }
        }
    }
    if(impl_->models[14]&&impl_->animations[14]){
        valid&=impl_->cloudMaterials.load("models/item_14.dobj");
        impl_->cloudColor=impl_->cloudMaterials.color("kumo");valid&=impl_->cloudColor>=0;
        impl_->cloudOverrides.resize(impl_->models[14]->submeshes.size());
        auto& bank=*impl_->animations[14];auto& cloud=*impl_->models[14];
        valid&=bank.prepareLitSkinning(cloud);
        // The local carrier keeps live lighting; other carriers use the immutable copy.
        // Both copies must use the same GPU palette/vertex coordinate convention.
        auto& fixed=*impl_->staticModels[14];
        auto fixedBank=std::make_unique<DriverAnimation>();
        valid&=fixedBank->load("models/item_14.dskm",fixed)&&fixedBank->prepareLitSkinning(fixed);
        // Unlit GPU indices are kept in normal.x; the shared CHR0 pose has identical slots.
        if(bank.gpuSkinned())bank.shareDrawVertices(cloud);
    }
    if(impl_->models[3]){bakeMaskUv(*impl_->models[3],FakeBoxMaterials);bakeBoxEnvironment(*impl_->models[3],FakeBoxMaterials);}
    if(impl_->staticModels[3]){bakeMaskUv(*impl_->staticModels[3],FakeBoxMaterials);bakeBoxEnvironment(*impl_->staticModels[3],FakeBoxMaterials);}
    if(!battle)for(unsigned i=1;i<=12;++i)valid&=impl_->ranks[i].load(HudRanks[i].path);
    for(unsigned i=0;i<10;++i)valid&=impl_->digits[i].load(HudDigits[i].path);
    for(unsigned i=0;i<HudExtraCount;++i)valid&=impl_->extras[i].load(HudExtras[i].path);
    for(unsigned i=0;i<BalloonNames.size();++i)valid&=impl_->names[i].load(BalloonNames[i].path);
    valid&=impl_->balloonLine.load(BalloonLinePath);
    if(battle){
        impl_->battle.enabled=true;
        for(unsigned team=0;team<2;++team)for(unsigned d=0;d<10;++d){
            valid&=impl_->battleDigits[team][d].load(BattleHudDigits[team][d].path);
            valid&=impl_->battlePersonal[team][d].load(BattleHudPersonalDigits[team][d].path);
        }
        for(unsigned team=0;team<2;++team)for(unsigned sign=0;sign<2;++sign)valid&=impl_->battleSigns[team][sign].load(BattleSignArt[team][sign].path);
        valid&=impl_->battleDash.load(BattleHudDash.path);
        if(scenario.battleType==1){
            impl_->coinStack=model("models/battle_hud_coin_stack.gmdl");
            valid&=bool(impl_->coinStack)&&impl_->coinStackBank.load("models/battle_hud_coin_stack.dobj");
            const int srt=impl_->coinStackBank.scroll("pile_coin");
            valid&=srt>=0;
            if(impl_->coinStack&&srt>=0){
                for(unsigned count=0;count<10;++count){auto& overrides=impl_->coinStackMaterials[count];
                    overrides.resize(impl_->coinStack->submeshes.size());
                    valid&=impl_->coinStackBank.material(-1,0,srt,float(count),-1,0,overrides.data(),unsigned(overrides.size()));
                }
            }
        }
    }
    return valid;
}
void RaceHud::pausePlatformAudio(bool paused){
    auto& m=*impl_;
    m.platformAudioPaused=paused;
    if(m.platformChannel>=0)ndspChnSetPaused(m.platformChannel,paused);
}
void RaceHud::stepWorld(const RaceItems& items,Vec3 cameraBackward,bool started,
                        const rd_glider::Flight* glider,float airspeed){
    auto& platform=*impl_;
    const bool comic=racePlatformFeature(PlatformFeature::ComicWords)&&ActiveN64Effects;
    const bool notices=racePlatformFeature(PlatformFeature::HitFeed);
    auto* objects=Kinoko::Kart::KartObjectManager::Instance();
    const bool gliderOwnsAudio=SoundSystem::instance().available()&&!platform.platformAudioPaused&&
        platform.stepGliderAudio(glider,airspeed);
    if(racePlatformFeature(PlatformFeature::AntiGravity)||racePlatformFeature(PlatformFeature::PurpleDrift)){
        const auto* movement=objects->object(0)->move();
        // Automatic driving charges in the CPU drift state, which also
        // supplies the spark tier to the race-audio frame and the effects.
        const bool ultra=movement->visualDriftState()==Kinoko::Kart::KartMove::DriftState::ChargedUmt;
        platform.stepPlatformAudio(movement->antiGravity(),ultra,movement->ultraTurboSerial(),gliderOwnsAudio);
    }
    if(comic||notices){
        using Status=Kinoko::Kart::eStatus;
        const auto& scenario=Kinoko::System::RaceConfig::Instance()->raceScenario();
        for(auto& label:platform.comicWords)if(label.remaining)--label.remaining;
        for(auto& label:platform.primaryWords)if(label.remaining)--label.remaining;
        for(auto& label:platform.hitLines)if(label.remaining)--label.remaining;
        std::array<std::optional<ItemKind>,12> incoming{},outgoing{};
        for(const auto& event:items.events()){
            if(event.player>=scenario.playerCount)continue;
            // The N64 3DS port's cpu_comic_3ds patch extends the original
            // per-kart primary word slot to CPU racers.
            if(comic&&event.action>=0){
                const bool spin=event.action==KartAction::Spin||event.action==KartAction::SpinSlow||
                    event.action==KartAction::FireSpin;
                if(spin&&event.player==0)
                    for(auto& label:platform.comicWords)if(label.drifting())label.remaining=0;
                const bool captionedBlast=event.item==ItemKind::Bobomb||event.item==ItemKind::BlueShell;
                if(!captionedBlast&&(event.effect==ItemEffect::Launch||event.effect==ItemEffect::Explosion||
                    event.effect==ItemEffect::Knockback)){
                    platform.word(Impl::Crash,{},18,0xffffffff,event.player);
                }
            }
            if(notices&&event.source<scenario.playerCount&&event.source!=event.player&&event.item!=ItemKind::None){
                if(event.source==0)outgoing[event.player]=event.item;
                if(event.player==0)incoming[event.source]=event.item;
            }
        }
        if(notices)for(unsigned i=0;i<scenario.playerCount;++i){
            // Star, Mega and Bullet contacts can commit directly in the kart pass.
            const auto* action=objects->object(i)->action();
            const unsigned serial=action->startCount(),attacker=action->lastAttacker();
            if(serial!=platform.hitActionSerial[i]&&attacker<scenario.playerCount&&attacker!=i){
                const int started=int(action->lastStarted());
                const auto item=started==KartAction::StarHit?ItemKind::Star:started==KartAction::MegaCrush?ItemKind::MegaMushroom:
                    started==KartAction::BulletHit?ItemKind::Bullet:ItemKind::None;
                if(i==0&&!incoming[attacker])incoming[attacker]=item;
                if(attacker==0&&!outgoing[i])outgoing[i]=item;
            }
            platform.hitActionSerial[i]=serial;
        }
        if(notices)for(unsigned i=1;i<scenario.playerCount;++i){
            if(outgoing[i])platform.hit(i,false,*outgoing[i]);
            if(incoming[i])platform.hit(i,true,*incoming[i]);
        }
        if(comic&&started)for(unsigned i=0;i<scenario.playerCount;++i){
            auto* kart=objects->object(i);
            const auto& status=kart->status();
            auto& state=platform.kartComic[i];
            const bool hidden=status.onBit(Status::InCannon,Status::InRespawn,Status::BeforeRespawn,Status::Bullet);
            if(hidden){
                state={};
                platform.primaryWords[i].remaining=0;
                if(i==0)for(auto& label:platform.comicWords)if(label.drifting())label.remaining=0;
            }else{
                const bool airborne=status.offBit(Status::TouchingGround);
                const bool hop=status.onBit(Status::Hop);
                // func_80036C5C gates the start of the manual hop at 20 of
                // 108 km/h in MK64. Compare in the Wii vehicle's speed scale.
                if(hop&&!state.hopping&&kart->move()->speed()>(20.f/108.f)*kart->move()->statBaseSpeed())
                    platform.word(Impl::Hop,{},24,0xffffffff,i);
                state.hopping=hop;
                if(airborne){
                    ++state.air;
                    state.rampAir|=status.onBit(Status::RampBoost);
                    state.hitAir|=status.onBit(Status::InAction);
                }else{
                    // MK64 counts 28 airborne updates, or 35 during a
                    // boost-ramp landing. Wii simulation updates at twice the rate.
                    if(!state.hitAir&&state.air>=(state.rampAir?70u:56u))
                        platform.word(Impl::Land,{},24,0xffffffff,i);
                    state.air=0;state.rampAir=false;state.hitAir=false;
                }
            }
        }
    }
    {
        auto& m=*impl_;int kind=-1,racer=-1;float nearest=ShellWarningRange;Vec3 position{};
        const auto& p=Kinoko::Kart::KartObjectManager::Instance()->object(0)->pos();
        if(started)for(const auto& a:items.actors()){
            if(!a.active||a.target!=0||a.explosion||a.scattered||
               (a.kind!=ItemKind::RedShell&&a.kind!=ItemKind::BlueShell))continue;
            const float distance=length(a.visualPosition()-Vec3{p.x,p.y,p.z});
            if(shellWarningInRange(distance)&&distance<=nearest){nearest=distance;kind=int(a.kind);position=a.visualPosition();}
        }
        // CtrlRaceChase 807e7260..7324 and807e8f18..9048 also warn of
        // powered racers behind us: Star, Bullet, Mega, then Thunder Cloud.
        // Keep targeted shells above this fallback, and omit team-mates.
        if(started&&kind<0){
            const auto& scenario=Kinoko::System::RaceConfig::Instance()->raceScenario();
            const auto& direction=Kinoko::Kart::KartObjectManager::Instance()->object(0)->move()->dir();
            float distanceLimit=PoweredWarningRangeSquared; // twice original distance, squared
            for(unsigned i=1;i<scenario.playerCount;++i){
                if(scenario.teams&&scenario.players[i].team==scenario.players[0].team)continue;
                const auto& h=items.hud(i);
                const int threat=h.star?9:h.bullet?15:h.mega?11:h.cloud?14:-1;
                if(threat<0)continue;
                auto* kart=Kinoko::Kart::KartObjectManager::Instance()->object(i);
                using St=Kinoko::Kart::eStatus;
                if(kart->state()->status().onBit( St::BeforeRespawn)||kart->state()->status().onBit(St::InCannon))continue;
                const auto& q=kart->pos();const Vec3 delta{q.x-p.x,q.y-p.y,q.z-p.z};
                if(dot(delta,{direction.x,direction.y,direction.z})>=0)continue;
                const float d=dot(delta,delta);
                if(poweredWarningInRange(d)&&d<distanceLimit){distanceLimit=d;kind=threat;racer=int(i);position={q.x,q.y,q.z};}
            }
        }
        m.warningRacer=racer;
        if(kind<0||kind!=m.warning)m.warningAudible=false;
        if(kind>=0){
            if(m.warning<0){m.warningAge=0;m.warningMotion={};}
            m.warningPosition=position;
            m.warning=kind;m.warningAlpha=ChaseAlpha[std::min(m.warningAge,5u)]/255.f;++m.warningAge;
        }else{m.warningAlpha=0;m.warning=-1;m.warningAge=0;}
    }
    for(unsigned i=0;i<Kinoko::System::RaceConfig::Instance()->raceScenario().playerCount;++i){
        const auto& effect=items.hud(i);
        auto* kart=Kinoko::Kart::KartObjectManager::Instance()->object(i);
        if(effect.bullet){
            const auto& sourceUp=kart->move()->smoothedUp();const Vec3 up{sourceUp.x,sourceUp.y,sourceUp.z};
            impl_->bulletUp[i]=impl_->wasBullet[i]?normalized(lerp(impl_->bulletUp[i],up,BulletUpSmoothing)):up;
        }
        impl_->wasBullet[i]=bool(effect.bullet);
        if(effect.cloud){
            auto& cloud=impl_->clouds[i];const auto& p=kart->pos();const auto& d=kart->move()->dir();
            const Vec3 position{p.x,p.y,p.z};const Vec3 direction=i==0?cameraBackward:Vec3{-d.x,-d.y,-d.z};
            if(!impl_->previousCloud[i]){
                // A passed cloud keeps flying from where it was (ItemObjKumo 0x807d8b5c).
                if(effect.cloudFrom<impl_->clouds.size()){cloud=impl_->clouds[effect.cloudFrom];cloud.transfer();}
                else cloud.spawn(position,direction);
            }
            cloud.step(position,direction,CloudDuration-std::min<unsigned>(CloudDuration,effect.cloud),
                kart->move()->hopPosY(),kart->state()->status().onBit(Kinoko::Kart::eStatus::BeforeRespawn));
        }
    }
    for(unsigned i=0;i<impl_->previousCloud.size();++i)impl_->previousCloud[i]=items.hud(i).cloud;
    auto& w=impl_->window;const auto& held=items.hud(0);
    // CtrlRaceItemWindow_calcSelf (0x807e4c54): the inventory item (+0x8c) with its
    // count as the picture variant, else the slot lock (+0x78) with variant 1. The
    // picture (fn_1_35073C 0x8083bea4) varies by count only for Triple Mushrooms
    // (kinoko_3 / kinoko_2 / kinoko). Deploying a held group (single or triple
    // shells and bananas) empties the inventory (ItemHolderPlayerb4_use 0x80788904),
    // so the window shows nothing for it and slides out.
    const ItemWindowPicture shown=itemWindowPicture(held);const ItemKind displayed=shown.kind;
    // The pop counter is consumed before a picture change can restart it.
    w.popFrame=w.pop;if(w.pop<9)++w.pop;
    // Every Golden Mushroom use restarts the pop (+0x238, set by activateMushroom).
    const uint16_t uses=items.mushroomUses(0);
    if(held.item==ItemKind::GoldenMushroom&&uses!=w.mushroomUses)w.pop=0;
    w.mushroomUses=uses;
    if(held.roulette){
        // Faces: next = the newest picture, curr = the one it replaced.
        if(!w.roulette){w.curr=ItemKind::None;w.next=held.rouletteIcon;}
        else if(held.rouletteIcon!=w.next){w.curr=w.next;w.next=held.rouletteIcon;}
        w.phase=items.roulette(0).phase;w.picture=~0u;
    }else if(displayed!=ItemKind::None){
        const uint8_t charges=shown.variant;
        const unsigned picture=unsigned(displayed)|(unsigned(shown.giantBanana)<<8)|(unsigned(charges)<<9);
        if(picture!=w.picture){w.picture=picture;w.pop=0;}
        w.kind=displayed;w.charges=charges;w.giantBanana=shown.giantBanana;
    }else w.picture=~0u;
    w.roulette=held.roulette;
    if(w.roulette)w.hitFeedReturn=HitFeedReturnTicks;
    else if(w.hitFeedReturn)--w.hitFeedReturn;
    // shouldHide (0x807e4afc): no roulette, no inventory item and no slot lock.
    if(!held.roulette&&displayed==ItemKind::None){if(w.state==3)w.state=0;}
    else if(w.state!=3)w.state=2;
    auto advance=[](int& state,float& slide){
        switch(state){
        case 1:slide=-1;break;
        case 3:slide=0;break;
        case 0:slide=std::fabs(slide)+.05f;if(slide>=1){slide=-1;state=1;}break;
        default:slide=-std::fabs(slide)+.05f;if(slide>=0){slide=0;state=3;}break;
        }
    };
    advance(w.state,w.slide);
    auto& b=impl_->base;
    if(started&&b.state!=3)b.state=2;
    advance(b.state,b.slide);
}
bool RaceHud::cloudPosition(unsigned player,Vec3& position)const {
    if(!impl_||player>=impl_->clouds.size()||!impl_->previousCloud[player])return false;
    position=impl_->clouds[player].modelPosition();
    return true;
}

bool RaceHud::cloudLight(unsigned player,Vec3& position,float& strength)const {
    strength=0.f;
    if(!cloudPosition(player,position)||!impl_->models[14]||!impl_->animations[14]||impl_->cloudColor<0)return false;
    // Read the same native kumo CLR0 frame as drawWorld. Frame zero has no
    // additive glow. Transfers keep the carrier's current flash and position.
    std::array<SubmeshOverride,4> overrides{};
    const auto count=impl_->cloudMaterials.shapeCount();
    if(count>overrides.size()||!impl_->cloudMaterials.material(-1,0,-1,0,impl_->cloudColor,
        impl_->clouds[player].flashFrame,overrides.data(),count))return false;
    for(unsigned i=0;i<count;++i)if(overrides[i].flags&SubmeshOverride::Add){
        const auto color=overrides[i].add;
        strength=std::max(strength,float(std::max({color&255u,(color>>8)&255u,(color>>16)&255u}))/255.f);
    }
    return strength>0.f;
}

bool RaceHud::bulletCaster(unsigned player,Renderer::ShadowCaster& caster,bool staticVolume)const{
    if(player>=impl_->wasBullet.size()||!impl_->wasBullet[player]||!impl_->models[15])return false;
    auto* kart=Kinoko::Kart::KartObjectManager::Instance()->object(player);
    if(!kart->move()->battleVisible()||kart->status().onBit(Kinoko::Kart::eStatus::BeforeRespawn,Kinoko::Kart::eStatus::InRespawn))return false;
    const auto& pose=kart->pose();Mtx_Identity(&caster.transform);
    for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)caster.transform.r[r].c[3-c]=pose[r,c];
    const auto& p=kart->pos();
    const Vec3 position=bulletVisualPosition({p.x,p.y,p.z},impl_->bulletUp[player],kart->bsp().initialYPos);
    caster.transform.r[0].w=position.x;caster.transform.r[1].w=position.y;caster.transform.r[2].w=position.z;
    caster.model=staticVolume?impl_->bulletShadow.get():player?impl_->staticModels[15].get():impl_->models[15].get();
    if(!caster.model)return false;
    caster.bounds={caster.model->minimum,caster.model->maximum};caster.hasBounds=true;
    const auto* bank=staticVolume?nullptr:impl_->animations[15].get();
    caster.palette=bank&&bank->gpuSkinned()?bank->palette():nullptr;
    caster.bones=caster.palette?bank->matrixCount():0;
    if(caster.palette)caster.bounds=bank->posedBounds();
    return true;
}
bool RaceHud::bulletEyeLight(unsigned player,Vec3& position,Vec3& direction)const{
    Renderer::ShadowCaster caster;if(!bulletCaster(player,caster))return false;
    // Centre of the two authored kill_eye_mat meshes in kart_killer.brres.
    const Vec3 eye{-6.7544403076171875f,-12.273685455322266f,-96.60007858276367f};
    const auto& m=caster.transform;
    position={m.r[0].x*eye.x+m.r[0].y*eye.y+m.r[0].z*eye.z+m.r[0].w,
              m.r[1].x*eye.x+m.r[1].y*eye.y+m.r[1].z*eye.z+m.r[1].w,
              m.r[2].x*eye.x+m.r[2].y*eye.y+m.r[2].z*eye.z+m.r[2].w};
    const auto& forward=Kinoko::Kart::KartObjectManager::Instance()->object(player)->bodyFront();
    direction=normalized(Vec3{forward.x,forward.y,forward.z},{0,0,1});return true;
}
void RaceHud::drawWorld(Renderer& renderer,const RaceItems& items,Vec3 viewer,unsigned tick,bool playerDynamicShadow,
                        const RaceCameraView* cockpit,const RaceCameraView& overheadView,unsigned viewed){
    std::optional<CockpitFrame> framing;
    if(cockpit){
        auto view=*cockpit;
        view.eye=renderer.cameraPosition();
        framing.emplace(view);
    }
    auto frameItem=[](const CockpitFrame& frame,C3D_Mtx& transform,const Bounds& localBounds,bool edge,
                      float rise=0.f,float verticalCenter=0.f,float edgeDepthBias=0.f){
        float rows[12];
        for(unsigned i=0;i<3;++i)for(unsigned j=0;j<4;++j)rows[i*4+j]=transform.r[i].c[3-j];
        const auto bounds=frame.project(localBounds,rows);
        Vec3 shift=cockpitItemOffset(frame,bounds,edge,verticalCenter);
        if(edgeDepthBias>0.f)shift+=frame.up*(edgeDepthBias*(bounds.maximum.z-bounds.minimum.z)*frame.vertical);
        if(rise>0.f){
            const float farDepth=bounds.maximum.z+dot(frame.forward,shift);
            const float bottom=bounds.minimum.y+dot(frame.up,shift);
            shift+=frame.up*(rise*(farDepth*frame.vertical*1.04f-bottom));
        }
        transform.r[0].w+=shift.x;transform.r[1].w+=shift.y;transform.r[2].w+=shift.z;
    };
    const auto overheadItem=[&](const Bounds& localBounds,float scale,float depthScale=1.f,float edgeDepthBias=0.f){
        const CockpitFrame frame(overheadView);
        const Vec3 x=frame.right*scale,y=frame.up*scale,z=frame.forward*(-scale*depthScale);
        const auto p=frame.eye;
        C3D_Mtx transform;Mtx_Identity(&transform);
        transform.r[0].x=x.x;transform.r[0].y=y.x;transform.r[0].z=z.x;transform.r[0].w=p.x;
        transform.r[1].x=x.y;transform.r[1].y=y.y;transform.r[1].z=z.y;transform.r[1].w=p.y;
        transform.r[2].x=x.z;transform.r[2].y=y.z;transform.r[2].z=z.z;transform.r[2].w=p.z;
        frameItem(frame,transform,localBounds,true,0.f,0.f,edgeDepthBias);
        return transform;
    };
    const auto bindItemSkin=[&](unsigned kind){
        const auto* bank=impl_->animations[kind].get();
        if(kind==14||!bank||!bank->gpuSkinned())return false;
        renderer.setSkinPalette(bank->palette(),bank->matrixCount(),21);
        return true;
    };
    const auto drawPosed=[&](unsigned kind,const Model& model,const C3D_Mtx& pose){
        const bool skinned=bindItemSkin(kind);
        renderer.draw(model,pose);
        if(skinned)renderer.setSkinPalette(nullptr,0,12);
    };
    const auto drawPowBlock=[&](const Model& pow,const C3D_Mtx& transform,const C3D_Mtx& sides,float rearOffset,bool animated){
        renderer.draw(*impl_->powSides,sides);
        auto rear=transform;
        Mtx_Translate(&rear,0,0,rearOffset,true);
        Mtx_Scale(&rear,-1,1,-1);
        // The Wii face's 200/255 vertex alpha otherwise lets the
        // opposite face show through the black panel and the logo.
        constexpr SubmeshOverride opaque{{},{1.f,1.f,1.f,255.f/200.f},{},0,0,SubmeshOverride::Tint};
        static constexpr SubmeshOverride faces[]={opaque,opaque};
        renderer.setOverrides(faces,std::size(faces));
        const bool skinned=animated&&bindItemSkin(13);
        renderer.draw(pow,rear);
        renderer.draw(pow,transform);
        if(skinned)renderer.setSkinPalette(nullptr,0,12);
        renderer.setOverrides(nullptr,0);
    };
    const auto drawItem=[&](unsigned kind,const Model& model,const C3D_Mtx& pose,bool giant,bool fixed){
        if(!giant){drawPosed(kind,model,pose);return;}
        const auto& materials=impl_->giantBananaMaterials[fixed?1:0];
        renderer.setOverrides(materials.data(),unsigned(materials.size()));
        renderer.draw(model,pose);
        renderer.setOverrides(nullptr,0);
    };
    std::array<bool,21> needed{};
    for(const auto& actor:items.actors())if(actor.active&&unsigned(actor.kind)<needed.size()&&!(actor.rainPickup&&impl_->rainModels[unsigned(actor.kind)])&&
        !(actor.kind==ItemKind::Bobomb&&actor.explosion)&&dot(actor.position-viewer,actor.position-viewer)<22000.f*22000.f)
        needed[unsigned(actor.kind)]=true;
    for(unsigned player=0;player<Kinoko::System::RaceConfig::Instance()->raceScenario().playerCount;++player){
        const auto& effect=items.hud(player);needed[15]|=bool(effect.bullet);needed[14]|=bool(effect.cloud);
        if(effect.deployed&&unsigned(effect.heldKind)<needed.size())needed[unsigned(effect.heldKind)]=true;
    }
    auto* viewedKart=Kinoko::Kart::KartObjectManager::Instance()->object(viewed);
    const auto blooper=items.blooperVisual(viewed,unsigned(viewedKart->param()->stats().weightClass));
    if(!framing||!blooper.clip)impl_->blooperGround.reset();
    needed[12]=blooper.clip!=nullptr;
    needed[13]=items.hud(viewed).pow&&items.hud(viewed).pow<=158;
    for(unsigned i=0;i<21;++i)if(i!=14&&needed[i]&&impl_->animations[i]){
        if(i==12){
            auto& animation=*impl_->animations[i];const int clip=animation.find(blooper.clip);
            if(clip>=0){
                animation.clearPoseTransition();
                if(!std::strcmp(blooper.clip,"attack_end")&&(impl_->blooperEndAge==~0u||blooper.frame<impl_->blooperEndAge)){
                    const int attack=animation.find("attack");
                    if(attack>=0){
                        const auto* old=animation.pose(attack,float(items.blooperEndAttackFrame(viewed)),tick);
                        const Vec3 oldRoot{old[3],old[7],old[11]};
                        const auto* next=animation.pose(clip,0,tick);
                        impl_->blooperEndOffset=oldRoot-Vec3{next[3],next[7],next[11]};
                    }
                }
                impl_->blooperEndAge=!std::strcmp(blooper.clip,"attack_end")?blooper.frame:~0u;
                animation.apply(*impl_->models[i],clip,float(blooper.frame),tick);
                animation.apply(*impl_->staticModels[i],clip,float(blooper.frame),tick);
            }
            continue;
        }
        if(i==13){
            const unsigned left=items.hud(viewed).pow;if(!left||left>158)continue;
            const char* name=left>110?"attack1":left>60?"attack2":"attack3";
            const unsigned start=left>110?158:left>60?110:60;
            const int clip=impl_->animations[i]->find(name);
            if(clip>=0){impl_->animations[i]->apply(*impl_->models[i],clip,float(start-left),tick);impl_->animations[i]->apply(*impl_->staticModels[i],clip,float(start-left),tick);}
            continue;
        }
        int clip=impl_->animations[i]->find(i==6?"wait_a":"wait");
        // Reduced quality: one pose per animationStep ticks (apply reuses it).
        const unsigned step=renderQuality().animationStep,poseTick=step?tick/step*step:tick;
        impl_->animations[i]->apply(*impl_->models[i],clip<0?0:clip,float(poseTick),poseTick);
        impl_->animations[i]->apply(*impl_->staticModels[i],clip<0?0:clip,float(poseTick),poseTick);
    }
    const auto& quality=renderQuality();const Vec3 camera=renderer.cameraPosition();
    // Both meshes are the original closed shadow volumes. Gather their
    // transforms once and resolve overlapping items in one stencil pass,
    // before drawing the item models, so they cannot shade themselves.
    std::array<Renderer::ShadowVolume,RaceItems::MaxActors+RaceItems::MaxRacers*3> shadows{};
    unsigned shadowCount=0;
    auto shadow=[&](ItemKind kind,Vec3 position,const HeldItemVisual& pose){
        const float factor=itemShadowScale(kind);if(!factor)return;
        const auto& model=impl_->itemShadows[kind==ItemKind::Banana||kind==ItemKind::TripleBanana?1:0];
        if(!model)return;
        const Vec3 x=pose.right*(pose.scale.x*factor),y=pose.up*pose.scale.y,z=pose.forward*(pose.scale.z*factor);
        C3D_Mtx t;Mtx_Identity(&t);
        t.r[0].x=x.x;t.r[0].y=y.x;t.r[0].z=z.x;t.r[0].w=position.x;
        t.r[1].x=x.y;t.r[1].y=y.y;t.r[1].z=z.y;t.r[1].w=position.y;
        t.r[2].x=x.z;t.r[2].y=y.z;t.r[2].z=z.z;t.r[2].w=position.z;
        if(renderer.visible(*model,t))shadows[shadowCount++]={model.get(),t};
    };
    for(const auto& actor:items.actors())if(actor.active&&!actor.explosion&&!actor.fade&&
        dot(actor.position-viewer,actor.position-viewer)<22000.f*22000.f)
        shadow(actor.kind,actor.visualPosition(),releasedItemVisual(actor));
    for(unsigned player=0;player<Kinoko::System::RaceConfig::Instance()->raceScenario().playerCount;++player){
        const auto& effect=items.hud(player);if(!effect.deployed)continue;
        for(unsigned slot=0;slot<3;++slot)if(effect.heldMask&(1u<<slot)){
            auto pose=items.heldItemVisual(player,slot);
            if(spinningShell(effect.heldKind)){
                const float spin=shellVisualSpin(items.frame());
                pose.forward=pose.forward*std::cos(spin)+pose.right*std::sin(spin);
                pose.right=cross(pose.up,pose.forward);
            }
            shadow(effect.heldKind,items.heldItemPosition(player,slot),pose);
        }
    }
    if(impl_->bulletShadow)for(unsigned i=0;i<Kinoko::System::RaceConfig::Instance()->raceScenario().playerCount;++i){
        if(!items.hud(i).bullet||(i==0&&playerDynamicShadow))continue;
        Renderer::ShadowCaster caster;
        if(bulletCaster(i,caster)&&renderer.visible(*impl_->bulletShadow,caster.transform))
            shadows[shadowCount++]={impl_->bulletShadow.get(),caster.transform};
    }
    renderer.drawShadowVolumes(shadows.data(),shadowCount,.5f);
    bool boxesInRange=false;
    if(impl_->box)for(const auto& box:items.boxes())if(box.active&&dot(box.position-viewer,box.position-viewer)<20000.f*20000.f){
        const auto pose=itemBoxPose(box);
        C3D_Mtx t;Mtx_Identity(&t);Mtx_Translate(&t,pose.position.x,pose.position.y,pose.position.z,true);
        // EGG makeRT({angle,0,angle}) = Rz * Rx; model origin stays at its
        // authored hover center, including on ramps and airborne box rows.
        Mtx_RotateZ(&t,pose.angle,true);Mtx_RotateX(&t,pose.angle,true);
        Mtx_Scale(&t,pose.scale.x,pose.scale.y,pose.scale.z);
        boxesInRange=true;
        // The box mesh is never deformed: a box wholly outside the view
        // frustum produces no fragments, so skip its material passes.
        if(!renderer.visible(*impl_->box,t))continue;
        const bool full=fullBoxDetail(pose.position,viewer);
        const auto& model=*impl_->box;
        const float ratio=quality.reduced?RenderQuality::screenRatio({model.minimum,model.maximum},t,camera):1.f;
        if(!full&&ratio<quality.minScreenRatio)continue;
        const float environment=boxEnvironmentBlend(pose.position,viewer);
        drawBox(renderer,model,ItemBoxMaterials,ItemBoxInnerSRT,t,tick,boxSparkleBlend(ratio,quality.boxSparkleRatio,environment),environment);
    }
    // Leave the uniforms as the last drawBox would, whether or not any was drawn.
    if(boxesInRange){renderer.clearEnvironmentUv();renderer.setUvOffset(0,0);}
    if(impl_->trapRing.ready){
        std::array<Renderer::WorldQuad,16> rings{};
        unsigned count=0;
        C3D_Mtx identity;Mtx_Identity(&identity);
        const auto frustum=renderer.modelFrustum(identity);
        for(const auto& a:items.actors()){
            if(!redTrap::visible(a)||dot(a.position-viewer,a.position-viewer)>14000.f*14000.f)continue;
            constexpr float extent=redTrap::HalfWidth+8.f;
            const Vec3 reach{extent,extent,extent},p=redTrap::ground(a);
            if(!frustum.intersects({p-reach,p+reach}))continue;
            auto& q=rings[count++];
            const auto corners=redTrap::corners(a);
            std::copy(corners.begin(),corners.end(),q.corner);
            q.rgba=0xffffff00u|uint32_t(255.f*redTrap::strength(a,tick)+.5f);
            if(count==rings.size()){renderer.drawWorldQuads(impl_->trapRing,rings.data(),count);count=0;}
        }
        if(count)renderer.drawWorldQuads(impl_->trapRing,rings.data(),count);
    }
    for(const auto& actor:items.actors())if(actor.active&&unsigned(actor.kind)<21&&dot(actor.position-viewer,actor.position-viewer)<22000.f*22000.f){
        const bool blast=(actor.kind==ItemKind::Bobomb||actor.kind==ItemKind::BlueShell)&&actor.explosion;
        const bool fullFake=actor.kind==ItemKind::FakeBox&&fullBoxDetail(actor.visualPosition(),viewer);
        const bool pickup=actor.rainPickup&&impl_->rainModels[unsigned(actor.kind)];
        auto& model=blast?impl_->bombCore:pickup?impl_->rainModels[unsigned(actor.kind)]:impl_->staticModels[unsigned(actor.kind)];
        if(!model)continue;
        struct FadeScope {
            bool active;
            explicit FadeScope(unsigned left):active(left!=0){
                if(active)Renderer::setItemOpacity(uint8_t(255*left/ItemActor::FadeTicks));
            }
            ~FadeScope(){if(active)Renderer::setItemOpacity(255);}
        } fade(actor.fade);
        Vertex* originalVertices=model->vertices;
        if(blast&&impl_->bombFrames)model->vertices=impl_->bombFrames+std::min(unsigned(actor.age),impl_->bombFrameCount-1)*model->vertexCount;
        Vec3 position=actor.visualPosition();
        C3D_Mtx t;
        if(actor.kind==ItemKind::FakeBox){
            fakeBoxTransform(t,position,{actor.scale,actor.scale,actor.scale},actor.age);
            if(fullFake||!quality.tooSmall({model->minimum,model->maximum},t,camera))drawBox(renderer,*model,FakeBoxMaterials,FakeBoxInnerSRT,t,tick,true,boxEnvironmentBlend(position,viewer));
            model->vertices=originalVertices;continue;
        }
        auto visual=releasedItemVisual(actor);
        if(pickup){
            const auto span=model->maximum-model->minimum;
            const float extent=std::max({1.f,span.x,span.y,span.z});
            const float size=actor.kind==ItemKind::MegaMushroom?188.f:actor.kind==ItemKind::Bullet?178.f:136.f;
            const float scale=size/extent;
            visual.scale={scale,scale,scale};
            const auto center=(model->minimum+model->maximum)*.5f;
            position=position-(visual.right*center.x+visual.forward*center.z)*scale+
                visual.up*(8.f-actor.terrainRadius-model->minimum.y*scale);
        }
        if(actor.giantBanana)position=giantBananaVisualPosition(position,visual);
        const auto x=visual.right*visual.scale.x,y=visual.up*visual.scale.y,z=visual.forward*visual.scale.z;
        Mtx_Identity(&t);
        t.r[0].x=x.x;t.r[0].y=y.x;t.r[0].z=z.x;t.r[0].w=position.x;
        t.r[1].x=x.y;t.r[1].y=y.y;t.r[1].z=z.y;t.r[1].w=position.y;
        t.r[2].x=x.z;t.r[2].y=y.z;t.r[2].z=z.z;t.r[2].w=position.z;
        // Immutable released meshes have valid authored bounds. Animated
        // items and blast poses retain their existing full draw path.
        if((blast||(!pickup&&impl_->animations[unsigned(actor.kind)])||renderer.visible(*model,t))&&
           !quality.tooSmall({model->minimum,model->maximum},t,camera)){
            if(blast){
                if(impl_->blastMaterials)blast::drawBlast(renderer,*model,t,actor.age,actor.kind==ItemKind::BlueShell);
                else renderer.draw(*model,t);
            }else if(pickup&&actor.kind==ItemKind::Pow){
                // Faces are baked at Y=-400, sides are in bone-local space.
                auto sides=t;
                Mtx_Translate(&sides,0,-400.f,0,true);
                drawPowBlock(*model,t,sides,powRearOffset(*model),false);
            }else if(pickup)renderer.draw(*model,t);
            else drawItem(unsigned(actor.kind),*model,t,actor.giantBanana,true);
        }
        model->vertices=originalVertices;
    }
    if(blooper.clip&&impl_->models[12]&&impl_->animations[12]){
        // GessoScreen::UpdateModel anchors the model to the racer position:
        // start (0,150,-100), attack (0,180,-weightDistance), weight scale.
        // Its original CHR0 carries the entry, tentacles and squirt movement.
        // Retail attack_end blends out the difference from the interrupted
        // attack root over ten frames (807d5a9c: blend step .1).
        const Vec3 delta=!std::strcmp(blooper.clip,"attack_end")?
            impl_->blooperEndOffset*(blooper.scale*std::max(0.f,1.f-blooper.frame*.1f)):Vec3{};
        const auto& view=renderer.viewFrustum().view;
        auto* anchorKart=Kinoko::Kart::KartObjectManager::Instance()->object(blooper.player);
        const auto& direction=anchorKart->move()->dir();
        // HasCamera uses that camera's direction; CPUs use -Movement::dir.
        // The original orthonormalization retains world-up, not camera pitch.
        const Vec3 back=blooper.player==viewed?Vec3{view.r[2].x,view.r[2].y,view.r[2].z}:
                                                    Vec3{-direction.x,-direction.y,-direction.z};
        const Vec3 up{0,1,0},right=normalized(cross(up,back),{1,0,0}),z=cross(right,up);
        const auto& anchor=anchorKart->pos();
        const Vec3 position=Vec3{anchor.x,anchor.y,anchor.z}+up*blooper.up-z*blooper.forward+
                            right*delta.x+up*delta.y+z*delta.z;
        C3D_Mtx transform;Mtx_Identity(&transform);
        const Vec3 x=(framing?framing->right:right)*blooper.scale;
        const Vec3 y=(framing?framing->up:up)*blooper.scale;
        const Vec3 scaledZ=(framing?-framing->forward:z)*blooper.scale;
        transform.r[0].x=x.x;transform.r[0].y=y.x;transform.r[0].z=scaledZ.x;transform.r[0].w=position.x;
        transform.r[1].x=x.y;transform.r[1].y=y.y;transform.r[1].z=scaledZ.y;transform.r[1].w=position.y;
        transform.r[2].x=x.z;transform.r[2].y=y.z;transform.r[2].z=scaledZ.z;transform.r[2].w=position.z;
        if(framing){
            const auto& animation=*impl_->animations[12];
            frameItem(*framing,transform,animation.posedBounds(),false,blooperCockpitExit(blooper),.18f);
            float rows[12];
            for(unsigned i=0;i<3;++i)for(unsigned j=0;j<4;++j)rows[i*4+j]=transform.r[i].c[3-j];
            const auto* move=viewedKart->move();
            const auto& roadUp=move->smoothedUp();
            const Vec3 contact=cockpitGroundLift(animation.posedBounds(),rows,
                move->antiGravity()?Vec3{roadUp.x,roadUp.y,roadUp.z}:up);
            const Vec3 lift=impl_->blooperGround.step(contact,tick);
            transform.r[0].w+=lift.x;transform.r[1].w+=lift.y;transform.r[2].w+=lift.z;
        }
        drawPosed(12,*impl_->staticModels[12],transform);
    }
    if(items.hud(viewed).pow&&items.hud(viewed).pow<=158&&impl_->models[13]){
        const auto& pose=Kinoko::Kart::KartObjectManager::Instance()->object(viewed)->pose();
        // Retail PowObj uses inverse-view up250, back-30 (=look forward30),
        // uniform1.3 scale. Its authored CHR0 performs the three block stomps.
        if(framing&&impl_->animations[13]){
            const auto& pow=*impl_->staticModels[13];
            const auto& animation=*impl_->animations[13];
            Bounds volume=animation.posedBounds();
            if(impl_->powSides){
                const float rearOffset=powRearOffset(pow);
                const auto* pose=animation.palette();
                volume.minimum.z=std::min(volume.minimum.z,rearOffset-pow.maximum.z);
                // The one original bone animates X and Y; use the width
                // scale for depth so the whole block shrinks on the final hit.
                const auto transform=overheadItem(volume,1.3f,pose[0],.35f);
                auto sides=transform;
                Mtx_Translate(&sides,pose[3],pose[7],pose[11],true);
                Mtx_Scale(&sides,pose[0],pose[5],pose[10]);
                drawPowBlock(pow,transform,sides,rearOffset,true);
            }else drawPosed(13,pow,overheadItem(volume,1.3f));
        }else{
            const bool skinned=bindItemSkin(13);
            renderer.drawCameraFacing(*impl_->staticModels[13],{pose[0,3],pose[1,3],pose[2,3]},250.f,30.f,1.3f);
            if(skinned)renderer.setSkinPalette(nullptr,0,12);
        }
    }
    for(unsigned i=0;i<Kinoko::System::RaceConfig::Instance()->raceScenario().playerCount;++i){
        const auto& effect=items.hud(i);
        const bool orbit=effect.deployed;
        if(!effect.bullet&&!effect.cloud&&!orbit)continue;
        auto* kart=Kinoko::Kart::KartObjectManager::Instance()->object(i);const auto& source=kart->pose();
        C3D_Mtx body;Mtx_Identity(&body);for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)body.r[r].c[3-c]=source[r,c];
        if(effect.bullet&&impl_->models[15]){
            const auto& p=kart->pos();
            const Vec3 position=bulletVisualPosition({p.x,p.y,p.z},impl_->bulletUp[i],kart->bsp().initialYPos);
            auto t=body;t.r[0].w=position.x;t.r[1].w=position.y;t.r[2].w=position.z;
            drawPosed(15,*(i==0?impl_->models[15]:impl_->staticModels[15]),t);
        }
        if(effect.cloud&&impl_->models[14]&&impl_->animations[14]){
            const auto& cloud=impl_->clouds[i];
            auto& animation=*impl_->animations[14];
            const int clip=animation.find("kumo");
            animation.apply(*impl_->models[14],clip<0?0:clip,float(cloud.animationFrame),tick);
            const auto z=cloud.facing,x=normalized(cross({0,1,0},z),{1,0,0}),y=cross(z,x),pCloud=cloud.modelPosition();
            C3D_Mtx t;Mtx_Identity(&t);
            t.r[0].x=x.x;t.r[0].y=y.x;t.r[0].z=z.x;t.r[0].w=pCloud.x;
            t.r[1].x=x.y;t.r[1].y=y.y;t.r[1].z=z.y;t.r[1].w=pCloud.y;
            t.r[2].x=x.z;t.r[2].y=y.z;t.r[2].z=z.z;t.r[2].w=pCloud.z;
            Mtx_Scale(&t,ThunderCloudVisual::ModelScale,ThunderCloudVisual::ModelScale,ThunderCloudVisual::ModelScale);
            impl_->cloudMaterials.material(-1,0,-1,0,impl_->cloudColor,cloud.flashFrame,
                impl_->cloudOverrides.data(),unsigned(impl_->cloudOverrides.size()));
            renderer.setOverrides(impl_->cloudOverrides.data(),unsigned(impl_->cloudOverrides.size()));
            // The original eyes and bolt have separate local bones. Bind this
            // cloud's CHR0 palette, then clear it before the next world item.
            if(animation.gpuSkinned())renderer.setSkinPalette(animation.palette(),animation.matrixCount(),21);
            if(framing&&i==viewed)t=overheadItem(animation.posedBounds(),ThunderCloudVisual::ModelScale);
            renderer.draw(*(i==0?impl_->models[14]:impl_->staticModels[14]),t);
            renderer.setSkinPalette(nullptr,0,12);renderer.setOverrides(nullptr,0);
        }
        unsigned orbitModel=effect.heldKind==ItemKind::TripleGreenShell?0:effect.heldKind==ItemKind::TripleRedShell?1:effect.heldKind==ItemKind::TripleBanana?2:unsigned(effect.heldKind);
        auto& heldModel=i==0?impl_->models[orbitModel]:impl_->staticModels[orbitModel];
        if(orbit&&heldModel)for(unsigned n=0;n<3;++n)if(effect.heldMask&(1u<<n)){
            Vec3 position=items.heldItemPosition(i,n);
            auto visual=items.heldItemVisual(i,n);
            if(effect.heldGiantBanana)position=giantBananaVisualPosition(position,visual);
            if(spinningShell(effect.heldKind)){
                // Triples already carry their own source spin in heldItemVisual.
                const float spin=shellVisualSpin(items.frame());
                visual.forward=visual.forward*std::cos(spin)+visual.right*std::sin(spin);
                visual.right=cross(visual.up,visual.forward);
            }
            if(orbitModel==unsigned(ItemKind::FakeBox)){
                C3D_Mtx t;fakeBoxTransform(t,position,visual.scale,tick);
                const auto& boxModel=i==0?impl_->models[3]:impl_->staticModels[3];
                drawBox(renderer,*boxModel,FakeBoxMaterials,FakeBoxInnerSRT,t,tick,true,i==0?1.f:boxEnvironmentBlend(position,viewer));continue;
            }
            const auto x=visual.right*visual.scale.x,y=visual.up*visual.scale.y,z=visual.forward*visual.scale.z;
            C3D_Mtx t;Mtx_Identity(&t);
            t.r[0].x=x.x;t.r[0].y=y.x;t.r[0].z=z.x;t.r[0].w=position.x;
            t.r[1].x=x.y;t.r[1].y=y.y;t.r[1].z=z.y;t.r[1].w=position.y;
            t.r[2].x=x.z;t.r[2].y=y.z;t.r[2].z=z.z;t.r[2].w=position.z;
            drawItem(orbitModel,*heldModel,t,effect.heldGiantBanana,i!=0);
        }
    }
}
bool RaceHud::notificationWarning(bool& lit)const{
    lit=impl_->warningMotion.lightFrame<10.f;
    return impl_->warning>=0&&impl_->warningAudible;
}
bool RaceHud::notificationCloudLit()const{return impl_->previousCloud[0]&&impl_->clouds[0].flashFrame>0.f;}
bool RaceHud::chaseWarningAudio(float& pan,float& rate)const{
    pan=impl_->warningPan;rate=impl_->warningRate;
    return impl_->warning>=0&&impl_->warningAudible;
}
bool RaceHud::mapRacerWarning(int& racer,float& alpha,float& angle)const{
    racer=impl_->warningRacer;alpha=impl_->warningAlpha;angle=impl_->warningMotion.lightAngle();
    return impl_->warning>=0&&impl_->warningAudible&&racer>0;
}
namespace {
Renderer::WorldQuad flatWorldQuad(Vec3 center,Vec3 right,float width,float height,uint32_t rgba){
    const Vec3 across=right*(width*.5f),up={0,height*.5f,0};
    return {{center-across+up,center+across+up,center-across-up,center+across-up},0,1,rgba};
}
Vec3 wordRight(Vec3 camera,Vec3 point){
    return normalized(cross({0,1,0},camera-point),{1,0,0});
}

HoverGlowRoad hoverGlowRoad(const Kinoko::Kart::KartObject& kart,unsigned wheel){
    const auto& tire=*kart.tirePhysics(wheel);
    const auto& contact=kart.collisionData(wheel);
    const auto& edge=tire.wheelEdgePos();
    const Vec3 point{edge.x,edge.y,edge.z};
    const auto& rawUp=kart.move()->smoothedUp();
    const Vec3 up=normalized({rawUp.x,rawUp.y,rawUp.z},{0,1,0});
    if(contact.bFloor){
        const auto& normal=contact.floorNrm;
        return {point,normalized({normal.x,normal.y,normal.z},up),1.f};
    }
    const float reach=hoverGlowReach(tire.effectiveRadius()*kart.scale().y);
    if(reach<=0.f)return {};
    auto* course=Kinoko::Field::CourseColMgr::Instance();
    auto* savedNoBounce=course->noBounceWallInfo();
    course->clearNoBounceWallInfo();
    Kinoko::Field::CollisionInfo floor{};
    Kinoko::Field::KCLTypeMask mask=0;
    const bool hit=Kinoko::Field::CollisionDirector::Instance()->checkSphereFull(
        reach,edge,edge+Kinoko::EGG::Vector3f(up.x,up.y,up.z)*reach,
        KCL_TYPE_DRIVER_FLOOR,&floor,&mask,0);
    course->setNoBounceWallInfo(savedNoBounce);
    if(!hit||!(mask&KCL_TYPE_DRIVER_FLOOR))return {};
    return hoverGlowFromProbe(point,up,reach,
        normalized({floor.floorNrm.x,floor.floorNrm.y,floor.floorNrm.z},up),floor.floorDist);
}
}
void RaceHud::drawHoverGlows(Renderer& renderer,const VehicleAnimation* local,
        const std::array<const Model*,4>& localWheels,const RacerVisuals& opponents){
    if(!impl_->hoverGlow.ready)return;
    std::array<Renderer::WorldQuad,12*4*2> glows{};
    unsigned glowCount=0;
    auto* objects=Kinoko::Kart::KartObjectManager::Instance();
    const Vec3 camera=renderer.cameraPosition();
    const bool purpleDrift=racePlatformFeature(PlatformFeature::PurpleDrift);
    const auto world=[](const auto& v){return Vec3{v.x,v.y,v.z};};
    for(unsigned player=0;player<=opponents.count();++player){
        const auto* vehicle=player==0?local:opponents.visibleHoverVehicle(player-1);
        if(!vehicle)continue;
        const auto opacity=hoverGlowOpacity(vehicle->hoverPose());
        if(opacity.ground<=0.f&&opacity.wheel<=0.f)continue;
        const auto* kart=objects->object(player);
        using Status=Kinoko::Kart::eStatus;
        const auto& status=kart->status();
        if(status.onBit(Status::HalfpipeMidair,Status::BeforeRespawn,Status::InRespawn))continue;
        const bool cannonFlight=status.onBit(Status::InCannon);
        if(cannonFlight&&!kart->move()->antiGravity())continue;
        const bool purple=purpleDrift&&kart->move()->visualDriftState()==Kinoko::Kart::KartMove::DriftState::ChargedUmt;
        const uint32_t hue=purple?0xf05df900u:0x63d5ff00u;
        for(unsigned i=0;i<vehicle->wheelCount();++i){
            const auto* model=player==0?localWheels[vehicle->modelIndex(i)]:opponents.visibleHoverWheel(player-1,i);
            if(!model)continue;
            // Cannon flight has a wheel-local glow and no supporting road to light.
            const auto road=cannonFlight?HoverGlowRoad{}:hoverGlowRoad(*kart,i);
            const auto lightOpacity=hoverGlowAtWheel(opacity,road.strength,cannonFlight);
            if(lightOpacity.ground<=0.f&&lightOpacity.wheel<=0.f)continue;
            const auto& wheel=vehicle->wheel(i);
            const Vec3 pivot{wheel.r[0].w,wheel.r[1].w,wheel.r[2].w};
            const Vec3 localCenter=(model->minimum+model->maximum)*.5f;
            const Vec3 extents=(model->maximum-model->minimum)*.5f;
            const Vec3 x{wheel.r[0].x,wheel.r[1].x,wheel.r[2].x};
            const Vec3 y{wheel.r[0].y,wheel.r[1].y,wheel.r[2].y};
            const Vec3 z{wheel.r[0].z,wheel.r[1].z,wheel.r[2].z};
            const Vec3 center=pivot+x*localCenter.x+y*localCenter.y+z*localCenter.z;
            const float scale=vehicle->visualScale().y;
            const Vec3 axle=x*extents.x,tireY=y*extents.y,tireZ=z*extents.z;
            const float radius=std::max(length(tireY),length(tireZ));
            auto light=[&](Vec3 p,Vec3 a,Vec3 b,float alpha){
                if(alpha*255.f<1.f)return;
                glows[glowCount++]={{p-a+b,p+a+b,p-a-b,p+a-b},0,1,hue|unsigned(alpha*255.f)};
            };
            if(lightOpacity.ground>0.f){
                const Vec3 up=road.normal;
                const Vec3 point=center+up*(1.5f*scale-dot(center-road.point,up));
                const Vec3 forward=normalized(tangent(world(kart->move()->smoothedForward()),up),{0,0,1});
                const Vec3 right=normalized(cross(up,forward),{1,0,0});
                light(point,right*(radius*2.05f),forward*(radius*2.05f),lightOpacity.ground);
            }
            const Vec3 up=cannonFlight?world(kart->move()->smoothedUp()):road.normal;
            const Vec3 towardCamera=normalized(camera-center,up);
            const Vec3 wheelLight=hoverWheelGlowCenter(center,towardCamera,axle,tireY,tireZ,1.5f*scale);
            const auto facing=renderer.cameraFacing(wheelLight,radius*1.43f);
            light(wheelLight,{facing.r[0].x,facing.r[1].x,facing.r[2].x},
                {facing.r[0].y,facing.r[1].y,facing.r[2].y},lightOpacity.wheel);
        }
    }
    renderer.drawWorldQuads(impl_->hoverGlow,glows.data(),glowCount,true);
}
void RaceHud::syncComicSpins(const KartFxSlots& effects,unsigned racerCount){
    if(!racePlatformFeature(PlatformFeature::ComicWords)||!n64EffectEnabled(N64Effect::Spin))return;
    const auto* objects=Kinoko::Kart::KartObjectManager::Instance();
    for(unsigned i=0;i<std::min(racerCount,unsigned(impl_->comicSpins.size()));++i){
        auto& spin=impl_->comicSpins[i];
        const unsigned mask=effects.spinMask(i);
        if(!mask)spin={};
        else if(mask&~spin.mask)spin={mask,0,objects->object(i)->action()->spinLeft()};
        else {spin.mask=mask;++spin.age;}
    }
}
void RaceHud::stepComicDrift(bool racing){
    if(!racePlatformFeature(PlatformFeature::ComicWords)||!n64EffectEnabled(N64Effect::Drift)||!racing)return;
    using Status=Kinoko::Kart::eStatus;
    const auto* kart=Kinoko::Kart::KartObjectManager::Instance()->object(0);
    const auto& status=kart->status();
    if(status.onBit(Status::InCannon,Status::InRespawn,Status::BeforeRespawn,Status::Bullet))return;
    auto& state=impl_->kartComic[0];
    if(status.offBit(Status::DriftManual,Status::DriftAuto)&&
            kart->move()->visualDriftState()==Kinoko::Kart::KartMove::DriftState::NotDrifting){
        state.driftSpawn=0;
        state.driftCharged=false;
        return;
    }
    if(status.offBit(Status::TouchingGround))return;
    const unsigned stage=unsigned(kart->move()->visualDriftState());
    const bool charged=driftCaptionCharged(stage);
    if(charged!=state.driftCharged){state.driftSpawn=0;state.driftCharged=charged;}
    state.driftSpawn=(state.driftSpawn+1)%6;
    if(state.driftSpawn!=1)return;

    const auto& scenario=Kinoko::System::RaceConfig::Instance()->raceScenario();
    const auto& exhaust=VehicleExhausts[std::min(unsigned(scenario.players[0].vehicle),unsigned(VehicleExhausts.size()-1))];
    if(!exhaust.count)return;
    const auto& pose=kart->pose();
    const Vec3 right{pose[0,0],pose[1,0],pose[2,0]};
    const Vec3 up{pose[0,1],pose[1,1],pose[2,1]};
    const Vec3 forward{pose[0,2],pose[1,2],pose[2,2]};
    const Vec3 center{pose[0,3],pose[1,3],pose[2,3]};
    const auto& vel=kart->velocity();
    const Vec3 velocity{vel.x,vel.y,vel.z};
    const Vec3 travel=normalized(tangent(velocity,up),forward);
    const float slip=dot(cross(forward,travel),up);
    // Inside-drift bikes can stay under MK64's seven-degree slip cutoff
    // throughout a real Wii drift. Use slip to choose the outside pipe,
    // and fall back to the drift direction when the chassis stays straight.
    const float steer=kart->move()->visualDriftDirection();
    const float side=std::abs(slip)>.122f||!steer?slip:steer;
    const auto* pipe=exhaust.pipes[0];
    for(unsigned i=1;i<exhaust.count;++i){
        const auto* next=exhaust.pipes[i];
        const float lateral=next[0]*(side<0.f?1.f:-1.f);
        const float current=pipe[0]*(side<0.f?1.f:-1.f);
        if(lateral>current||(lateral==current&&next[2]<pipe[2]))pipe=next;
    }
    const float scale=kart->scale().y;
    const Vec3 origin=center+(right*pipe[0]+up*(pipe[1]+18.f)+forward*(pipe[2]-10.f))*scale;
    const auto emission=driftCaptionVelocity(right,up,forward,velocity,pipe[3],pipe[4],scale);
    const uint32_t color=stage>=3?0xff9600ff:stage>=2?0xffff00ff:0xffffffff;
    impl_->word(charged?Impl::DriftE:Impl::DriftV,origin,DriftCaptionTicks,color,-1,emission);
}
void RaceHud::comicHead(unsigned racer,std::optional<Vec3> head){
    if(racer==0)impl_->comicHead=head;
}
void RaceHud::drawComicEffects(Renderer& renderer,const RaceItems& items,const RacerVisuals& rivals){
    if(!racePlatformFeature(PlatformFeature::ComicWords))return;
    const auto& p=*impl_;
    const auto* objects=Kinoko::Kart::KartObjectManager::Instance();
    const auto world=[](const auto& v){return Vec3{v.x,v.y,v.z};};
    const Vec3 camera=renderer.cameraPosition();
    const auto* localKart=objects->object(0);
    // MK64 dimensions and displacements use one common kart-local unit.
    constexpr float N64Unit=15.f;
    // Reserve most of the shared quad buffer for the HUD, including GP notices.
    constexpr unsigned WordBudget=96;
    unsigned total=0;
    std::array<Renderer::WorldQuad,WordBudget> quads{};
    std::optional<Renderer::WorldQuad> localHopQuad;
    for(unsigned kind=0;kind<Impl::Bomb&&total<WordBudget;++kind){
        unsigned count=0;
        if(kind==Impl::Spin&&p.comicTextures[kind].ready){
            for(unsigned i=0;i<p.comicSpins.size()&&total+count<WordBudget;++i){
                const auto& spin=p.comicSpins[i];
                if(!spin.mask)continue;
                const auto* kart=objects->object(i);
                using Status=Kinoko::Kart::eStatus;
                if(kart->status().onBit(Status::InCannon,Status::InRespawn,Status::BeforeRespawn,Status::Bullet))continue;
                const float unit=N64Unit*kart->scale().y;
                Vec3 top=world(kart->pos())+Vec3{0,13.f*unit,0};
                if(i==0)top=p.comicHead.value_or(top);
                else rivals.driverHead(i-1,top);
                const auto display=platformSpinCaption(top,unit,spin.age,spin.left);
                float x,y,z;
                if(!renderer.projectTop(display.center,x,y,z)||z>-100.f||z<-18000.f||
                    x<-120.f||x>920.f||y<-100.f||y>340.f)continue;
                quads[count++]=flatWorldQuad(display.center,display.right,display.width,display.height,0xffffffff);
            }
        }
        const unsigned primaryCount=p.primaryWords.size();
        for(unsigned i=0;i<primaryCount+p.comicWords.size();++i){
            const auto& word=i<primaryCount?p.primaryWords[i]:p.comicWords[i-primaryCount];
            if(!word.remaining||!p.comicTextures[kind].ready)continue;
            if(word.kind!=kind)continue;
            const bool localHop=word.kind==Impl::Hop&&word.racer==0;
            const float ticks=float(word.duration-word.remaining);
            const float age=ticks*.5f; // One N64 gameplay update spans two 60 Hz simulation ticks.
            float width=160.f,height=80.f,scale=1.f,alpha=1.f;
            Vec3 point=word.at;

            if(word.racer>=0){
                const auto* kart=objects->object(unsigned(word.racer));
                const Vec3 center=world(kart->pos());
                const Vec3 toCamera=normalized(Vec3{camera.x-center.x,0,
                    camera.z-center.z},{0,0,1});
                const float unit=N64Unit*kart->scale().y;
                point=center;
                // CPU Boing/Poomp cameras are unrestricted in the 3DS port;
                // the local character keeps the native rear-angle mask.
                const Vec3 front=world(kart->bodyFront());
                const bool rear=word.racer>0||dot(normalized(Vec3{-front.x,0,-front.z},{0,0,-1}),toCamera)>.797f;
                switch(word.kind){
                case Impl::Hop:
                    if(!rear)continue;
                    point+=Vec3{0,-3.f*unit,0}+toCamera*(2.5f*age*unit);
                    width=4.f;height=2.f;scale=std::min(1.2f,.2f+.15f*age);
                    if(localHop)scale*=1.5f;
                    break;
                case Impl::Crash:
                    point+=toCamera*(10.f*unit);
                    width=height=4.f;scale=std::min(2.5f,.2f+.8f*age);
                    break;
                case Impl::Land:
                    if(!rear)continue;
                    point+=Vec3{0,(-3.f+.8f*age)*unit,0}+toCamera*(10.f*unit);
                    width=8.f;height=2.f;scale=std::min(1.5f,.2f+.4f*age);
                    break;
                }
                width*=unit;height*=unit;
            }else if(word.drifting()){
                const float unit=N64Unit*localKart->scale().y;
                point+=word.velocity*ticks;
                width=height=4.f*unit;
                scale=driftCaptionScale(age);
                alpha=driftCaptionAlpha(age);
            }
            float x,y,z;
            if(!renderer.projectTop(point,x,y,z)||z>-100.f||z<-18000.f||x<-120.f||x>920.f||y<-100.f||y>340.f)continue;
            width*=scale;height*=scale;
            Vec3 right=wordRight(camera,point);
            const uint32_t tint=(word.tint&0xffffff00u)|unsigned(alpha*255.f);
            if(total+count==WordBudget)break;
            const auto quad=flatWorldQuad(point,right,width,height,tint);
            if(localHop){localHopQuad=quad;++total;}
            else quads[count++]=quad;
        }
        renderer.drawWorldQuads(p.comicTextures[kind],quads.data(),count,false,kind!=Impl::DriftV&&kind!=Impl::DriftE);
        total+=count;
    }
    // The local hop caption keeps its world position and stereo parallax,
    // but must remain visible over the road below the kart.
    if(localHopQuad)renderer.drawWorldQuads(p.comicTextures[Impl::Hop],&*localHopQuad,1,false,false);
    if(!p.bombFrameCount)return;
    const auto view=renderer.viewFrustum().view;
    const Vec3 right{view.r[0].x,view.r[0].y,view.r[0].z};
    const Vec3 up{view.r[1].x,view.r[1].y,view.r[1].z};
    const Vec3 towardCamera=renderer.cameraBackward();
    constexpr unsigned Strips=8;
    for(unsigned kind:{Impl::Bomb,Impl::Blue}){
        unsigned count=0;
        const bool blue=kind==Impl::Blue;
        if(!p.comicTextures[kind].ready)continue;
        for(const auto& actor:items.actors()){
            if(!actor.active||!actor.explosion||actor.kind!=(blue?ItemKind::BlueShell:ItemKind::Bobomb)||actor.age>=BlastCaptionTicks)continue;
            if(total+count+Strips>WordBudget)break;
            const auto& bounds=p.bombBounds[std::min(unsigned(actor.age),p.bombFrameCount-1)];
            const auto visual=releasedItemVisual(actor);
            const Vec3 x=visual.right*visual.scale.x,y=visual.up*visual.scale.y,z=visual.forward*visual.scale.z;
            const Vec3 middle=(bounds.maximum+bounds.minimum)*.5f;
            const Vec3 extent=(bounds.maximum-bounds.minimum)*.5f;
            const Vec3 center=actor.visualPosition()+x*middle.x+y*middle.y+z*middle.z;
            auto halfSize=[&](Vec3 direction){
                const float a=dot(x,direction)*extent.x,b=dot(y,direction)*extent.y,c=dot(z,direction)*extent.z;
                return std::sqrt(a*a+b*b+c*c);
            };
            const auto pose=platformBlastCaption(center,halfSize(right),halfSize(up),halfSize(towardCamera),
                up,towardCamera,actor.age,blue);
            if(pose.alpha<=0.f||pose.width<=0.f)continue;
            float px,py,depth;
            if(!renderer.projectTop(pose.center,px,py,depth)||depth>-100.f||depth<-22000.f)continue;
            for(unsigned i=0;i<Strips;++i){
                auto& quad=quads[count++];
                quad.u0=float(i)/Strips;quad.u1=float(i+1)/Strips;
                quad.rgba=0xffffff00u|unsigned(pose.alpha*255.f);
                for(unsigned j=0;j<4;++j){
                    const float offset=2.f*(j&1?quad.u1:quad.u0)-1.f;
                    const float v=j>=2?1.f:0.f;
                    quad.corner[j]=pose.center+right*(pose.width*.5f*offset*(1.13f-.19f*v))+
                        up*(pose.height*(.5f-v)-pose.arch*offset*offset);
                }
            }
        }
        renderer.drawWorldQuads(p.comicTextures[kind],quads.data(),count);
        total+=count;
    }
}
void RaceHud::drawHitFeed(Renderer& renderer,const Texture* portraits){
    if(!racePlatformFeature(PlatformFeature::HitFeed))return;
    const auto& p=*impl_;
    const auto& scenario=Kinoko::System::RaceConfig::Instance()->raceScenario();
    const auto& w=p.window;
    float itemBottom=0.f;
    if(w.state!=1&&!w.roulette){
        const float iconHeight=w.kind!=ItemKind::None?HudItemIcon.h*itemWindowPop(w.popFrame):0.f;
        itemBottom=ItemWindowHomeY+std::max(HudItemFrame.h,iconHeight)*.5f;
    }
    const float y=hitFeedY(w.hitFeedReturn,itemBottom);
    for(unsigned i=0;i<p.hitLines.size();++i){
        const auto& line=p.hitLines[i];
        if(!line.remaining||line.racer>=scenario.playerCount)continue;
        const unsigned driver=unsigned(scenario.players[line.racer].character);
        const float center=i?400.f-ItemWindowCenterX:ItemWindowCenterX;
        const float x=center-HitBadgeBadge.w*.5f;
        const unsigned alpha=std::min({255u,line.remaining*20,(121u-line.remaining)*40});
        const float opacity=float(alpha)/255.f;
        const unsigned item=unsigned(line.item);
        const bool hasItem=line.item!=ItemKind::None&&p.icons[item].ready;
        auto badgePart=[&](const HitBadgeRect& rect,float dx,float dy,float strength=1.f){
            renderer.drawScreenSpriteRegion(p.hitBadge,x+dx,y+dy,rect.w,rect.h,
                rect.x/HitBadgeAtlasW,rect.y/HitBadgeAtlasH,
                (rect.x+rect.w)/HitBadgeAtlasW,(rect.y+rect.h)/HitBadgeAtlasH,opacity*strength);
        };
        if(p.hitBadge.ready){
            badgePart(HitBadgeBadge,0.f,4.f);
            badgePart(HitBadgeSpark,15.f,16.f,.8f+.2f*std::min(line.remaining/100.f,1.f));
        }
        if(hasItem){
            const auto& art=HudItems[item];
            renderer.drawScreenSpriteRegion(p.icons[item],x+5.f,y+18.f,24.f,24.f,0,0,art.u,art.v,opacity);
        }
        if(portraits&&driver<RaceMapFaces.size()){
            const auto& face=RaceMapFaces[driver];
            const float w=RaceMapAtlasSize[0],h=RaceMapAtlasSize[1];
            renderer.drawScreenSpriteRegion(*portraits,x+(hasItem?28.f:15.f),y+17.f,25.f,25.f,
                face.x/w,face.y/h,(face.x+face.w)/w,(face.y+face.h)/h,opacity);
        }
        if(p.hitBadge.ready){
            const auto& label=line.incoming?HitBadgeOuch:HitBadgeHit;
            badgePart(label,std::floor((56.f-label.w)*.5f),0.f);
        }else{
            renderer.drawScreenText(line.incoming?"Ouch!":"Hit!",x+14.f,y+3.f,1.f,0xffffff00u|alpha);
        }
    }
}
void RaceHud::drawOverlay(Renderer& renderer,const RaceItems& items,unsigned stage,unsigned timer,unsigned rank,unsigned lap,bool finished,unsigned tick,int finishFrame,float exitSlide,bool lookBack,bool hideTopHud){
    // The group2 coin models follow the world, ahead of the 2D controls.
    // Their position belongs to the fixed HUD camera, never the race camera.
    if(!hideTopHud&&impl_->coinStack&&stage>=2&&!finished){
        CoinHudStack stack;stack.update(impl_->battle.points);
        renderer.setScreenDepth(renderer.stereoLayer(stereo::HudLayer));
        renderer.setSkinPalette(nullptr,0,12);renderer.setRigidPose(nullptr);
        for(unsigned i=0;i<stack.size();++i){const auto& c=stack.column(i);
            const auto transform=coinHudColumnTransform(c);
            const auto& materials=impl_->coinStackMaterials[c.srtFrame()];
            renderer.setOverrides(materials.data(),unsigned(materials.size()));
            renderer.drawCoinHudModel(*impl_->coinStack,transform,i==0);
        }
        renderer.setOverrides(nullptr,0);
    }
    impl_->warningAudible=stage>=2&&!finished&&impl_->warning>=0&&impl_->warningAlpha>0;
    impl_->warningPan=0;impl_->warningRate=.01f;
    if(stage>=2&&!finished&&impl_->warning>=0&&impl_->warningAlpha>0){
        float px=0,py=0,z=0;
        const bool projected=renderer.projectChaseTop(impl_->warningPosition,px,py,z,lookBack);
        auto& motion=impl_->warningMotion;
        px=chaseDrivingScreenX(px,400.f,lookBack);
        if(lookBack){motion.x=0;} // native rear-view flag centres the warning
        if(projected&&motion.advance(px-200.f,z,impl_->warningAge)){
        // Projection controls visual placement and the spatial pan; the
        // selected audible threat remains active outside the screen.
        impl_->warningPan=std::clamp(motion.x*(608.f/400.f)*(.8f/300.f),-.8f,.8f);
        impl_->warningRate=std::clamp(-2000.f/z,.01f,2.f);
        // Keep warning pan, audio and lower-screen tracking live in cinema.
        if(hideTopHud)return;
        // Native projection is adapted to this LCD; vertical chase anchor
        // remains at the original bottom HUD offset, while X follows item.
        const float scale=240.f/456.f,cx=200.f+motion.x,cy=120.f+180.f*scale;
        const float size=128.f*.8f*scale,icon=64.f*scale*motion.zoom();
        const auto& base=HudExtras[HudChaseBase];const auto& light=HudExtras[HudChaseLight];
        renderer.drawScreenSpriteRegion(impl_->extras[HudChaseBase],cx-size/2,cy-size/2,size,size,0,0,base.u,base.v,impl_->warningAlpha,0xffffb7ffu);
        // NW4R hilight C0=(255,0,0,0), C1=(255,0,0,255):
        // full red RGB with texture alpha, rather than RGB*tinted texture.
        const float angle=motion.lightAngle(),c=std::cos(angle),sn=std::sin(angle);
        float corners[4][2];
        for(unsigned i=0;i<4;++i){const float dx=(i&1?1:-1)*size*.5f,dy=(i&2?1:-1)*size*.5f;
            corners[i][0]=cx+dx*c-dy*sn;corners[i][1]=cy+dx*sn+dy*c;}
        const float uv[4][2]={{0,0},{light.u,0},{0,light.v},{light.u,light.v}};
        const uint32_t white[4]={0xffffffffu,0xffffffffu,0xffffffffu,0xffffffffu};
        renderer.drawScreenMaterialQuad(&impl_->extras[HudChaseLight],corners,uv,white,
            0xff000000u,0xff0000ffu,impl_->warningAlpha);
        const auto& art=HudItems[unsigned(impl_->warning)];
        renderer.drawScreenSpriteRegion(impl_->icons[unsigned(impl_->warning)],cx-icon/2,cy-icon/2,icon,icon,0,0,art.u,art.v,impl_->warningAlpha);
        }
    }
    if(hideTopHud)return;
    auto sprite=[&](const Texture& texture,const RaceSprite& art,HudRect rect,float alpha=1.f,uint32_t tint=0xffffffffu){
        renderer.drawScreenSprite(texture,rect.x,rect.y,rect.w,rect.h,art.u,art.v,alpha,tint);
    };
    // Stereo (Mario Kart 7's layers): the ink and the name balloons sit at
    // the depth they are anchored to; the HUD panes 4 px behind the screen;
    // the countdown, GO, FINISH and the position come out of it.
    const float hudDepth=renderer.stereoLayer(stereo::HudLayer);
    // Original single-player BRCTR corner anchors and BRLYT pane sizes. 3DS is
    // 5:3: retain uniform glyph scaling and each corner's source safe margin.
    // Name balloons. Retail anchors kart pos + (0,120,0) (static init 0x807ea268),
    // keeps up to three racers in front within 7500 units and on screen, replaces
    // the farthest, and fades each pane 30 frames. Before GO (timer > 180) the
    // player's own balloon shows; during the race others from timer 420.
    {
        auto& bs=impl_->balloons;
        const auto& scenario=Kinoko::System::RaceConfig::Instance()->raceScenario();
        using Mode=Kinoko::System::RaceConfig::Scenario::GameMode;
        const bool opponentNames=scenario.gameMode==Mode::Versus||scenario.gameMode==Mode::Battle;
        const unsigned count=std::min<unsigned>(scenario.playerCount,12);
        auto* karts=Kinoko::Kart::KartObjectManager::Instance();
        auto anchor=[&](unsigned i){const auto& p=karts->object(i)->pos();return Vec3{p.x,p.y+120.f,p.z};};
        struct Seen{bool ok=false;float x=0,y=0,z=0;};
        std::array<Seen,12> seen{};
        for(unsigned i=0;i<count;++i){
            auto& s=seen[i];
            s.ok=renderer.projectTop(anchor(i),s.x,s.y,s.z)&&s.z<=0&&s.z>=-7500.f&&s.x>=0&&s.x<=400;
        }
        if(stage<2){
            for(auto& b:bs)b.racer=-1;
            if(timer>180&&seen[0].ok)bs[0].racer=0;
        }else if(timer<420||finished||!opponentNames){
            for(auto& b:bs)b.racer=-1;
        }else{
            for(auto& b:bs)if(b.racer==0||(b.racer>0&&(unsigned(b.racer)>=count||!seen[b.racer].ok)))b.racer=-1;
            for(unsigned i=1;i<count;++i){
                if(!seen[i].ok||std::any_of(bs.begin(),bs.end(),[&](const auto& b){return b.racer==int(i);}))continue;
                auto free=std::find_if(bs.begin(),bs.end(),[](const auto& b){return b.racer<0;});
                if(free!=bs.end()){free->racer=int(i);continue;}
                auto far=std::min_element(bs.begin(),bs.end(),[&](const auto& a,const auto& b){return seen[a.racer].z<seen[b.racer].z;});
                if(seen[far->racer].z<seen[i].z)far->racer=int(i);
            }
        }
        // eFade: alpha_0 / fade_in (30 frames) / alpha_255 / fade_out at 60 Hz.
        for(unsigned elapsed=std::min(tick-impl_->balloonTick,30u);elapsed;--elapsed)for(auto& b:bs){
            if(b.shown!=b.racer){if(b.shown>=0&&b.alpha>0)b.alpha=std::max(0.f,b.alpha-1.f/30);else{b.shown=b.racer;b.alpha=0;}}
            else if(b.shown>=0)b.alpha=std::min(1.f,b.alpha+1.f/30);
        }
        impl_->balloonTick=tick;
        constexpr float Unit=240.f/456.f; // balloon_1_0 scale 1 on the 456-unit-high race canvas
        static constexpr uint32_t SlotGold[4]={0xe8d400ffu,0xe8d400ffu,0xe8d400ffu,0xe8d400ffu};
        for(const auto& b:bs){
            if(b.shown<0||b.alpha<=0||unsigned(b.shown)>=count)continue;
            float ax,ay,az;if(!renderer.projectTop(anchor(unsigned(b.shown)),ax,ay,az)||az>0)continue;
            renderer.setScreenDepth(renderer.stereoParallax(-az));
            const unsigned character=std::min(24u,unsigned(scenario.players[b.shown].character));
            const float lw=BalloonLine[2]*Unit,lh=BalloonLine[3]*Unit;
            renderer.drawScreenSpriteRegion(impl_->balloonLine,ax+BalloonLine[0]*Unit-lw*.5f,ay-BalloonLine[1]*Unit-lh*.5f,lw,lh,0,0,
                                            BalloonLineUV[0],BalloonLineUV[1],b.alpha,0xffffffffu,b.shown==0?SlotGold:nullptr);
            const auto& n=BalloonNames[character];
            const float tw=n.width*BalloonFontScale[0]*Unit,th=n.height*BalloonFontScale[1]*Unit;
            const float right=ax+(BalloonText[0]+BalloonText[2]*.5f)*Unit,cy=ay-BalloonText[1]*Unit;
            // Original chara_name_only_text_color_{red,blue} C1 values.
            const unsigned team=scenario.teams?scenario.players[b.shown].team:2;
            const uint32_t color=team==0?0xff4646ffu:team==1?0x463cffffu:0xffffffffu;
            renderer.drawScreenSpriteRegion(impl_->names[character],right-tw,cy-th*.5f,tw,th,0,0,n.u,n.v,b.alpha,color);
        }
    }
    renderer.setScreenDepth(hudDepth);
    // Single-player HUD slot colour (USA 0x807e2674, table 0x8088fd18): the
    // mean of (255,255,0) and (210,170,0) on top, +(40,130,40) on the bottom.
    static constexpr uint32_t Gold[4]={0xe8d400ffu,0xe8d400ffu,0xffff28ffu,0xffff28ffu};
    auto gold=[&](const Texture& texture,const RaceSprite& art,HudRect rect){
        renderer.drawScreenSpriteRegion(texture,rect.x,rect.y,rect.w,rect.h,0,0,art.u,art.v,1.f,0xffffffffu,Gold);
    };
    // RaceHUD page end (AfterControlUpdate 0x80835A28): every CtrlRaceBase
    // control hides with the same slide, 400 units toward the nearer vertical
    // edge (CtrlRaceBase::InitSelf 0x807E2E3C) in its own control scale.
    if(exitSlide>=1.f)return;
    auto exitLift=[&](float controlScale){
        const float slide=exitSlide>=0?exitSlide:impl_->base.slide;
        const float s=slide*slide;
        return 400.f*1.0005f*(s>=.1f?s-.1f:-s)*controlScale*240.f/456.f;
    };
    const auto& w=impl_->window;
    if(w.state!=1){
        const float slide=exitSlide>=0?std::max(exitSlide,w.state==0?std::fabs(w.slide):0.f):w.slide;
        const float cx=ItemWindowCenterX,cy=itemWindowCenterY(slide);
        auto frame=[&](float dy,float squash,uint32_t rgba){
            const float h=HudItemFrame.h*squash;if(h<.05f)return;
            renderer.drawScreenSpriteRegion(impl_->extras[HudFrame],HudItemFrame.x,cy+dy-h*.5f,HudItemFrame.w,h,0,0,
                                            HudExtras[HudFrame].u,HudExtras[HudFrame].v,1.f,rgba,Gold);
        };
        // Material colour 1 darkens (modulate); colour 0 brightens toward white.
        auto picture=[&](const Texture& texture,const RaceSprite& art,float dy,float squash,float sx,float sy,uint32_t rgba,uint32_t color0){
            const float pw=HudItemIcon.w*sx,ph=HudItemIcon.h*sy*squash;if(ph<.05f)return;
            const float x=cx-pw*.5f,y=cy+dy-ph*.5f;
            if(color0)renderer.drawScreenFontSprite(texture,x,y,pw,ph,art.u,art.v,1.f,rgba,rgba,color0,0xffffffffu);
            else renderer.drawScreenSpriteRegion(texture,x,y,pw,ph,0,0,art.u,art.v,1.f,rgba);
        };
        auto icon=[&](ItemKind kind)->const Texture&{return impl_->icons[std::min(unsigned(kind),20u)];};
        auto iconArt=[&](ItemKind kind)->const RaceSprite&{return HudItems[std::min(unsigned(kind),20u)];};
        if(w.roulette){
            // Cube roll: item_next_null y=+20cos(90t), rotation X 90(1-t);
            // item_curd_null y=-20sin(90t), rotation X 90t (ortho: height*cos).
            const auto roll=itemWindowRoll(w.phase);
            const unsigned a=unsigned(255.f*(1.f-roll.phase))&255u;
            const uint32_t dark=(a<<24)|(a<<16)|(a<<8)|0xffu;
            const float nextDy=roll.nextOffset,nextSquash=roll.nextSquash;
            const float currDy=roll.currentOffset,currSquash=roll.currentSquash;
            frame(nextDy,nextSquash,0xffffffffu);
            if(w.next!=ItemKind::None)picture(icon(w.next),iconArt(w.next),nextDy,nextSquash,1,1,0xffffffffu,dark&0xffffff00u|a);
            if(w.curr!=ItemKind::None){
                frame(currDy,currSquash,dark);
                picture(icon(w.curr),iconArt(w.curr),currDy,currSquash,1,1,dark,0);
            }
        }else{
            frame(0,1,0xffffffffu);
            // Pop (0x807e5220): f=1-2n(n-8)/96 over 9 frames, x scale f+0.5(f-1),
            // with a white flash 510(f-1) in material colour 0.
            const float f=itemWindowPop(w.popFrame);
            const unsigned flash=unsigned(510.f*(f-1.f))&255u;
            const uint32_t color0=flash?(flash<<24)|(flash<<16)|(flash<<8):0;
            if(w.kind!=ItemKind::None){
                // Only a Triple Mushroom changes picture with its count (3/2/1,
                // fn_1_35073C); triple shells and bananas leave the inventory
                // when they deploy, so the window never shows their count.
                if(w.giantBanana&&impl_->giantBananaIcon.ready)
                    picture(impl_->giantBananaIcon,iconArt(ItemKind::Banana),0,1,f+.5f*(f-1.f),f,0xffffffffu,color0);
                else if(w.kind==ItemKind::TripleMushroom&&w.charges==2)
                    picture(impl_->extras[HudMushroomTwo],HudExtras[HudMushroomTwo],0,1,f+.5f*(f-1.f),f,0xffffffffu,color0);
                else{
                    const ItemKind kind=w.kind==ItemKind::TripleMushroom&&w.charges==1?ItemKind::Mushroom:w.kind;
                    picture(icon(kind),iconArt(kind),0,1,f+.5f*(f-1.f),f,0xffffffffu,color0);
                }
            }
        }
    }
    if(!impl_->battle.enabled&&!Kinoko::System::RaceConfig::Instance()->raceScenario().freeRoam){
    // CtrlRaceLap init (0x807e53d8) tints all four lap panes with the slot colour.
    // CtrlRaceLap_1_0 (y 133, scale 0.8) leaves upward.
    const float lapLift=exitLift(.8f);
    auto lifted=[&](HudRect r,float dy){
        // Preserve the authored one-row layout; scale the whole group 1.1x.
        const float cx=400.f-(HudRank.x+HudRank.w*.5f),cy=240.f-(HudRank.y+HudRank.h*.5f);
        // Retail TPL alpha bounds: LAP (150,0)-(235,39) / 240x40;
        // number 3 (11,3)-(53,59) / 64x64. Centre visible ink, not the
        // label's large transparent left margin, keeping the total on screen.
        constexpr float left=HudLapLabel.x+HudLapLabel.w*(150.f/240.f);
        constexpr float right=HudLapTotal.x+HudLapTotal.w*(53.f/64.f);
        constexpr float top=HudLapCurrent.y+HudLapCurrent.h*(3.f/64.f);
        constexpr float bottom=HudLapTotal.y+HudLapTotal.h*(59.f/64.f);
        r.x=cx+(r.x-(left+right)*.5f)*1.1f;
        r.y=cy+(r.y-(top+bottom)*.5f)*1.1f;
        r.w*=1.1f;r.h*=1.1f;
        r.y+=dy-15.f;return r;
    };
    gold(impl_->extras[HudLap],HudExtras[HudLap],lifted(HudLapLabel,-lapLift));gold(impl_->extras[HudSlash],HudExtras[HudSlash],lifted(HudLapSlash,-lapLift));
    const unsigned totalLaps=Kinoko::System::RaceManager::Instance()->lapCount();
    lap=std::clamp(lap,1u,totalLaps);
    gold(impl_->digits[lap],HudDigits[lap],lifted(HudLapCurrent,-lapLift));
    gold(impl_->digits[totalLaps],HudDigits[totalLaps],lifted(HudLapTotal,-lapLift));
    }
    // Use the lap's right edge and the rank's lower edge as the alignment guides.
    if(speedometer&&impl_->speedArt.ready)if(const auto* kart=Kinoko::Kart::KartObjectManager::Instance()->object(0)){
        const unsigned speed=std::min(999u,unsigned(std::lround(std::abs(kart->move()->speed()))));
        char text[4];const int n=std::snprintf(text,sizeof text,"%u",speed);
        constexpr float size=22,advance=15,gap=4.f,right=HudLapTotal.x+HudLapTotal.w;
        const float y=HudRank.y+HudRank.h-size+exitLift(1.f);
        const float unitX=right-SpeedometerUnitWidth;
        const float digitsRight=unitX-gap;
        for(int i=0;i<n;++i){
            const unsigned digit=unsigned(text[i]-'0');
            gold(impl_->digits[digit],HudDigits[digit],{digitsRight-size-(n-1-i)*advance,y,size,size});
        }
        renderer.drawScreenFontSprite(impl_->speedArt,unitX,y+(size-SpeedometerUnitHeight)*.5f,
            SpeedometerUnitWidth,SpeedometerUnitHeight,SpeedometerUnitWidth/impl_->speedArt.gpu.width,
            SpeedometerUnitHeight/impl_->speedArt.gpu.height,1.f,0xe8d400ffu,0xffff50ffu,0,0xffffffffu);
    }
    if(!impl_->battle.enabled&&!Kinoko::System::RaceConfig::Instance()->raceScenario().freeRoam){
    rank=std::clamp(rank,1u,12u);
    auto& rs=impl_->rankSpin;
    if(!rs.shown){rs.shown=rank;rs.lastTick=tick;}
    for(unsigned elapsed=std::min(tick-rs.lastTick,30u);elapsed;--elapsed){
        if(rank!=rs.shown){if(rs.anim==2){rs.anim=0;rs.frame=0;}else if(rs.anim==1)rs.shown=rank;}
        ++rs.frame;
        if(rs.anim==0&&rs.frame>=16){rs.anim=1;rs.frame=0;if(rank!=rs.shown)rs.shown=rank;}
        else if(rs.anim==1&&rs.frame>=11){rs.anim=2;rs.frame=0;}
    }
    rs.lastTick=tick;
    // game_image_position_close/open.brlan on race_null (scale, rotate Z) and
    // the white position_l_00 echo (scale, alpha), piecewise linear keys.
    float scale=1,turns=0,echoScale=0,echoAlpha=0;
    const float f=float(rs.frame);
    if(rs.anim==0){scale=std::max(0.f,1-f/15.f);turns=std::min(f/15.f,1.f)*5.f;}
    else if(rs.anim==1){
        scale=f<3?1.222f+(0.847f-1.222f)*f/3:f<5?0.847f+(1.046f-0.847f)*(f-3)/2:f<6?1.046f+(1.f-1.046f)*(f-5):1.f;
        echoScale=1.2f+(3.073f-1.2f)*std::min(f/10.f,1.f);echoAlpha=std::max(0.f,1-f/10.f);
    }
    const unsigned shown=std::clamp(rs.shown,1u,12u);
    const auto& art=HudRanks[shown];
    const float angle=-turns*2.f*float(M_PI);
    // The position sits over the near road, which comes up to the screen
    // plane at the bottom edge; Mario Kart 7 shows it on the bottom screen.
    // It takes MK7's countdown layer, MK7's one top-screen 2D layer over the
    // near road, so it is never behind the road it covers.
    renderer.setScreenDepth(renderer.stereoLayer(stereo::CountdownLayer));
    // CtrlRaceRankNum_1_0 (y -150, scale 1.6) leaves downward. Both panes
    // follow race_null's scale/rotation. position_sha maps the same texture
    // to black at its authored alpha 150/255, behind the coloured rank.
    const float cx=HudRank.x+HudRank.w*.5f,cy=HudRank.y+HudRank.h*.5f+exitLift(1.6f);
    if(scale>0.01f){
        const float w=HudRank.w*scale,h=HudRank.h*scale;
        const float dx=(HudRankShadow.x+HudRankShadow.w*.5f-(HudRank.x+HudRank.w*.5f))*scale;
        const float dy=(HudRankShadow.y+HudRankShadow.h*.5f-(HudRank.y+HudRank.h*.5f))*scale;
        const float shadowX=cx+dx*std::cos(angle)-dy*std::sin(angle);
        const float shadowY=cy+dx*std::sin(angle)+dy*std::cos(angle);
        renderer.drawScreenSpriteRegion(impl_->ranks[shown],shadowX-w*.5f,shadowY-h*.5f,w,h,0,0,art.u,art.v,150.f/255.f,0x000000ffu,nullptr,false,angle);
        renderer.drawScreenSpriteRegion(impl_->ranks[shown],cx-w*.5f,cy-h*.5f,w,h,0,0,art.u,art.v,1.f,0xffffffffu,nullptr,false,angle);
    }
    if(echoAlpha>0){
        const float w=HudRank.w*echoScale*scale,h=HudRank.h*echoScale*scale;
        // defolt_color sets only black RGB on position_l_00: its alpha stays 0.
        renderer.drawScreenFontSprite(impl_->ranks[shown],cx-w*.5f,cy-h*.5f,w,h,art.u,art.v,echoAlpha,0xffffffffu,0xffffffffu,0xffffff00u,0xffffffffu);
    }
    }else{
        // CtrlRaceBattleTotalPoint / CtrlRaceBattlePoint: the round's team
        // sums and the local racer's points. Set wins belong to results only.
        const auto& b=impl_->battle;
        auto battleSprite=[&](const Texture& t,const BattleHudArt& a,BattleHudRect r){
            renderer.drawScreenSpriteRegion(t,r.x,r.y,r.w,r.h,0,0,a.u,a.v);
        };
        const float lift=exitLift(1.f);
        const BattleHudRect slots[2][3]={{BattleHud_red_a,BattleHud_red_b,BattleHud_red_c},{BattleHud_blue_a,BattleHud_blue_b,BattleHud_blue_c}};
        for(unsigned team=0;team<2;++team){
            char text[4];const unsigned n=unsigned(std::snprintf(text,sizeof text,"%u",impl_->battleMotion.team(team).score));
            for(unsigned j=0;j<n;++j){const unsigned digit=unsigned(text[j]-'0'),slot=team?j:3-n+j;auto r=slots[team][slot];r.y-=lift;
                const auto& pose=impl_->battleMotion.teamFrame(team,slot);const auto& art=BattleHudDigits[team][digit];
                const float cx=r.x+r.w*.5f,cy=r.y+r.h*.5f,c=std::cos(pose.angle),sn=std::sin(pose.angle);
                float corners[4][2];for(unsigned k=0;k<4;++k){const float x=(k&1?.5f:-.5f)*r.w*pose.sx,y=(k&2?.5f:-.5f)*r.h*pose.sy;
                    corners[k][0]=cx+x*c-y*sn;corners[k][1]=cy+x*sn+y*c;}
                const float uv[4][2]={{0,0},{art.u,0},{0,art.v},{art.u,art.v}};const uint32_t colors[4]={~0u,~0u,~0u,~0u};
                // Restore the authored BRLAN black/white material registers.
                renderer.drawScreenMaterialQuad(&impl_->battleDigits[team][digit],corners,uv,colors,pose.black,pose.white,1.f);
            }
        }
        auto dash=BattleHud_hifun;dash.y-=lift;battleSprite(impl_->battleDash,BattleHudDash,dash);
        const unsigned team=std::min(b.team,1u);
        auto text=[&](const char* str,float cx,float cy,float sx,float sy,float fontHeight,float alpha){
            float width=0;for(const char* ch=str;*ch;++ch){const unsigned index=*ch=='+'?10:*ch=='-'?11:unsigned(*ch-'0');width+=BattleGlyphMetrics[team][index].advance*sx;}
            float x=cx-width*.5f;const float y=cy-fontHeight*sy*.5f;
            for(const char* ch=str;*ch;++ch){const unsigned index=*ch=='+'?10:*ch=='-'?11:unsigned(*ch-'0');
                const auto& art=index<10?BattleHudPersonalDigits[team][index]:BattleSignArt[team][index-10];
                const auto& texture=index<10?impl_->battlePersonal[team][index]:impl_->battleSigns[team][index-10];
                renderer.drawScreenSpriteRegion(texture,x+BattleGlyphMetrics[team][index].origin*sx,y,art.w*sx,art.h*sy,0,0,art.u,art.v,alpha);
                x+=BattleGlyphMetrics[team][index].advance*sx;}
        };
        char points[8];std::snprintf(points,sizeof points,"%u",std::min(b.points,65535u));
        text(points,BattleHud_personal.x+BattleHud_personal.w*.5f,BattleHud_personal.y+BattleHud_personal.h*.5f+exitLift(2.f),BattleHudPersonalScale,BattleHudPersonalScale,64.f,1.f);
        if(impl_->battleMotion.popupVisible()){
            char delta[8];std::snprintf(delta,sizeof delta,"%+d",impl_->battleMotion.popupDelta());const auto& pose=impl_->battleMotion.popupPose();
            text(delta,BattlePopupOriginX,BattlePopupOriginY-pose.y*BattlePopupScale,
                pose.sx*BattlePopupScale,pose.sy*BattlePopupScale*BattlePopupFontHeight/64.f,64.f,pose.alpha);
        }
    }
    renderer.setScreenDepth(hudDepth);
    auto count=[&](HudExtra which,unsigned frame){
        const auto& art=HudExtras[which];
        renderer.setScreenDepth(renderer.stereoLayer(stereo::CountdownLayer));
        for(const auto& layer:HudCountFrames[std::min(frame,unsigned(HudCountFrames.size()-1))]){
            if(layer.alpha<=0||layer.scale<=0)continue;
            const float width=art.w*layer.scale,height=art.h*layer.scale;
            renderer.drawScreenFontSprite(impl_->extras[which],200+layer.x-width/2,120+layer.y-height/2,
                                          width,height,art.u,art.v,layer.alpha,layer.top,layer.bottom,layer.color0,layer.color1);
        }
        renderer.setScreenDepth(hudDepth);
    };
    const auto cue=countdownCue(stage,timer);
    if(cue.digit)count(HudExtra(unsigned(HudCount3)+3-unsigned(cue.digit)),cue.frame);
    else if(cue.go)count(HudGo,cue.frame);
    // RaceHUD::BeforeControlUpdate 0x8083525C: FINISH (Race.bmg 0x4B5) plays
    // CtrlRaceCount::FadeIn once; go_fade_in ends transparent at frame 70.
    if(finished&&finishFrame>=0&&unsigned(finishFrame)<HudCountFrames.size())count(HudFinish,unsigned(finishFrame));
}
}
