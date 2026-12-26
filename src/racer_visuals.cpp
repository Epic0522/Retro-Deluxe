#include <mkw/rd_standard_glider.hpp>
#include <game/kart/KartJump.hh>
#include <mkw/driver_object_look.hpp>
#include <mkw/racer_visuals.hpp>
#include <mkw/rd_water_propeller.hpp>
#include <mkw/racer_lod.hpp>
#include <mkw/vehicle_lod_layout.hpp>
#include <mkw/race_items.hpp>
#include <mkw/star_power.hpp>
#include <mkw/animation.hpp>
#include <mkw/driver_controller.hpp>
#include <mkw/driver_item_signals.hpp>
#include <mkw/driver_look_data.hpp>
#include <mkw/driver_look_gate.hpp>
#include <game/system/RaceManager.hh>
#include <mkw/garage.hpp>
#include <mkw/vehicle_visual_assets.hpp>
#include <mkw/vehicle_animation.hpp>
#include <mkw/luma_visual.hpp>
#include <mkw/job_worker.hpp>
#include <mkw/race_teams.hpp>
#include <mkw/renderer.hpp>
#include <mkw/render_quality.hpp>
#include <game/kart/KartObjectManager.hh>
#include <game/kart/KartMove.hh>
#include <game/kart/KartPhysics.hh>
#include <game/kart/Status.hh>
#include <game/system/RaceConfig.hh>
#include <array>
#include <cstdio>
#include <cstring>

namespace mkw {
namespace K=Kinoko;
struct RacerVisuals::Impl {
    struct Racer : VehicleVisualAssets {
        std::unique_ptr<LumaVisual> luma;
        std::unique_ptr<Model> driverLod,bodyLod,bodyLodRear,handleLod,handleLodRear;RacerLod lod;
        DriverController controller;
        DriverPose pose;
        VehicleAnimation vehicle;
        WaterPropellerMount propeller;
        struct Clock {int clip=-1;unsigned start=0;} bodyClock;
        std::array<Clock,9> extraClocks;
    };
    std::array<std::unique_ptr<Racer>,11> racers;
    unsigned count=0,staged=0,cockpitViewer=0;
    // One frame's pose and visibility per racer (prepareRacer), drawn in order.
    struct Prepared {
        bool draw=false,bodyVisible=false,driverVisible=false,detailedVehicle=false,rearOnly=false,lowDriver=false;
        unsigned lod=1;
        uint32_t additive=0;
        C3D_Mtx body{},seated{},lowHandle{};bool lowHandleVisible=false;
        unsigned wheels=0;std::array<bool,4> wheelVisible{};std::array<C3D_Mtx,4> wheel{};
        struct Extra {uint8_t part=0;bool visible=false;C3D_Mtx matrix{};};
        unsigned extras=0;std::array<Extra,9*4> extra{};
    };
    std::array<Prepared,11> prepared;
    std::array<Job,11> jobs;
    std::array<bool,11> queued{};
    struct Frame {Impl* impl=nullptr;ViewFrustum view{};const RaceItems* items=nullptr;Vec3 viewer{};unsigned tick=0;bool open=false;Vec3 camera{};ClipFrustum world{};float fov=60;bool fullDetail=true;uint16_t detailedBodyMask=0;} frame;
    void openFrame(const Renderer& renderer,const RaceItems& items,Vec3 viewer,unsigned tick,bool fullDetail=true,uint16_t detailedBodyMask=0){
        C3D_Mtx identity;Mtx_Identity(&identity);
        frame={this,renderer.viewFrustum(),&items,viewer,tick,true,renderer.cameraPosition()};frame.world=frame.view.model(identity);frame.fov=renderer.cameraFov();frame.fullDetail=fullDetail;frame.detailedBodyMask=detailedBodyMask;
    }
    std::array<std::pair<Impl*,unsigned>,11> jobContext{};
    void prepareRacer(unsigned i);
};
RacerVisuals::RacerVisuals():impl_(std::make_unique<Impl>()){}
RacerVisuals::~RacerVisuals()=default;
void RacerVisuals::reset(){for(auto& r:impl_->racers)r.reset();impl_->count=0;}
unsigned RacerVisuals::count() const{return impl_->count;}
bool RacerVisuals::driverHead(unsigned index,Vec3& world) const{
    if(index>=impl_->count)return false;
    const auto* racer=impl_->racers[index].get();
    if(!racer||!racer->animation)return false;
    C3D_Mtx seated=racer->vehicle.body();
    Mtx_Translate(&seated,0,racer->choice->seatY,racer->choice->seatZ,true);
    return racer->animation->headTop(seated,world);
}
const VehicleAnimation* RacerVisuals::vehicleAnimation(unsigned index) const{
    if(index>=impl_->count)return nullptr;
    const auto* racer=impl_->racers[index].get();
    return racer?&racer->vehicle:nullptr;
}
DriverAnimation* RacerVisuals::driverAnimation(unsigned index){
    const auto* racer=index<impl_->count?impl_->racers[index].get():nullptr;
    return racer?racer->animation.get():nullptr;
}
const Model* RacerVisuals::driverLodModel(unsigned index) const{
    const auto* racer=index<impl_->count?impl_->racers[index].get():nullptr;
    if(!racer)return nullptr;
    return racer->driverLod?racer->driverLod.get():racer->driver.get();
}
const Model* RacerVisuals::chassisModel(unsigned index) const{
    const auto* racer=index<impl_->count?impl_->racers[index].get():nullptr;
    return racer?racer->body.get():nullptr;
}
const WaterPropellerMount* RacerVisuals::waterPropellerMount(unsigned index) const{
    const auto* racer=index<impl_->count?impl_->racers[index].get():nullptr;
    return racer?&racer->propeller:nullptr;
}
const VehicleAnimation* RacerVisuals::visibleHoverVehicle(unsigned index) const{
    if(index>=impl_->count)return nullptr;
    const auto* racer=impl_->racers[index].get();
    const auto& pose=impl_->prepared[index];
    if(!racer||!pose.draw||pose.lod>2||
       std::none_of(pose.wheelVisible.begin(),pose.wheelVisible.end(),[](bool visible){return visible;}))
        return nullptr;
    return &racer->vehicle;
}
const Model* RacerVisuals::visibleHoverWheel(unsigned index,unsigned wheel) const{
    const auto& pose=impl_->prepared[index];
    const auto& racer=*impl_->racers[index];
    return pose.wheelVisible[wheel]?racer.wheels[racer.vehicle.modelIndex(wheel)].get():nullptr;
}
bool RacerVisuals::load(){
    reset();const auto& config=K::System::RaceConfig::Instance()->raceScenario();
    for(unsigned i=1;i<config.playerCount&&i<=11;++i){
        auto r=std::make_unique<Impl::Racer>();const auto& player=config.players[i];
        std::string failure;
        if(!r->load(unsigned(player.character),unsigned(player.vehicle),config.teams?RaceTeam(player.team):RaceTeam::None,&failure)){
            if(auto* log=std::fopen("sdmc:/3ds/rd-3ds/opponent-load-error.txt","w")){
                std::fprintf(log,"slot=%u character=%u vehicle=%u team=%u\nasset=%s\nlinear=%lu\n",i,unsigned(player.character),unsigned(player.vehicle),unsigned(player.team),failure.c_str(),static_cast<unsigned long>(linearSpaceFree()));
                std::fclose(log);
            }
            reset();return false;
        }
        r->propeller=WaterPropellerMount::forVehicle(r->choice->vehicle,r->body->minimum.z);
        auto freeze=[](auto& model,auto& bank){if(!model)return;
            model->freezeLighting(bank&&bank->gpuSkinned()?bank->palette():nullptr);
            if(bank&&bank->gpuSkinned()){
                bank->shareDrawVertices(*model);
                model->enableSkinCulling(bank->matrixCount());
            }else if(!bank)model->enableStaticCulling();
        };
        char lowName[160];std::snprintf(lowName,sizeof lowName,"models/%sdriver_lod.gmdl",r->choice->prefix);
        auto low=std::make_unique<Model>();
        if(low->load(lowName)){low->freezeLighting();low->enableStaticCulling();r->driverLod=std::move(low);}
        auto loadLow=[&](const char* part){char name[160];std::snprintf(name,sizeof name,"models/%s%s%s.gmdl",r->choice->prefix,teamVehicleSuffix(unsigned(player.vehicle),config.teams?RaceTeam(player.team):RaceTeam::None),part);auto model=std::make_unique<Model>();if(!model->load(name))return std::unique_ptr<Model>{};model->freezeLighting();model->enableStaticCulling();return model;};
        r->bodyLod=loadLow("body_lod");r->bodyLodRear=loadLow("body_lod_rear");
        if(VehicleLodLayout[r->choice->vehicle].handle){r->handleLod=loadLow("handle_lod");r->handleLodRear=loadLow("handle_lod_rear");}
        freeze(r->driver,r->animation);freeze(r->body,r->bodyAnimation);
        for(unsigned n=0;n<r->extras.size();++n)freeze(r->extras[n],r->extraAnimation[n]);
        for(auto& wheel:r->wheels)if(wheel){wheel->freezeLighting();wheel->enableStaticCulling();}
        if(unsigned(player.character)==23){
            r->luma=std::make_unique<LumaVisual>();
            if(!r->luma->load()){reset();return false;}
        }
        if(r->animation){
            for(const char* name:DriverController::names){
                const int clip=r->animation->find(driverVehicleClipName(name,r->choice->bike));
                if(clip>=0)r->controller.setDuration(name,r->animation->duration(clip));
            }
            r->controller.setBlink(r->animation->faceDuration(r->animation->face("wink")),unsigned(player.character)*13+i+2);
        }
        impl_->racers[i-1]=std::move(r);++impl_->count;
    }
    resetAnimation();return true;
}
void RacerVisuals::resetAnimation(){
    impl_->staged=impl_->cockpitViewer=0;
    for(unsigned i=0;i<11;++i)if(auto* r=impl_->racers[i].get()){
        if(r->animation)r->animation->resetLook();
        r->controller.reset();r->lod={};r->pose={};r->bodyClock={};r->extraClocks={};
        r->vehicle.reset();r->vehicle.step(*K::Kart::KartObjectManager::Instance()->object(i+1));
    }
}
void RacerVisuals::stageViewer(unsigned slot,bool cockpit,bool suppressSpin){
    impl_->staged=slot;
    if(slot&&slot<=impl_->count){
        auto& r=*impl_->racers[slot-1];
        r.vehicle.step(*K::Kart::KartObjectManager::Instance()->object(slot),cockpit,suppressSpin);
    }
}
Vec3 RacerVisuals::viewerSeat(unsigned slot){
    auto& r=*impl_->racers[slot-1];
    if(r.animation&&r.driver&&!r.animation->cockpitView().indices)
        r.animation->prepareCockpit(*r.driver,r.choice->character==unsigned(K::Character::King_Boo));
    return {0,r.choice->seatY,r.choice->seatZ};
}
void RacerVisuals::setCockpitViewer(unsigned slot){impl_->cockpitViewer=slot;}

void RacerVisuals::step(unsigned tick,const RaceItems& items,std::span<const DriverCollisionLook> collisions,const RaceHud* hud){
    for(unsigned i=0;i<11;++i)if(auto* r=impl_->racers[i].get()){
        auto* kart=K::Kart::KartObjectManager::Instance()->object(i+1);auto& status=kart->status();
        if(impl_->staged!=i+1)r->vehicle.step(*kart);
        DriverSignals s;
        s.cockpit=impl_->cockpitViewer==i+1;
        s.bike=kart->param()->isBike();s.handleRelativeBike=kart->param()->stats().body==K::Kart::KartParam::Stats::Body::Handle_Relative_Bike;s.wheelie=status.onBit(K::Kart::eStatus::Wheelie);
        s.airborne=status.offBit(K::Kart::eStatus::TouchingGround);s.hopping=status.onBit(K::Kart::eStatus::Hop);
        s.steering=kart->inputs()->currentState().stick.x;
                s.burnout=status.onBit(K::Kart::eStatus::Burnout);
                s.burnoutPitch=kart->move()->burnout().pitch();
                s.inCannon=status.onBit(K::Kart::eStatus::InCannon);
                s.vehicleId=unsigned(K::System::RaceConfig::Instance()->raceScenario().players[i+1].vehicle);
                s.frozenInIce=K::System::RaceConfig::Instance()->raceScenario().course==K::Course::N64_Sherbet_Land&&status.onBit(K::Kart::eStatus::InRespawn,K::Kart::eStatus::AfterRespawn);s.speed=kart->move()->speed();
        s.drift=status.onBit(K::Kart::eStatus::DriftManual,K::Kart::eStatus::DriftAuto)||
            kart->move()->visualDriftState()!=K::Kart::KartMove::DriftState::NotDrifting;
        s.driftDirection=kart->move()->visualDriftDirection();
        s.boost=status.onBit(K::Kart::eStatus::Boost);s.trick=status.onBit(K::Kart::eStatus::InATrick,K::Kart::eStatus::ZipperTrick);
        s.hit=status.onBit(K::Kart::eStatus::InAction,K::Kart::eStatus::Burnout);
        s.accelerating=status.onBit(K::Kart::eStatus::Accelerate);s.braking=status.onBit(K::Kart::eStatus::Brake);
        const auto* race=K::System::RaceManager::Instance();
        const auto& player=race->player(i+1);
        s.finished=player.finished();
        const unsigned rank=player.finishOrder();
        s.finishType=driverFinishType(rank,K::System::RaceConfig::Instance()->raceScenario().playerCount);
        s.countdown=unsigned(race->stage())<=1;
        if(status.onBit(K::Kart::eStatus::InATrick)){
            s.trickDirection=unsigned(kart->jump()->direction());
            s.trickSurface=unsigned(kart->jump()->variant());
        }else if(s.trick)s.trickDirection=unsigned(kart->inputs()->currentState().trick);
        driverItemSignals(s,items,i+1);
        driverObjectSignals(s,i+1,{kart->pos().x,kart->pos().y,kart->pos().z},&items,hud);
        if(i+1<collisions.size())collisions[i+1].apply(s,unsigned(r->choice->character));

        r->pose=r->controller.step(s,kart->jump()->worldTrickStarted());
        if(r->animation){
            DriverLookParameters parameters;
            const bool available=driverLookParameters(r->choice->character,r->choice->vehicle,parameters);
            C3D_Mtx seated=r->vehicle.body();Mtx_Translate(&seated,0,r->choice->seatY,r->choice->seatZ,true);
            const bool looking=!s.cockpit&&available&&s.hasLookTarget&&driverLookAllowed(r->pose.clipName,
                status.onBit(K::Kart::eStatus::InATrick),status.onBit(K::Kart::eStatus::OverZipper));
            driverObjectLookAcknowledge(i+1,looking);
            const bool reducedFootNoise=status.onBit(K::Kart::eStatus::LargeFlipHit)&&
                status.onBit(static_cast<K::Kart::eStatus>(56),K::Kart::eStatus::ZipperBoost);
            r->animation->stepLook(r->animation->find(driverVehicleClipName(r->pose.clipName,r->choice->bike)),r->pose.frame,tick,
                looking,
                s.lookTarget,seated,false,parameters,r->pose,s.handleRelativeBike,kart->physics()->pose()[1,0],kart->physics()->pose()[1,2],s.lookResponse,reducedFootNoise,
                !status.onBit(K::Kart::eStatus::DisableBackwardsAccel));
        }
        auto advance=[&](DriverAnimation* bank,Impl::Racer::Clock& clock,bool handle){
            if(!bank)return;
            const int clip=handle&&bank->handleDriveClip()>=0?bank->handleDriveClip():!std::strcmp(r->pose.clipName,"dash")&&bank->dashClip()>=0?bank->dashClip():bank->shakeClip();
            if(clip>=0&&clock.clip!=clip){clock.clip=clip;clock.start=tick;}
        };
        advance(r->bodyAnimation.get(),r->bodyClock,false);
        for(unsigned j=0;j<9;++j)advance(r->extraAnimation[j].get(),r->extraClocks[j],j==0);
    }
}
void RacerVisuals::Impl::prepareRacer(unsigned i){
    auto& out=prepared[i];
    // Large matrices are read only when their corresponding flags/counts are set.
    out.draw=out.bodyVisible=out.driverVisible=out.lowHandleVisible=out.lowDriver=false;
    out.wheels=out.extras=0;out.wheelVisible.fill(false);
    auto* r=racers[i].get();if(!r)return;
    if(!r->body||!r->driver||!r->animation)return;
    const auto& items=*frame.items;const unsigned tick=frame.tick;const auto& view=frame.view;
    if(items.hud(i+1).bullet)return;
    // A racer whose generous envelope (1,000 units, scaled) is
    // wholly outside the view is neither evaluated, posed nor drawn this frame.
    {
        const Vec3 p=r->vehicle.position();const float e=1000.f*r->vehicle.maxScale();
        if(!frame.world.intersects({p-Vec3{e,e,e},p+Vec3{e,e,e}}))return;
    }
    const auto& transform=r->vehicle.body();Vec3 position{transform.r[0].w,transform.r[1].w,transform.r[2].w};
    if(dot(position-frame.viewer,position-frame.viewer)>25000.f*25000.f)return;
    const auto& quality=renderQuality();const Vec3 camera=frame.camera;
    const float lodScale=std::max(.01f,r->vehicle.maxScale());
    const float distanceSquared=dot(position-camera,position-camera);
    out.lod=r->lod.update(distanceSquared/(lodScale*lodScale),frame.fov,frame.fullDetail||!quality.lowOpponents||
        !r->driverLod||!r->bodyLod||!r->bodyLodRear||(VehicleLodLayout[r->choice->vehicle].handle&&(!r->handleLod||!r->handleLodRear)));
    // RR keeps the Wii's driver-only LOD at 4,000 units in Full mode.
    out.lowDriver=!quality.lowOpponents&&!frame.fullDetail&&r->driverLod&&distanceSquared>4000.f*4000.f;
    if(cockpitViewer==i+1){out.lod=1;out.lowDriver=false;}
    // Reduced detail: parts too small to see are neither posed nor drawn.
    auto tiny=[&](const Model& model,const C3D_Mtx& matrix){return quality.tooSmall({model.minimum,model.maximum},matrix,camera);};
    auto animate=[&](DriverAnimation* bank,Model& model,Racer::Clock& clock,bool handle,const C3D_Mtx& matrix){
        if(tiny(model,matrix))return false;
        if(!bank)return view.visible(model,matrix);
        const int c=handle&&bank->handleDriveClip()>=0?bank->handleDriveClip():!std::strcmp(r->pose.clipName,"dash")&&bank->dashClip()>=0?bank->dashClip():bank->shakeClip();
        if(c<0)return true;
        if(c!=clock.clip){clock.clip=c;clock.start=tick;}
        float f=handle?r->vehicle.driveFrame()*(bank->duration(c)-1)/30.f:float(tick-clock.start);
        auto frustum=view.model(matrix);
        return bank->apply(model,c,f,tick,-1,0,&frustum);
    };
    const char* name=r->pose.clipName;float frame=r->pose.frame;
    name=driverVehicleClipName(name,r->choice->bike);
    if(!std::strcmp(name,"jump")&&r->animation->find(name)<0){name="jump_st";int c=r->animation->find(name);frame=c>=0?r->animation->duration(c)-1:0;}
    const bool wink=r->pose.faceName&&!std::strcmp(r->pose.faceName,"wink");
    int expression=wink?r->animation->face("wink"):r->animation->face(name);float faceFrame=wink?r->pose.faceFrame:frame;
    if(expression<0){expression=r->animation->face(r->pose.faceName);faceFrame=r->pose.faceFrame;}
    C3D_Mtx seated=transform;Mtx_Translate(&seated,0,r->choice->seatY,r->choice->seatZ,true);
    auto frustum=view.model(seated);
    out.draw=K::Kart::KartObjectManager::Instance()->object(i+1)->move()->battleVisible();out.body=transform;out.seated=seated;
    if(r->luma&&out.lod<4)r->luma->prepare(view,r->vehicle,tick);
    if(out.lod==1&&!out.lowDriver){
        r->animation->setBraidWorld(seated);
        out.driverVisible=!tiny(*r->driver,seated)&&r->animation->apply(*r->driver,r->animation->find(name),
            frame,tick,expression,faceFrame,&frustum);
    }else if(out.lod<4)out.driverVisible=view.visible(*r->driverLod,seated);
    out.additive=starMaterialColor(items.hud(i+1).star)|
        uint32_t(items.hud(i+1).inkShade);
    const auto hover=r->vehicle.hoverPose();
    const bool hoverWheels=hover.tilt>0.f||hover.lift>0.f;
    const bool separateWheels=VehicleLodLayout[r->choice->vehicle].wheels;
    out.detailedVehicle=(this->frame.detailedBodyMask&(1u<<i))||useDetailedRacerVehicle(out.lod,separateWheels,hoverWheels);
    out.rearOnly=out.lod>=3&&!hoverWheels;
    if(!out.detailedVehicle){
        const Model& body=*(out.rearOnly?r->bodyLodRear:r->bodyLod);
        out.bodyVisible=view.visible(body,transform);
        if(r->handleLod){out.lowHandle=r->vehicle.accessory("handle",false);out.lowHandleVisible=view.visible(*(out.rearOnly?r->handleLodRear:r->handleLod),out.lowHandle);}
        if(!separateWheels)return;
        // Some authored low bodies keep separate tires. Reuse their existing
        // physical wheel transforms; no new simulation or floor tests.
    }else{
        out.bodyVisible=animate(r->bodyAnimation.get(),*r->body,r->bodyClock,false,transform);
    }
    out.wheels=r->vehicle.wheelCount();
    for(unsigned w=0;w<out.wheels;++w){
        // Native modelIndex maps a three-wheel chassis to slots 1,2,3.
        const unsigned slot=r->vehicle.modelIndex(w);
        if(out.rearOnly&&slot<(r->choice->bike?1u:2u))continue;
        out.wheel[w]=r->vehicle.wheel(w);const auto& model=r->wheels[r->vehicle.modelIndex(w)];
        out.wheelVisible[w]=model&&!tiny(*model,out.wheel[w])&&view.visible(*model,out.wheel[w]);
    }
    if(!out.detailedVehicle)return;
    for(unsigned j=0;j<9;++j)if(r->extras[j]){
        for(unsigned n=0;n<r->vehicle.accessoryCount(GarageExtraNames[j]);++n)
        {
            auto& e=out.extra[out.extras++];e.part=uint8_t(j);
            e.matrix=r->vehicle.accessory(GarageExtraNames[j],r->extraAnimation[j]&&r->extraAnimation[j]->handleDriveClip()>=0,n);
            e.visible=animate(r->extraAnimation[j].get(),*r->extras[j],r->extraClocks[j],j==0,e.matrix);
        }
    }
}
void RacerVisuals::prepare(const Renderer& renderer,const RaceItems& items,Vec3 viewer,unsigned tick,bool fullDetail,uint16_t detailedBodyMask){
    auto& d=*impl_;
    d.openFrame(renderer,items,viewer,tick,fullDetail,detailedBodyMask);
    auto& worker=jobWorker();
    for(unsigned i=0;i<11;++i){
        d.queued[i]=false;auto* r=d.racers[i].get();if(!r)continue;
        // CPU-skinned banks share one scratch buffer: those racers stay on this thread.
        bool gpu=r->animation&&r->animation->gpuSkinned()&&(!r->bodyAnimation||r->bodyAnimation->gpuSkinned());
        for(const auto& a:r->extraAnimation)gpu&=!a||a->gpuSkinned();
        if(!gpu||!worker.running())continue;
        d.jobContext[i]={&d,i};
        d.jobs[i].reset([](void* c){auto* p=static_cast<std::pair<Impl*,unsigned>*>(c);p->first->prepareRacer(p->second);},&d.jobContext[i]);
        worker.submit(d.jobs[i]);d.queued[i]=true;
    }
}
void RacerVisuals::draw(Renderer& renderer,const RaceItems& items,Vec3 viewer,unsigned tick,const Model* playerShadow,const C3D_Mtx* playerTransform,const WaterPropellers* propellers,rd_glider::StandardGliders* gliders){
    auto& d=*impl_;
    if(!d.frame.open){d.openFrame(renderer,items,viewer,tick);d.queued.fill(false);}
    auto drawSkinned=[&](const DriverAnimation* bank,const Model& model,const C3D_Mtx& matrix,ModelIndexView indices={}){
        if(bank&&bank->gpuSkinned())renderer.setSkinPalette(bank->palette(),bank->matrixCount(),21);
        renderer.draw(model,matrix,indices);
        renderer.setSkinPalette(nullptr,0,12);
    };
    // Run the racers the worker has not reached yet here, from the back of its
    // queue (it takes them from the front), so this thread waits only for jobs
    // already running. Draws keep their order below.
    for(unsigned i=11;i-->0;)if(d.queued[i])jobWorker().help(d.jobs[i]);
    std::array<Renderer::ShadowVolume,12> shadows{};unsigned shadowCount=0;
    if(playerShadow&&playerTransform)shadows[shadowCount++]={playerShadow,*playerTransform};
    for(unsigned i=0;i<11;++i)if(auto* r=d.racers[i].get()){
        if(d.queued[i])jobWorker().finish(d.jobs[i]);else d.prepareRacer(i);
        const auto& out=d.prepared[i];
        if(out.draw&&r->shadow&&d.frame.view.visible(*r->shadow,out.body))shadows[shadowCount++]={r->shadow.get(),out.body};
    }
    // Submit all racers in one stencil batch: overlaps darken once. Resolve
    // before the racer models, so their own volumes cannot shade the casters.
    renderer.drawShadowVolumes(shadows.data(),shadowCount,.5f);
    for(unsigned i=0;i<11;++i)if(auto* r=d.racers[i].get()){
        const auto& out=d.prepared[i];
        if(!out.draw)continue;
        renderer.additiveColor=out.additive;
        if(out.bodyVisible){if(out.detailedVehicle)drawSkinned(r->bodyAnimation.get(),*r->body,out.body);else renderer.draw(*(out.rearOnly?r->bodyLodRear:r->bodyLod),out.body);}
        if(propellers)propellers->draw(renderer,i+1,out.body,r->propeller);
        const bool animated=out.lod==1&&!out.lowDriver;
        if(gliders)gliders->draw(renderer,i+1,out.body);
        if(out.lowHandleVisible)renderer.draw(*(out.rearOnly?r->handleLodRear:r->handleLod),out.lowHandle);
        if(out.driverVisible){
            if(d.cockpitViewer==i+1){
                const auto indices=r->animation->cockpitView();
                if(indices.indices)drawSkinned(r->animation.get(),*r->driver,out.seated,indices);
            }else if(animated)drawSkinned(r->animation.get(),*r->driver,out.seated);
            else renderer.draw(*r->driverLod,out.seated);
        }
        if(r->luma&&out.lod<4)r->luma->draw(renderer);
        for(unsigned w=0;w<out.wheels;++w)if(out.wheelVisible[w])renderer.draw(*r->wheels[r->vehicle.modelIndex(w)],out.wheel[w]);
        for(unsigned e=0;e<out.extras;++e){const auto& x=out.extra[e];if(x.visible)drawSkinned(r->extraAnimation[x.part].get(),*r->extras[x.part],x.matrix);}
        renderer.additiveColor=0;
    }
    d.frame.open=false;
}
}
