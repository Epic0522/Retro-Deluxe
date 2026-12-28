// Race bottom screen: see include/mkw/race_bottom_screen.hpp and docs/BOTTOM_SCREEN.md.
#include <mkw/race_bottom_screen.hpp>
#include <mkw/race_auto_art.hpp>
#include <mkw/race_status_art.hpp>
#include <mkw/rd_bottom_details.hpp>
#include <mkw/native_mii_portrait.hpp>
#include <mkw/race_map_assets.hpp>
#include <mkw/rd_authored_maps.hpp>
#include <mkw/rd_map_coverage.hpp>
#include <mkw/minimap_motion.hpp>
#include <mkw/battle_map_assets.hpp>
#include <mkw/battle_bottom_scores.hpp>
#include <mkw/course_catalog.hpp>
#include <mkw/race_grid.hpp>
#include <mkw/race_items.hpp>
#include <mkw/renderer.hpp>
#include <game/field/ObjectDirector.hh>
#include <game/field/obj/ObjectCarTGE.hh>
#include <game/kart/KartMove.hh>
#include <game/kart/KartObjectManager.hh>
#include <game/system/RaceConfig.hh>
#include <game/system/RaceManager.hh>
#include <3ds.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <mkw/hud_feedback.hpp>
#include <game/kart/KartAction.hh>
#include <new>
namespace mkw {
static_assert(std::size(RdAuthoredMaps)==CourseCount&&std::size(RdMapCoverage)==CourseCount);
namespace {
constexpr float ScreenW=320.f,ScreenH=240.f;
// The standings column (left) and the map (the rest), as the user asked; the
// map follows the player at its centre, Mario Kart 7's framing.
constexpr float Column=82.f,MapX=Column,MapW=ScreenW-Column,MapCX=MapX+MapW*.5f,MapCY=ScreenH*.5f;
// Standings rows: the Wii result board's bar (78x19, baked), 12 rows that
// fill the screen's height (1 px apart); in each, the position, then the
// face and the held item at 17 px.
constexpr float RowTop=1.f,RowPitch=20.f,RowX=2.f,RowH=19.f;
constexpr float OrdinalX=3.f,FaceX=32.f,ItemX=56.f,RowIcon=17.f;
constexpr RaceMapRect GoldRowPlayer{RaceMapRowPlayer.x,450,RaceMapRowPlayer.w,RaceMapRowPlayer.h};
constexpr RaceMapRect GoldRowOther{RaceMapRowOther.x,450,RaceMapRowOther.w,RaceMapRowOther.h};
// Retail CtrlRace2DMapCharacter (USA 0x807E1620/0x807E1B20): the face pane is
// 32 x 1.6 layout units, scaled 0.8 for the local racer and 0.6 for the
// others; the two black shadow copies 2.0/1.6 of it, 1.5 units either side;
// the others are drawn at alpha 160. One layout unit is 240/456 px here.
constexpr float Unit=240.f/456.f;
constexpr float FaceUnits=32.f*1.6f;
constexpr float LocalScale=.8f,LocalShadowScale=.85f,OtherScale=.6f,OtherShadowScale=.65f;
// All racer portraits are opaque (Dad's HW09 layout policy).
// Searchlight (light pane, origin bottom centre): 60x64 x 1.2, pane scale 0.8, alpha 0xB4.
constexpr float LightW=60.f*1.2f*.8f*Unit,LightH=64.f*1.2f*.8f*Unit;
constexpr uint32_t LightColor=0xffff00b4u;
// CtrlRaceTime at the top right, the retail layout uniformly scaled: 0.75
// draws its 32-unit digits at the atlas's 24 px. The TIME pane's left half is
// transparent, so the visible timer spans x 113-316, clear of the standings.
constexpr float TimerScale=.75f,TimerRight=316.f,TimerTop=4.f;
// fn_1_2DBB6C (USA 0x807E2674) with flag 0: the HUD slot colour on top, then
// +(40,130,40) clamped per lower corner, cumulatively.
constexpr uint32_t TimerGold[4]={0xe8d400ffu,0xe8d400ffu,0xffff28ffu,0xffff50ffu};
constexpr float MarkerSize=13.f;
float smooth(float t){t=std::clamp(t,0.f,1.f);return t*t*(3.f-2.f*t);}
}
static_assert(RaceBottomScreen::QuadCapacity==512&&RaceBottomScreen::QuadCapacity<=unsigned(Renderer::BottomQuadCapacity),
              "every quad a frame can add fits the renderer's bottom sprite region");

static constexpr uint8_t FinishFlag=0xff;
// Same 20px artwork and 17px destination as RaceMapItems. Pad for PICA.
constexpr unsigned FlagSize=20, FlagTexture=32;
static constexpr auto FinishInk=[]{
    constexpr uint8_t icon[]={
#include <mkw/rd_finish_flag.inc>
    };
    static_assert(sizeof(icon)==FlagSize*FlagSize*4);
    std::array<uint8_t,FlagTexture*FlagTexture*4> pixels{};
    for(unsigned y=0;y<FlagSize;++y)
        for(unsigned i=0;i<FlagSize*4;++i)
            pixels[y*FlagTexture*4+i]=icon[y*FlagSize*4+i];
    return pixels;
}();
struct RaceBottomScreen::Impl {
    Texture flag;
    Renderer::MaterialQuad flags[2][12]{};
    Texture map,overview,pattern,atlas,scores,mii,autoLabel,statusIcons;
    const RdAuthoredMap* authored=nullptr;
    bool goldStandings=false;
    NativeMii miiIdentity{};
    Renderer::MaterialQuad miiQuads[2][2]{};bool miiMap=false,miiRow=false;
    unsigned course=~0u;
    bool target=false;
    std::unique_ptr<Renderer::MaterialQuad[]> quads; // 2 x QuadCapacity, alternating per frame
    // Animation state (60 Hz ticks).
    uint32_t lastTick=0;bool started=false;
    MinimapMotion mapMotion;
    bool overviewWanted=false,touchEnabled=true,automaticView=false,rotatingMap=true;
    bool autoWarningSeen=false,autoClearPending=false;uint32_t autoClearTick=0;
    float timerSlide=-1.f;
    float standings=0;                           // slide-in 0..1
    std::array<float,12> row{};bool rowsSet=false;
    unsigned roulette=0;
    void resetView(bool overview) {
        overviewWanted=overview;
        mapMotion.reset(overview,automaticView);
        autoWarningSeen=autoClearPending=false;
    }
    // One frame's quads, in three in-place batches.
    Renderer::MaterialQuad* base=nullptr;unsigned count=0;
    bool add(const RaceMapRect& r,float x0,float y0,float x1,float y1,uint32_t color=0xffffffffu,bool mirrorU=false,bool mirrorV=false,bool score=false){
        if(count>=QuadCapacity||!r.w)return false;
        const float aw=score?BattleBottomScoreAtlasWidth:RaceMapAtlasSize[0],ah=score?BattleBottomScoreAtlasHeight:RaceMapAtlasSize[1];
        float u0=r.x/aw,u1=(r.x+r.w)/aw,v0=r.y/ah,v1=(r.y+r.h)/ah;
        if(mirrorU)std::swap(u0,u1);
        if(mirrorV)std::swap(v0,v1);
        auto& q=base[count++];
        q.x[0]=x0;q.y[0]=y0;q.x[1]=x1;q.y[1]=y0;q.x[2]=x0;q.y[2]=y1;q.x[3]=x1;q.y[3]=y1;
        q.u[0]=u0;q.v[0]=v0;q.u[1]=u1;q.v[1]=v0;q.u[2]=u0;q.v[2]=v1;q.u[3]=u1;q.v[3]=v1;
        for(auto& c:q.color)c=color;
        return true;
    }
    // A quad with free corners (TL, TR, BL, BR) over atlas rectangle r.
    bool addCorners(const RaceMapRect& r,const float (&x)[4],const float (&y)[4],uint32_t color){
        if(count>=QuadCapacity||!r.w)return false;
        const float aw=RaceMapAtlasSize[0],ah=RaceMapAtlasSize[1];
        const float u0=r.x/aw,u1=(r.x+r.w)/aw,v0=r.y/ah,v1=(r.y+r.h)/ah;
        auto& q=base[count++];
        for(unsigned k=0;k<4;++k){q.x[k]=x[k];q.y[k]=y[k];q.color[k]=color;}
        q.u[0]=u0;q.v[0]=v0;q.u[1]=u1;q.v[1]=v0;q.u[2]=u0;q.v[2]=v1;q.u[3]=u1;q.v[3]=v1;
        return true;
    }
};

const Texture* RaceBottomScreen::miiPortrait() const{return impl_->mii.ready?&impl_->mii:nullptr;}
const Texture* RaceBottomScreen::racerPortraitAtlas() const{return impl_->atlas.ready?&impl_->atlas:nullptr;}

bool RaceBottomScreen::setMiiPortrait(Renderer& renderer,const NativeMii& identity){
 if(impl_->mii.ready&&impl_->miiIdentity==identity)return true;
 renderer.waitForGpu();impl_->mii=Texture{};std::vector<uint8_t> rgba;
 if(!composeNativeMiiPortrait(identity,64,rgba)||!impl_->mii.initRgba8(64,64,rgba.data(),rgba.size()))return false;
 impl_->miiIdentity=identity;return true;
}

void fillBottomView(BottomView& v,const RaceGrid& grid,const RaceItems& items,bool introActive,uint32_t tick,float leaveFade){
    namespace K=Kinoko;
    v=BottomView{};
    auto* race=K::System::RaceManager::Instance();
    const auto& scenario=K::System::RaceConfig::Instance()->raceScenario();
    v.mirror=scenario.mirror;
    v.timeTrial=scenario.gameMode==K::System::RaceConfig::Scenario::GameMode::Time_Trial;
    v.racers=std::min(grid.count(),12u);
    for(unsigned i=0;i<v.racers;++i){
        const auto& p=K::Kart::KartObjectManager::Instance()->object(i)->pos();
        auto& r=v.racer[i];r.x=p.x;r.z=p.z;r.local=i==0;
        const auto* kart=K::Kart::KartObjectManager::Instance()->object(i);const auto* action=kart->action();
        const int damage=int(action->currentAction());
        if(kart->status().onBit(K::Kart::eStatus::InAction)&&((damage>=0&&damage<=11)||damage==17))r.hitAngle=mapHitAngle(action->frame());
        r.team=scenario.teams?RaceTeam(scenario.players[i].team):RaceTeam::None;
        r.character=uint8_t(scenario.players[i].character);
        r.rank=uint8_t(std::clamp(grid.rank(i),1u,12u));
        // The item window's picture (CtrlRaceItemWindow): a spinning roulette's
        // icon, else the held item; a Triple Mushroom shows its count (19 = two).
        const auto& h=items.hud(i);
        if(race->player(i).finished())r.item=FinishFlag;
        else if(h.roulette)r.item=uint8_t(h.rouletteIcon);
        else{
            const auto picture=itemWindowPicture(h);
            r.item=picture.kind==ItemKind::TripleMushroom&&picture.variant==2?19:
                   picture.kind==ItemKind::TripleMushroom&&picture.variant==1?uint8_t(ItemKind::Mushroom):uint8_t(picture.kind);
        }
    }
    {const auto& f=K::Kart::KartObjectManager::Instance()->object(0)->move()->smoothedForward();v.headingX=f.x;v.headingZ=f.z;}
    for(const auto& a:items.actors()){
        if(!a.active||a.fade||v.items>=v.item.size())continue;
        int marker=-1;
        if(a.explosion)marker=a.kind==ItemKind::BlueShell?int(BottomMarker::BlastBlue):a.kind==ItemKind::Bobomb?int(BottomMarker::BlastRed):-1;
        else if(a.kind==ItemKind::Banana)marker=int(BottomMarker::Banana);
        else if(a.kind==ItemKind::GreenShell)marker=int(BottomMarker::GreenShell);
        else if(a.kind==ItemKind::RedShell)marker=int(BottomMarker::RedShell);
        else if(a.kind==ItemKind::BlueShell)marker=int(BottomMarker::SpinyShell);
        else if(a.kind==ItemKind::Bobomb)marker=int(BottomMarker::Bobomb);
        else if(a.kind==ItemKind::FakeBox)marker=int(BottomMarker::FakeBox);
        if(marker<0)continue;
        const auto p=a.visualPosition();auto& it=v.item[v.items++];
        it.x=p.x;it.z=p.z;it.marker=uint8_t(marker);it.radius=a.radius; // a blast's live retail radius
    }
    // Bomb cars use the same live blast flag/radius as their world presenter
    // (retail USA806c9118/806c9d1c), never the hidden regrow interval.
    if(const auto* objects=K::Field::ObjectDirector::Instance()){
        for(const auto* object:objects->objects()){
            const auto id=object->id();
            if(id!=K::Field::ObjectId::KBombCar&&id!=K::Field::ObjectId::KBombCar1)continue;
            const auto& car=*static_cast<const K::Field::ObjectCarTGE*>(object);
            if(!car.blastActive()||v.items>=v.item.size())continue;
            auto& it=v.item[v.items++];const auto& p=car.pos();
            it.x=p.x;it.z=p.z;it.radius=car.blastRadius();it.marker=uint8_t(BottomMarker::BlastRed);
        }
    }
    const unsigned stage=unsigned(race->stage());
    const auto& me=race->player(0);
    const auto& timer=me.finished()?me.raceTimer():race->timerManager().currentTimer();
    v.milliseconds=uint32_t(timer.min)*60000u+uint32_t(timer.sec)*1000u+uint32_t(timer.mil);
    // CtrlRaceTime shows with the HUD from the countdown; Mario Kart 7 shows
    // its standings once the race has started.
    v.raceStarted=!introActive&&stage>=2;v.timerVisible=!K::System::RaceConfig::Instance()->raceScenario().freeRoam&&!introActive&&stage>=1;v.standingsVisible=!v.timeTrial&&!introActive&&stage>=2;v.tick=tick;
    // Both screens go black together when leaving after the race (Mario Kart 7).
    v.fade=std::clamp(leaveFade,0.f,1.f);
}

RaceBottomScreen::RaceBottomScreen():impl_(std::make_unique<Impl>()){}
RaceBottomScreen::~RaceBottomScreen()=default;
bool RaceBottomScreen::active() const {return impl_->target;}

bool RaceBottomScreen::load(Renderer& renderer,unsigned course){
    auto& m=*impl_;
    const auto* art=raceMapCourse(course);
    if(!art){unload(renderer);return false;}
    if(m.target&&m.course==course){
        // A restart of the same race: reset the presentation, keep the textures.
        m.resetView(Courses[course].battle);
        m.started=false;m.standings=0;m.timerSlide=-1.f;m.rowsSet=false;
        return true;
    }
    unload(renderer);
    if(!renderer.enableBottom())return false;
    m.target=true;m.course=course;
    m.quads.reset(new(std::nothrow) Renderer::MaterialQuad[2*QuadCapacity]);
    if(!m.quads){unload(renderer);return false;}
    const auto& c=*art;
    m.goldStandings=renderer.loadVramTexture(m.atlas,"textures/rd_bottom_details_gold.t3x");
    if(!m.goldStandings)renderer.loadVramTexture(m.atlas,RdBottomDetailsTexture);
    // Auxiliary status art must never prevent an otherwise valid race loading.
    // Use LINEAR for this tiny HUD texture, leaving map/target VRAM available.
    m.autoLabel.loadMemory(RaceAutoTextureData,sizeof(RaceAutoTextureData));
    if(!Courses[course].battle)m.flag.initRgba8(FlagTexture,FlagTexture,FinishInk.data(),FinishInk.size());
    m.statusIcons.loadMemory(RaceStatusTextureData,sizeof(RaceStatusTextureData));
    if(Courses[course].battle)renderer.loadVramTexture(m.scores,BattleBottomScoreTexture);
    if(!Courses[course].battle)renderer.loadVramTexture(m.map,c.texture);
#ifdef MKW_SLOT_BUILD
    m.authored=nullptr;
#else
    m.authored=rdAuthoredMap(course);
#endif
    if(m.authored){
        if(!renderer.loadVramTexture(m.overview,m.authored->texture)){
            std::fprintf(stderr,"authored overview missing: %s\n",m.authored->texture);
            m.authored=nullptr;
        }else if(m.authored->theme>=0)
            renderer.loadVramTexture(m.pattern,RdOverviewPatterns[m.authored->theme],GPU_REPEAT);
    }
    if(!m.authored)renderer.loadVramTexture(m.overview,c.overview);
    if(!m.atlas.ready||!m.overview.ready||(Courses[course].battle?!m.scores.ready:!m.map.ready)){
        if(FILE* f=std::fopen("sdmc:/3ds/rd-3ds/race-load-errors.txt","a")){
            std::fprintf(f,"bottom screen course=%u content=%s map=%s ready=%d overview=%s ready=%d atlas=%d scores=%d auto=%d vram=%lu\n",
                         course,Courses[course].content,c.texture,int(m.map.ready),c.overview,int(m.overview.ready),int(m.atlas.ready),int(m.scores.ready),int(m.autoLabel.ready),(unsigned long)vramSpaceFree());
            std::fclose(f);
        }
        unload(renderer);return false;
    }
    m.resetView(Courses[course].battle);
    m.started=false;m.standings=0;m.timerSlide=-1.f;m.rowsSet=false;
    return true;
}

void RaceBottomScreen::unload(Renderer& renderer){
    auto& m=*impl_;
    if(!m.target&&!m.map.ready&&!m.overview.ready&&!m.atlas.ready&&!m.scores.ready&&!m.quads)return;
    // Nothing recorded may still sample these textures or read the quads.
    renderer.waitForGpu();
    m.map.reset();m.overview.reset();m.pattern.reset();m.authored=nullptr;m.atlas.reset();m.scores.reset();m.autoLabel.reset();m.statusIcons.reset();m.flag.reset();
    m.quads.reset();
    renderer.releaseBottom();
    m.target=false;m.course=~0u;
}

void RaceBottomScreen::configureView(bool overview,bool touchEnabled,bool automatic,bool rotate){
 auto& m=*impl_;m.touchEnabled=touchEnabled;m.automaticView=automatic;
 m.rotatingMap=rotate;
 m.resetView(Courses[m.course].battle||overview);
}
bool RaceBottomScreen::overviewView()const{return impl_->overviewWanted;}
void RaceBottomScreen::toggleView(){
    if(!impl_->touchEnabled)return;
    if(Courses[impl_->course].battle)return; // Battle is always the whole arena, including touch input.
    impl_->overviewWanted=!impl_->overviewWanted;
}

void RaceBottomScreen::describe(char* text,unsigned size) const {
    const auto& m=*impl_;
    std::snprintf(text,size,"bottom screen course=%d target=%d map=%lu overview=%lu atlas=%lu vram_free=%lu",
                  m.course==~0u?-1:int(m.course),int(m.target),(unsigned long)m.map.bytes(),(unsigned long)m.overview.bytes(),
                  (unsigned long)m.atlas.bytes(),(unsigned long)vramSpaceFree());
}

void RaceBottomScreen::draw(Renderer& renderer,const BottomView& view){
    auto& m=*impl_;m.miiMap=m.miiRow=false;
    if(!m.target||!m.quads)return;
    const auto& course=*raceMapCourse(m.course);
    // Start with the standings/map entrance; all warning producers share the
    // same audible chase-warning gate. Change the target, retaining the fade.
    if(m.automaticView&&!Courses[m.course].battle){
        if(!view.raceStarted){m.autoWarningSeen=false;m.autoClearPending=false;m.overviewWanted=false;}
        else if(view.rearWarning){m.autoWarningSeen=true;m.autoClearPending=false;m.overviewWanted=false;}
        else{
            if(m.autoWarningSeen&&!m.autoClearPending){m.autoClearPending=true;m.autoClearTick=view.tick;}
            if(m.autoClearPending&&uint32_t(view.tick-m.autoClearTick)>=120u){m.autoClearPending=false;m.autoWarningSeen=false;}
            m.overviewWanted=!m.autoWarningSeen;
        }
    }
    // Animations advance by simulation ticks (presentation runs at 30 or 60 Hz).
    const unsigned elapsed=m.started?std::min<unsigned>(view.tick-m.lastTick,30u):0u;
    m.lastTick=view.tick;m.started=true;
    const bool rotate=m.rotatingMap&&!Courses[m.course].battle;
    const float heading=rotate?minimapHeading(view.headingX,view.headingZ,view.mirror):0.f;
    m.mapMotion.update(m.overviewWanted,rotate,heading,elapsed);
    for(unsigned i=0;i<elapsed;++i){
        m.standings=std::clamp(m.standings+(view.standingsVisible?1.f:-1.f)/16.f,0.f,1.f);
        ++m.roulette;
    }
    if(view.timeTrial)m.standings=0.f; // Never retain a sliding column from another mode.
    const float columnSlide=view.timeTrial?0.f:smooth(m.standings);
    const float mapWidth=view.timeTrial?ScreenW:MapW;
    const float mapCenterX=ScreenW*.5f+(MapCX-ScreenW*.5f)*columnSlide;
    // CtrlRaceBase's authored 20-tick entrance: -1 -> 0 in .05 steps.
    m.timerSlide=view.timerVisible?std::min(0.f,m.timerSlide+float(elapsed)*.05f):-1.f;
    m.base=m.quads.get()+(renderer.recordingFrame()&1)*QuadCapacity;m.count=0;
    const bool atlas=m.atlas.ready;

    // 1. Opaque fills: the whole screen, then the standings column (no clear).
    m.add(RaceMapWhite,0,0,ScreenW,ScreenH,0x0b0f17ffu);
    const unsigned fills=m.count;

    // 2. The map: the view's world rectangle over the course texture. Clamped
    // sampling repeats the baked surround past the course's edges.
    const BottomRacer* local=nullptr;
    for(unsigned i=0;i<view.racers;++i)if(view.racer[i].local)local=&view.racer[i];
    const float frameW=course.x1-course.x0,frameH=course.z1-course.z0;
    const bool authored=m.authored&&m.overview.ready;
    const float ax0=authored?m.authored->x0:course.x0,az0=authored?m.authored->z0:course.z0;
    const float ax1=authored?m.authored->x1:course.x1,az1=authored?m.authored->z1:course.z1;
    const float detailed=course.unitsPerPixel;
    const auto overview=fitOverview(ax0,az0,ax1,az1,authored?RdMapCoverage[m.course]:MapCoverage{},mapWidth,authored?ScreenH-32.f:ScreenH);
    const float whole=overview.scale;
    const float b=smooth(m.mapMotion.blend());
    const float upp=std::exp(std::log(detailed)*(1-b)+std::log(authored?whole:std::max(whole,detailed))*b);
    float cx=local?local->x:(course.x0+course.x1)*.5f,cz=local?local->z:(course.z0+course.z1)*.5f;
    // An unrotated close-up stays inside the map. With heading-up enabled the
    // player stays centred as in RR, including while aligning the overview.
    auto clampAxis=[](float c,float half,float lo,float hi){return hi-lo<=2*half?(lo+hi)*.5f:std::clamp(c,lo+half,hi-half);};
    if(!rotate){
        cx=clampAxis(cx,mapWidth*.5f*upp,course.x0,course.x1);
        cz=clampAxis(cz,ScreenH*.5f*upp,course.z0,course.z1);
    }
    cx+=(overview.cx-cx)*b;cz+=(overview.cz-cz)*b;
    // Full view: 23px above / 9px below its 208px viewport.
    const float mapCenterY=MapCY+(authored?7.f*b:0.f);
    const MinimapOrientation orientation(m.mapMotion.turn(),view.mirror);
    auto screenAt=[&](float x,float z){
        const auto [dx,dy]=orientation.worldToMap(x-cx,z-cz);
        return MinimapPoint{mapCenterX+dx/upp,mapCenterY+dy/upp};
    };
    const unsigned patternFirst=m.count;
    if(authored&&m.pattern.ready&&b>0&&m.count<QuadCapacity){
        auto& q=m.base[m.count++];
        const float shift=float(view.tick%1536)/1536.f;
        for(unsigned k=0;k<4;++k){
            q.x[k]=(k&1)?ScreenW:0;q.y[k]=(k&2)?ScreenH:0;
            q.u[k]=q.x[k]/128.f+shift;q.v[k]=q.y[k]/128.f+shift;q.color[k]=0xffffffffu;
        }
    }
    const unsigned patternCount=m.count-patternFirst;
    const Texture* mapTexture=authored?&m.map:b>.5f&&m.overview.ready?&m.overview:m.map.ready?&m.map:nullptr;
    const unsigned mapFirst=m.count;
    if(mapTexture&&(!authored||b<1.f)&&m.count<QuadCapacity){
        auto& q=m.base[m.count++];
        for(unsigned k=0;k<4;++k){
            q.x[k]=(k&1)?ScreenW:0.f;q.y[k]=(k&2)?ScreenH:0.f;
            const auto [dx,dz]=orientation.mapToWorld((q.x[k]-mapCenterX)*upp,(q.y[k]-mapCenterY)*upp);
            q.u[k]=(cx+dx-course.x0)/frameW;q.v[k]=(cz+dz-course.z0)/frameH;
        }
        for(auto& c:q.color)c=authored?(0xffffff00u|(255u-unsigned(std::lround(b*255.f)))):0xffffffffu;
    }
    const unsigned mapCount=m.count-mapFirst;
    const unsigned artFirst=m.count;
    if(authored&&b>0&&m.count<QuadCapacity){
        auto& q=m.base[m.count++];
        for(unsigned k=0;k<4;++k){
            const auto [x,y]=screenAt((k&1)?ax1:ax0,(k&2)?az1:az0);
            q.x[k]=x;q.y[k]=y;
            q.u[k]=(k&1)?1.f:0.f;q.v[k]=(k&2)?1.f:0.f;
            q.color[k]=0xffffff00u|unsigned(std::lround(b*255.f));
        }
    }
    const unsigned artCount=m.count-artFirst;

    // 3. Everything else from the atlas, in drawing order.
    const unsigned overlayFirst=m.count;
    auto onMap=[&](float x,float y,float margin){return x>-margin&&x<ScreenW+margin&&y>-margin&&y<ScreenH+margin;};
    if(atlas){
        // Only the whole-course view adds a marker. Local maps already
        // contain their authored start line. Integer cells keep both rows full.
        if(b==1.f){
            const auto [ax,ay]=screenAt(course.startLeft[0],course.startLeft[1]);
            const auto [bx,by]=screenAt(course.startRight[0],course.startRight[1]);
            const float dx=bx-ax,dy=by-ay,length=std::sqrt(dx*dx+dy*dy);
            if(length>.001f){
                constexpr float cell=3.f,height=2.f*cell;
                const unsigned columns=std::clamp(unsigned(std::lround(std::clamp(length,12.f,24.f)/6.f))*2,4u,8u);
                const float width=columns*cell,ux=dx/length,uy=dy/length;
                // Include the outline and a pixel of rasterization clearance.
                // Keep the complete rotated marker clear of the LCD and rows.
                const float extentX=std::abs(ux)*(width*.5f+1.f)+std::abs(uy)*(height*.5f+1.f);
                const float extentY=std::abs(uy)*(width*.5f+1.f)+std::abs(ux)*(height*.5f+1.f);
                const float left=std::ceil(Column*columnSlide)+1.f;
                const float centerX=std::clamp((ax+bx)*.5f,left+extentX+1.f,ScreenW-extentX-2.f);
                const float centerY=std::clamp((ay+by)*.5f,extentY+2.f,ScreenH-extentY-2.f);
                const float originX=std::round(centerX-ux*width*.5f+uy*height*.5f);
                const float originY=std::round(centerY-uy*width*.5f-ux*height*.5f);
                const RaceMapRect pixel{uint16_t(RaceMapWhite.x+1),uint16_t(RaceMapWhite.y+1),1,1};
                const auto rectangle=[&](float x0,float y0,float x1,float y1,uint32_t color){
                    const float x[4]={originX+ux*x0-uy*y0,originX+ux*x1-uy*y0,originX+ux*x0-uy*y1,originX+ux*x1-uy*y1};
                    const float y[4]={originY+uy*x0+ux*y0,originY+uy*x1+ux*y0,originY+uy*x0+ux*y1,originY+uy*x1+ux*y1};
                    m.addCorners(pixel,x,y,color);
                };
                rectangle(-1,-1,width+1,height+1,0x000000ffu);
                for(unsigned row=0;row<2;++row)for(unsigned column=0;column<columns;++column)
                    rectangle(column*cell,row*cell,(column+1)*cell,(row+1)*cell,
                              (column+row)%2?0xffffffffu:0x000000ffu);
            }
        }
        // Items on the course: Mario Kart 7's map markers (the Wii fake box).
        unsigned rings=0;
        for(unsigned i=0;i<std::min<unsigned>(view.items,BottomView::MaxItems);++i){
            const auto& it=view.item[i];
            const auto [x,y]=screenAt(it.x,it.z);
            if(it.marker==unsigned(BottomMarker::BlastRed)||it.marker==unsigned(BottomMarker::BlastBlue)){
                // A quarter ring texture, mirrored into the four quadrants.
                // Dad: enlarge the existing map ring, including both size limits.
                const float r=1.5f*std::clamp(it.radius/upp,8.f,36.f);
                if(!onMap(x,y,r)||rings++>=24)continue;
                const auto& art=RaceMapMk7[it.marker];
                m.add(art,x-r,y-r,x,y,0xffffffffu,false,true);
                m.add(art,x,y-r,x+r,y,0xffffffffu,true,true);
                m.add(art,x-r,y,x,y+r,0xffffffffu,false,false);
                m.add(art,x,y,x+r,y+r,0xffffffffu,true,false);
                continue;
            }
            if(!onMap(x,y,MarkerSize))continue;
            const auto& art=it.marker==unsigned(BottomMarker::FakeBox)?RaceMapFakeBox:RaceMapMk7[it.marker];
            const float h=MarkerSize*.5f;
            m.add(art,x-h,y-h,x+h,y+h,0xffffffffu,false,it.marker!=unsigned(BottomMarker::FakeBox));
        }
        // Racers: the worst position first, the local racer last (retail z).
        std::array<const BottomRacer*,12> order{};unsigned n=0;
        for(unsigned i=0;i<std::min(view.racers,12u);++i)if(!view.racer[i].local)order[n++]=&view.racer[i];
        std::sort(order.begin(),order.begin()+n,[](const BottomRacer* a,const BottomRacer* b){return a->rank>b->rank;});
        if(local)order[n++]=local;
        for(unsigned i=0;i<n;++i){
            const auto& r=*order[i];
            const auto [x,y]=screenAt(r.x,r.z);
            const float scale=r.local?LocalScale:OtherScale;
            const float face=FaceUnits*scale*Unit;
            if(!onMap(x,y,face))continue;
            if(b<1.f&&!r.local&&int(&r-view.racer.data())==view.dangerousRacer&&view.dangerAlpha>0){
                // Same selected/audible powered kart and phase as CtrlRaceChase.
                // Only the zoomed map shows it, fading with the existing zoom.
                // Shell warnings leave dangerousRacer=-1, per Dad's policy.
                const float h=face*.5f+4.f;
                const auto alpha=unsigned(std::lround(std::clamp(view.dangerAlpha,0.f,1.f)*(1.f-b)*255.f));
                float xs[4],ys[4];const float c=std::cos(view.dangerAngle),s=std::sin(view.dangerAngle);
                for(unsigned k=0;k<4;++k){const float dx=(k&1)?h:-h,dy=(k&2)?h:-h;xs[k]=x+c*dx-s*dy;ys[k]=y+s*dx+c*dy;}
                m.addCorners(RdMapWarningLight,xs,ys,0xff000000u|alpha);
            }
            if(r.local){
                // The searchlight points along the kart, its apex on the face.
                auto [hx,hy]=orientation.worldToMap(view.headingX,view.headingZ);
                const float l=std::sqrt(hx*hx+hy*hy);
                if(l>1e-4f){
                    hx/=l;hy/=l;const float px=-hy,py=hx;
                    const float tx=x+hx*LightH,ty=y+hy*LightH,w=LightW*.5f;
                    const float cxs[4]={tx-px*w,tx+px*w,x-px*w,x+px*w},cys[4]={ty-py*w,ty+py*w,y-py*w,y+py*w};
                    m.addCorners(RaceMapSearchlight,cxs,cys,LightColor);
                }
            }
            const auto& art=RaceMapFaces[std::min<unsigned>(r.character,23)];
            const uint32_t alpha=255;
            const float hf=face*.5f;
            // common_w039_map_chara_icon_{red,blue}: recolor only the
            // two shadow copies. White RGB + original alpha avoids tinting faces.
            const auto& silhouette=RaceMapFaceShadows[std::min<unsigned>(r.character,23)];
            const uint32_t outline=(r.team==RaceTeam::Red?0xff000000u:r.team==RaceTeam::Blue?0x0000ff00u:0u)|alpha;
            auto portrait=[&](const RaceMapRect& rect,float half,uint32_t color){
                const float c=std::cos(r.hitAngle),sn=std::sin(r.hitAngle);float xs[4],ys[4];
                for(unsigned j=0;j<4;++j){const float dx=(j&1)?half:-half,dy=(j&2)?half:-half;
                    xs[j]=x+c*dx-sn*dy;ys[j]=y+sn*dx+c*dy;}
                m.addCorners(rect,xs,ys,color);
            };
            const bool native=r.character>=24&&m.mii.ready;
            if(r.local&&!native)portrait(silhouette,face*.53f,(outline&0xffffff00u)|80u);
            portrait(art,hf,0xffffff00u|alpha);
            if(native){auto& q=m.miiQuads[view.tick&1][0];q=m.base[--m.count];for(unsigned k=0;k<4;++k){q.u[k]=(k&1)?1.f:0.f;q.v[k]=(k&2)?1.f:0.f;}m.miiMap=true;}
        }
    }
    const unsigned overlayCount=m.count-overlayFirst;

    // 4. The standings column and its rows over the map's left edge, then the time.
    const unsigned topFirst=m.count;
    const bool goldStandings=m.goldStandings&&!view.battle;
    if(m.standings>0){
        const float edge=Column-(1-smooth(m.standings))*(Column+4);
        if(edge>0){
            const uint32_t backing=goldStandings?0x1b1807ffu:0x101626ffu;
            const uint32_t rail=goldStandings?0x7a6d10ffu:0x5a6a8affu;
            m.add(RaceMapWhite,0,0,edge,ScreenH,backing);
            m.add(RaceMapWhite,std::max(0.f,edge-1),0,edge,ScreenH,rail);
        }
    }
    auto* flags=m.flags[view.tick&1];unsigned flagCount=0;
    if(atlas&&m.standings>0){
        // Rows slide in from the left once the race starts and move between
        // places when positions change (Mario Kart 7).
        const float slide=(1-smooth(m.standings))*-(Column+4);
        if(!m.rowsSet){for(unsigned i=0;i<view.racers;++i)m.row[i]=float(std::clamp<unsigned>(view.racer[i].rank,1,12)-1);m.rowsSet=true;}
        for(unsigned i=0;i<std::min(view.racers,12u);++i){
            const float target=float(std::clamp<unsigned>(view.racer[i].rank,1,12)-1);
            for(unsigned t=0;t<elapsed;++t)m.row[i]+=(target-m.row[i])*.22f;
            if(std::fabs(target-m.row[i])<.01f)m.row[i]=target;
        }
        auto drawRow=[&](unsigned i){
            const auto& r=view.racer[i];
            const float x=RowX+slide,y=RowTop+m.row[i]*RowPitch;
            const auto& row=goldStandings?(r.local?GoldRowPlayer:GoldRowOther)
                                         :(r.local?RaceMapRowPlayer:RaceMapRowOther);
            m.add(row,x,y,x+row.w,y+RowH);
            if(!view.battle){
                const auto& ord=RdMapOrdinals[std::clamp<unsigned>(r.rank,1,12)-1];
                const float oy=y+std::floor((RowH-ord.h)*.5f);
                m.add(ord,x+OrdinalX,oy,x+OrdinalX+ord.w,oy+ord.h);
            }
            m.add(RaceMapFaces[std::min<unsigned>(r.character,23)],x+FaceX,y+1,x+FaceX+RowIcon,y+1+RowIcon);
            if(r.character>=24&&m.mii.ready){auto& q=m.miiQuads[view.tick&1][1];q=m.base[--m.count];for(unsigned k=0;k<4;++k){q.u[k]=(k&1)?1.f:0.f;q.v[k]=(k&2)?1.f:0.f;}m.miiRow=true;}
            if(!view.battle&&r.item==FinishFlag&&m.flag.ready){
                auto& q=flags[flagCount++];
                for(unsigned k=0;k<4;++k){
                    constexpr float uv=float(FlagSize)/FlagTexture;
                    q.u[k]=float(k&1)*uv;q.v[k]=float(k>>1)*uv;
                    q.x[k]=x+ItemX+RowIcon*(k&1);q.y[k]=y+1+RowIcon*(k>>1);
                    q.color[k]=0xffffffffu;
                }
            }else if(r.item<RaceMapItems.size()&&RaceMapItems[r.item].w)m.add(RaceMapItems[r.item],x+ItemX,y+1,x+ItemX+RowIcon,y+1+RowIcon);
        };
        for(unsigned i=0;i<std::min(view.racers,12u);++i)if(!view.racer[i].local)drawRow(i);
        for(unsigned i=0;i<std::min(view.racers,12u);++i)if(view.racer[i].local)drawRow(i);
    }
    float statusRight=ScreenW-8.f,statusTop=8.f;
    if(atlas&&view.timerVisible){
        // CtrlRaceTime_refresh: minutes clamp at 99'59"999.
        unsigned ms=view.milliseconds,minutes=ms/60000,seconds=ms/1000%60,milli=ms%1000;
        if(minutes>99){minutes=99;seconds=59;milli=999;}
        const unsigned digit[7]={minutes/10,minutes%10,seconds/10,seconds%10,milli/100,milli/10%10,milli%10};
        // RaceTimerPanes: race_null, time_01, coron01, time_02, time_03, coron00, time_04..06, set_p.
        const float right=RaceTimerPanes[8].x+RaceTimerPanes[8].w*.5f;
        const float sq=m.timerSlide*m.timerSlide;
        const float lift=400.f*1.0005f*(sq>=.1f?sq-.1f:-sq)*TimerScale*Unit;
        // tt_time_E's alpha starts at pixel64 of120. Centre the visible
        // TIME + seven digit slots, retaining the original pane spacing/size.
        const auto& label=RaceTimerPanes[9];
        const float left=label.x-label.w*.5f+label.w*(64.f/120.f);
        const float centered=ScreenW*.5f-(left+right)*TimerScale*.5f;
        const float ox=centered+(TimerRight-right*TimerScale-centered)*columnSlide,oy=TimerTop+RaceTimerPanes[0].h*.5f*TimerScale-lift;
        const RaceMapRect* art[10]={&RaceMapDigits[digit[0]],&RaceMapDigits[digit[1]],&RaceMapColon,&RaceMapDigits[digit[2]],&RaceMapDigits[digit[3]],
                                    &RaceMapDot,&RaceMapDigits[digit[4]],&RaceMapDigits[digit[5]],&RaceMapDigits[digit[6]],&RaceMapTimeLabel};
        statusRight=ox+right*TimerScale;
        statusTop=oy-RaceTimerPanes[0].y*TimerScale+RaceTimerPanes[0].h*.5f*TimerScale+3.f;
        for(unsigned i=0;i<10&&m.count<QuadCapacity;++i){
            const auto& p=RaceTimerPanes[i];
            const float x=ox+p.x*TimerScale,y=oy-p.y*TimerScale,hw=p.w*.5f*TimerScale,hh=p.h*.5f*TimerScale;
            statusTop=std::max(statusTop,y+hh+3.f);
            if(!m.add(*art[i],x-hw,y-hh,x+hw,y+hh))break;
            auto& q=m.base[m.count-1];
            for(unsigned k=0;k<4;++k)q.color[k]=TimerGold[k];
        }
    }
    const unsigned topCount=m.count-topFirst;
    // Battle scores use original-font glyphs baked at their actual LCD size,
    // with no padded 3D timer sprite squeezed down to a few visible pixels.
    const unsigned scoreFirst=m.count;
    if(view.battle&&m.scores.ready&&m.standings>0){
        const float slide=(1-smooth(m.standings))*-(Column+4);
        for(unsigned i=0;i<std::min(view.racers,12u);++i){
            const auto& r=view.racer[i];char text[4];
            const unsigned n=unsigned(std::snprintf(text,sizeof text,"%u",std::min(unsigned(r.score),999u)));
            const float left=RowX+slide+OrdinalX,y=RowTop+m.row[i]*RowPitch+2.f;
            for(unsigned j=0;j<n;++j)m.add(BattleBottomScoreDigits[text[j]-'0'],left+j*9.f,y,left+(j+1)*9.f,y+15.f,r.team==RaceTeam::Red?0xff3030ffu:r.team==RaceTeam::Blue?0x4080ffffu:0xffffffffu,false,false,true);
        }
    }
    const unsigned scoreCount=m.count-scoreFirst,fadeFirst=m.count;
    if(view.fade>0)m.add(RaceMapWhite,0,0,ScreenW,ScreenH,uint32_t(std::lround(view.fade*255.f)));
    // NW4R default material: lerp(C0 = transparent black, C1 = white, texture) x vertex colour.
    if(atlas&&fills)renderer.drawScreenMaterialQuadsInPlace(&m.atlas,m.base,fills,0x00000000u,0xffffffffu);
    if(!atlas)renderer.drawScreenMaterialQuadsInPlace(nullptr,m.base,fills,0,0xffffffffu);
    if(patternCount)renderer.drawScreenMaterialQuadsInPlace(&m.pattern,m.base+patternFirst,patternCount,0,0xffffffffu);
    if(mapCount)renderer.drawScreenMaterialQuadsInPlace(mapTexture,m.base+mapFirst,mapCount,0x00000000u,0xffffffffu);
    if(artCount)renderer.drawScreenMaterialQuadsInPlace(&m.overview,m.base+artFirst,artCount,0,0xffffffffu);
    if(overlayCount)renderer.drawScreenMaterialQuadsInPlace(&m.atlas,m.base+overlayFirst,overlayCount,0x00000000u,0xffffffffu);
    if(m.miiMap)renderer.drawScreenMaterialQuadsInPlace(&m.mii,&m.miiQuads[view.tick&1][0],1,0,0xffffffffu);
    if(topCount){
        if(atlas)renderer.drawScreenMaterialQuadsInPlace(&m.atlas,m.base+topFirst,topCount,0x00000000u,0xffffffffu);
        else renderer.drawScreenMaterialQuadsInPlace(nullptr,m.base+topFirst,topCount,0,0xffffffffu);
    }
    if(flagCount)renderer.drawScreenMaterialQuadsInPlace(&m.flag,flags,flagCount,0,0xffffffffu);
    if(m.miiRow)renderer.drawScreenMaterialQuadsInPlace(&m.mii,&m.miiQuads[view.tick&1][1],1,0,0xffffffffu);
    if(scoreCount)renderer.drawScreenMaterialQuadsInPlace(&m.scores,m.base+scoreFirst,scoreCount,0x00000000u,0xffffffffu);
    // Free Roam has no timer. Retain the upper-right anchor on the lower LCD.
    const bool roamStatus=view.raceStarted&&!view.timerVisible&&
            (view.firstPerson||view.automaticThrottle);
    if(roamStatus||(atlas&&(view.timerVisible||(view.autoRace&&view.automaticThrottle)))){
        // Grow leftward from the timer's moving right edge. Hidden statuses
        // reserve no space, and every visible icon is vertically centered.
        constexpr float IconWidth=16.f,Gap=3.f;
        if(m.statusIcons.ready&&view.automaticThrottle){
            renderer.drawScreenSpriteRegion(m.statusIcons,statusRight-IconWidth,statusTop,IconWidth,IconWidth,
                72.f/128.f,0.f,104.f/128.f,32.f/64.f);
            statusRight-=IconWidth+Gap;
        }
        if(m.statusIcons.ready&&view.firstPerson){
            renderer.drawScreenSpriteRegion(m.statusIcons,statusRight-IconWidth,statusTop+2.f,IconWidth,12.f,
                0.f,0.f,64.f/128.f,48.f/64.f);
            statusRight-=IconWidth+Gap;
        }
        if(view.autoRace&&view.raceStarted&&view.tick%60<36){
            if(m.autoLabel.ready){
                renderer.drawScreenFontSprite(m.autoLabel,statusRight-RaceAutoWidth,statusTop,
                    RaceAutoWidth,RaceAutoHeight,RaceAutoWidth/m.autoLabel.gpu.width,RaceAutoHeight/m.autoLabel.gpu.height,
                    1.f,TimerGold[0],TimerGold[3],0,0xffffffffu);
            }else{
                renderer.drawScreenText("AUTO",statusRight-32.f,statusTop,1.f,TimerGold[0]);
            }
        }
    }
    if(m.count>fadeFirst)renderer.drawScreenMaterialQuadsInPlace(atlas?&m.atlas:nullptr,m.base+fadeFirst,m.count-fadeFirst,0x00000000u,0xffffffffu);
}
}
