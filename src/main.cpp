#include <mkw/race_theme.hpp>
#include <mkw/safe_input.hpp>
#include <mkw/pause_backdrop.hpp>
#include <mkw/scene_shadow_blast.hpp>
#include <mkw/driver_object_look.hpp>
#include <mkw/rd_ngc_lightning.hpp>
#include <mkw/intro_motion.hpp>
#include <mkw/rd_ship_feedback.hpp>
#include <mkw/mii_voice.hpp>
#include <mkw/race_input_buttons.hpp>
#include <mkw/notification_led.hpp>
#include <game/kart/KartAction.hh>
#include <mkw/circle_pad.hpp>
#include <mkw/gyro_trick.hpp>
#include <mkw/native_mii_portrait.hpp>
#include <mkw/native_mii_head.hpp>
#include <mkw/mii_body.hpp>
#include <mkw/mii_garage.hpp>
#include <mkw/course_effect_roots.hpp>
#include <game/field/CollisionDirector.hh>
#include <mkw/driver_item_signals.hpp>
#include <mkw/driver_collision_look.hpp>
#include <mkw/driver_look_data.hpp>
#include <mkw/driver_look_gate.hpp>
#include <mkw/sound_ids.hpp>
#include <mkw/license_times.hpp>
#include <mkw/license_records.hpp>
#include <mkw/license_save.hpp>
#include <mkw/mii_portrait.hpp>
#include <3ds.h>
#include <mkw/renderer.hpp>
#include <mkw/course_objects.hpp>
#include <mkw/course_catalog.hpp>
#include <mkw/moving_water_visuals.hpp>
#include <mkw/qa.hpp>
#include <mkw/animation.hpp>
#include <mkw/driver_controller.hpp>
#include <mkw/driver_effect_anchor.hpp>
#include <mkw/roster.hpp>
#include <mkw/garage.hpp>
#include <mkw/vehicle_animation.hpp>
#include <mkw/luma_visual.hpp>
#include <mkw/race_grid.hpp>
#include <mkw/balloon_battle.hpp>
#include <mkw/battle_round_result.hpp>
#include <mkw/balloon_battle_runtime.hpp>
#include <mkw/race_intro.hpp>
#include <mkw/intro_mesh_clearance.hpp>
#include <mkw/race_camera.hpp>
#include <mkw/race_chase_camera.hpp>
#include <mkw/race_events.hpp>
#include <mkw/race_flow_ui.hpp>
#include <mkw/race_flow_draw.hpp>
#include <mkw/kart_start_effects.hpp>
#include <mkw/stadium_screen.hpp>
#include <mkw/rd_visual_feedback.hpp>
#include <mkw/neo_course_screen.hpp>
#include <mkw/kart_smoke_effects.hpp>
#include <mkw/kart_surface_effects.hpp>
#include <mkw/creature_effects.hpp>
#include <mkw/blooper_screen_effects.hpp>
#include <mkw/race_results.hpp>
#include <mkw/award_results.hpp>
#include <mkw/award_scene.hpp>
#include <mkw/staff_scene.hpp>
#include <mkw/staff_entry.hpp>
#include <mkw/gp_telemetry.hpp>
#include <mkw/trick_presentation.hpp>
#include <mkw/race_items.hpp>
#include <mkw/red_trap_visual.hpp>
#include <mkw/rd_cpu_feather.hpp>
#include <mkw/star_power.hpp>
#include <mkw/job_worker.hpp>
#include <mkw/animation_budget.hpp>
#include <mkw/render_quality.hpp>
#include <mkw/racer_visuals.hpp>
#include <mkw/race_hud.hpp>
#include <mkw/race_bottom_screen.hpp>
#include <mkw/lakitu.hpp>
#include <mkw/course_bloom.hpp>
#include <mkw/retail_bloom.hpp>
#include <mkw/rd_native_save_courses.hpp>
#include <mkw/course_lighting.hpp>
#include <game/kart/KartCollide.hh>
#include <game/kart/BattleEvents.hh>
#include <mkw/coin_battle_runtime.hpp>
#include <mkw/battle_session.hpp>
#include <mkw/race_effects.hpp>
#include <mkw/resource_load.hpp>
#include <mkw/loading_screen.hpp>
#include <mkw/kart_item_effects.hpp>
#include <mkw/water_feedback14.hpp>
#include <mkw/water_surface.hpp>
#include <mkw/rd_water_propeller.hpp>
#include <mkw/rd_standard_glider.hpp>
#include <mkw/kart_effect_lod.hpp>
#include <mkw/kart_wall_contact.hpp>
#include <mkw/bullet_bill.hpp>
#include <mkw/player_shadow.hpp>
#include <mkw/course_shadow_lights.hpp>
#include <mkw/scene_shadow.hpp>
#include <mkw/scene_shadow_occlusion.hpp>
#include <mkw/scene_shadow_effects.hpp>
#include <mkw/rd_1191_shadow_order.hpp>
#include <mkw/castle_regions.hpp>
#include <mkw/camera_shake.hpp>
#include <mkw/lightning_flash.hpp>
#include <mkw/exhaust_trig.hpp>
#include <mkw/opponent_effects.hpp>
#include <mkw/bike_drift_effects.hpp>
#include <mkw/bike_scrape_effects.hpp>
#include <mkw/menu_ui.hpp>
#include <mkw/race_assist.hpp>
#include <mkw/shadow_routes.hpp>
#include <mkw/course_pressure.hpp>
#include <mkw/menu_transition.hpp>
#include <mkw/title_music.hpp>
#include <mkw/menu_chrome.hpp>
#include <mkw/menu_vehicle_icons.hpp>
#include <mkw/menu_renderer.hpp>
#include <mkw/menu_cup_preview.hpp>
#include <mkw/menu_models.hpp>
#include <mkw/settings_preview.hpp>
#include <mkw/menu_movie_audio.hpp>
#include <mkw/menu_audio_assets.hpp>
#include <mkw/menu_sound.hpp>
#include <mkw/race_sound.hpp>
#include <mkw/explosion_audio.hpp>
#include <mkw/sound_system.hpp>
#include <mkw/runtime_profile.hpp>
#include <mkw/presentation_cadence.hpp>
#include <mkw/menu_autopilot.hpp>
#include <mkw/menu_profile.hpp>
#include <mkw/asset_loader.hpp>
#include <mkw/asset_pack.hpp>
#include <game/kart/Status.hh>
#include <abstract/File.hh>
#include <egg/core/ExpHeap.hh>
#include <egg/core/SceneManager.hh>
#include <host/SceneCreatorDynamic.hh>
#include <host/KTestSystem.hh>
#include <game/system/RaceConfig.hh>
#include <game/system/RaceManager.hh>
#include <game/system/CourseMap.hh>
#include <game/kart/KartState.hh>
#include <game/system/ResourceManager.hh>
#include <game/system/KPadDirector.hh>
#include <game/render/KartCamera.hh>
#include <game/kart/KartObjectManager.hh>
#include <game/kart/KartSuspensionPhysics.hh>
#include <game/kart/KartMove.hh>
#include <game/kart/KartScale.hh>
#include <game/kart/KartPhysics.hh>
#include <game/kart/KartJump.hh>
#include <game/kart/KartHalfPipe.hh>
#include <game/field/ObjectDirector.hh>
#include <cstdio>
#include <cstdlib>
#include <malloc.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <new>
#include <optional>

// Heap split sized for the smallest launch mode, Old 3DS (64 MB application
// region): LINEAR 32 MiB leaves about 29 MiB of ordinary heap there. Kinoko's
// 16 MiB arena lives in that heap, so the racers' animation banks (about
// 11 MiB) are stored in LINEAR (animation.cpp); a race then peaks near 21 MiB
// of heap and 25 MiB of LINEAR. Menu texture residency adapts to the free
// LINEAR space. A New 3DS's larger region goes to the heap. The emulator gives
// homebrew 96 MB, so it cannot show an Old 3DS shortage.
extern "C" u32 __ctru_linear_heap_size=32u<<20;
// libctru carves the main thread's stack from the start of that heap (initSystem), 32 KiB
// by default. main's frame alone is about 26 KiB, so the menu loop's callbacks overran it
// into unmapped memory below 0x08000000; 64 KiB costs 32 KiB of ordinary heap.
// RD's expanded license tables are copied by the menu transition snapshots.
// Keep the main frame and nested menu/save frames inside the mapped stack.
extern "C" u32 __stacksize__=256u<<10;

namespace K = Kinoko;
static constexpr const char* DATA = "sdmc:/3ds/rd-3ds";
namespace mkw {extern std::atomic<unsigned> fileOpens;extern std::atomic<unsigned long long> fileOpenTicks;}
static bool exists(const char* p) { FILE* f=fopen(p,"rb"); if(!f)return false; fclose(f);return true; }
static K::u8* replayData=nullptr;
using mkw::Courses;
using mkw::CourseCount;
static unsigned courseChoice=0,driverChoice=0,vehicleChoice=0;
static bool fullRace=false,automaticDrift=false;
static unsigned selectedEngineClass=2,selectedRaceMode=1;
static bool selectedMirror=false,selected200cc=false,selectedTeams=false,selectedAutoRace=false;
static mkw::RaceTeam selectedHumanTeam=mkw::RaceTeam::Red;
static unsigned selectedCpu=1,selectedCpuVehicles=0,selectedItems=0;
// Time Trials: one racer, no item boxes, a Triple Mushroom at the start, and
// the best finish per course kept on the SD card (milliseconds, 0 = none).
static bool timeTrial=false,freeRoam=false;
static bool battleMode=false,coinRunnersMode=false;
static unsigned battleTicks=0;
static mkw::BalloonBattle balloonBattle;
static mkw::BalloonBattleRuntime balloonRuntime;
static mkw::CoinBattleRuntime coinBattle;
static unsigned battleScore(unsigned racer){return coinRunnersMode?coinBattle.score(racer):balloonBattle.score(racer);}
static unsigned battleRank(unsigned racer){return coinRunnersMode?coinBattle.rank(racer):balloonBattle.rank(racer);}
static mkw::CourseBestTimes bestTimes{};
static unsigned activeLicense=0;
static mkw::LicenseRecords activeRecords{};
static std::array<mkw::LicenseSave,4> licenseSaves{};
static std::array<bool,4> damagedLicenses{};
static constexpr const char* LicenseDirectory="sdmc:/3ds/rd-3ds";
static constexpr const char* GraphicsSettingsPath="sdmc:/3ds/rd-3ds/graphics.dat";
struct GraphicsSettingsWrite {
    mkw::GraphicsSettings value;
    std::atomic<int> result{0};
};
static bool startGraphicsWrite(const std::shared_ptr<GraphicsSettingsWrite>& request){
    using Context=std::shared_ptr<GraphicsSettingsWrite>;
    auto* context=new(std::nothrow) Context(request);
    if(!context)return false;
    s32 priority=0x30;svcGetThreadPriority(&priority,CUR_THREAD_HANDLE);
    auto writer=[](void* data){
        const std::unique_ptr<Context> owned(static_cast<Context*>(data));
        auto& job=**owned;
        const bool saved=mkw::saveGraphicsSettings(GraphicsSettingsPath,job.value);
        job.result.store(saved?1:-1,std::memory_order_release);
    };
    if(threadCreate(writer,context,64*1024,priority,-2,true))return true;
    delete context;return false;
}
struct LicenseSelectionSaveJob final:mkw::AssetJob {
    unsigned slot=0;mkw::LicenseSave value;bool ok=false;
    void run()override{
        ok=mkw::writeLicenseOptions(LicenseDirectory,slot,value);
    }
};
static bool persistLicense(unsigned slot,mkw::LicenseSave& save,
                           mkw::LoadingWheel wheel=mkw::LoadingWheel::Normal){
    mkw::LoadingScope loading(wheel);
    return mkw::writeLicenseSave(LicenseDirectory,slot,save);
}
class GyroTrickDevice {
public:
    GyroTrickDevice(){
        float coefficient=0;
        if(R_SUCCEEDED(HIDUSER_EnableGyroscope())){
            ready_=true;
            if(R_SUCCEEDED(HIDUSER_GetGyroscopeRawToDpsCoefficient(&coefficient))&&
               std::isfinite(coefficient)&&coefficient>0)
                scale_=coefficient>1.f?1.f/coefficient:coefficient;
            else{HIDUSER_DisableGyroscope();ready_=false;}
        }
    }
    ~GyroTrickDevice(){if(ready_)HIDUSER_DisableGyroscope();}
    void reset(){input_.reset();}
    void read(bool active){
        if(!ready_||!active){reset();return;}
        angularRate rate{};hidGyroRead(&rate);
        // libctru angularRate: y=Pitch, x=Roll, z=Yaw. Turning in place
        // (Yaw) is deliberately excluded from the steering-wheel gesture.
        input_.sample(rate.y*scale_,rate.x*scale_);
    }
    K::System::Trick step(){return K::System::Trick(input_.step());}
private:
    mkw::GyroTrick input_;float scale_=0;bool ready_=false;
};
static void loadBestTimes(){bestTimes=licenseSaves[activeLicense].times;}
static bool saveBestTimes(){licenseSaves[activeLicense].times=bestTimes;return persistLicense(activeLicense,licenseSaves[activeLicense]);}
static bool courseAvailable(unsigned i){return Courses[i].supported&&exists("Race/Common.szs")&&exists(Courses[i].archive)&&exists(Courses[i].models)&&(!*Courses[i].sky||exists(Courses[i].sky));}
static void showControls(bool ready){
    consoleClear();printf("MKW/ MARIO KART RECOMPILED 3DS\n%s / manual drift\n",Courses[courseChoice].name);
    printf("3DS CONTROLS\nCircle Pad: steer  A: accelerate\nB: brake  R: hop/drift  L: use item\nD-pad: trick / bike wheelie\nSTART: maps/pause  SELECT: restart\nX/Y: character  B+X/Y: vehicle\n");
    if(!ready)printf("Missing selected course data.\n");
}
static mkw::NativeMii selectedRaceMii{};
static uint8_t selectedMiiVoice=0;
static mkw::MiiBodySpec selectedMiiBody{};
static unsigned selectedGarageIndex(){return driverChoice<24?driverChoice*mkw::VehiclesPerDriver+vehicleChoice:unsigned(mkw::GarageChoices.size())+mkw::miiGarageOffset(selectedMiiBody.retailCharacter)+vehicleChoice;}
static const auto& selectedVehicle(){return mkw::raceGarageChoice(selectedGarageIndex());}
static mkw::CpuRoster selectedRoster;
static std::array<uint8_t,12> selectedStartPositions{};
static void configure(K::System::RaceConfig* config,void* context) {
    if(replayData){config->setGhost(replayData);config->raceScenario().players[0].type=K::System::RaceConfig::Player::Type::Ghost;return;}
    auto& s=config->raceScenario();s.course=Courses[courseChoice].id;
    s.courseArchive=Courses[courseChoice].archive;
    s.engineClass=uint8_t(selectedEngineClass);s.mirror=selectedMirror;s.replaceMirrorWith200cc=selected200cc;
    s.cpuDifficulty=uint8_t(selectedCpu);s.cpuVehicles=uint8_t(selectedCpuVehicles);s.itemMode=uint8_t(selectedItems);
    s.gameMode=static_cast<K::System::RaceConfig::Scenario::GameMode>(selectedRaceMode);
    s.freeRoam=fullRace&&freeRoam;
    s.teams=selectedTeams;s.humanTeam=uint8_t(selectedHumanTeam);s.battleType=coinRunnersMode?1:0;
    if(fullRace){static_cast<mkw::RaceGrid*>(context)->autoDriveLocal=selectedAutoRace;static_cast<mkw::RaceGrid*>(context)->configure(*config,selectedGarageIndex(),(timeTrial||freeRoam)?1:12,selectedRoster.ready?&selectedRoster.choices:nullptr);for(unsigned i=0;i<s.playerCount;++i)s.players[i].startPosition=selectedStartPositions[i];if(!selectedAutoRace)s.players[0].driftIsAuto=automaticDrift;return;}
    auto& p=s.players[0];p.type=K::System::RaceConfig::Player::Type::Local;
    const auto& driver=selectedVehicle();
    p.character=static_cast<K::Character>(driver.character);p.vehicle=static_cast<K::Vehicle>(driver.vehicle);p.driftIsAuto=false;
}
static mkw::Vec3 vec(const K::EGG::Vector3f& v){return {v.x,v.y,v.z};}
static char resourceFailure[96]{};
static void recordResourceFailure(const char* text){
    if(std::strncmp(text,"FAIL ",5))return;
    std::snprintf(resourceFailure,sizeof resourceFailure,"%s",text+5);
    FILE* failureLog=fopen("sdmc:/3ds/rd-3ds/race-load-errors.txt","a");
    // Asset loading runs after chdir(assetRoot). Keep a diagnostic even if
    // the absolute SD alias cannot be opened by this runtime environment.
    if(!failureLog)failureLog=fopen("race-load-errors.txt","a");
    if(FILE* f=failureLog){
        const auto heap=mallinfo();
        const auto& course=Courses[std::min(courseChoice,unsigned(std::size(Courses)-1))];
        fprintf(f,"%s; course=%u name=%s content=%s variant=%u type=%u; linear=%lu vram=%lu heap=%lu/%lu unused=%lu\n",text,courseChoice,course.name,course.content,course.variant,course.variantType,(unsigned long)linearSpaceFree(),(unsigned long)vramSpaceFree(),(unsigned long)heap.uordblks,(unsigned long)envGetHeapSize(),(unsigned long)heap.fordblks);fclose(f);
    }
}
// Release builds (CIA or SD-backed 3DSX): no test hooks or general runtime log;
// with kQa false the compiler drops those branches and their text.
#ifdef MKW_RELEASE
static constexpr bool kQa=false;
static inline void report(const char* text){recordResourceFailure(text);}
#define LOGF(...) do{}while(0)
#else
static constexpr bool kQa=true;
static void report(const char* text) {
    recordResourceFailure(text);
    if(FILE* f=fopen("sdmc:/3ds/rd-3ds/runtime.log","a")){fprintf(f,"%s\n",text);fclose(f);}
}
#define LOGF(...) do{char logLine_[256];snprintf(logLine_,sizeof logLine_,__VA_ARGS__);report(logLine_);}while(0)
#endif
// Narrow pause regression trace, written only at a START/menu transition.
// Keep the last transition even in release packages; no per-frame SD writes.
static void recordPauseStage(const char* stage,bool begin=false){
#ifndef MKW_RELEASE
    if(FILE* f=fopen("sdmc:/3ds/rd-3ds/pause-transition.txt",begin?"w":"a")){
        fprintf(f,"HW87 %s\n",stage);fclose(f);
    }
#endif
}
// QA captures: a stereo frame also writes its right eye beside the left
// (name.ppm -> name-right.ppm).
static void saveRightEye(mkw::Renderer& renderer,const char* path){
    if(!renderer.stereoShown())return;
    std::vector<uint8_t> pixels(400*240*3);std::string right(path);
    const auto dot=right.rfind(".ppm");if(dot==std::string::npos)return;
    right.insert(dot,"-right");
    // Each eye's image must be what its LCD framebuffer received.
    bool presented=renderer.captureTop(pixels.data(),0)&&renderer.presentedMatches(pixels.data(),0);
    if(renderer.captureTop(pixels.data(),1)){
        presented&=renderer.presentedMatches(pixels.data(),1);
        if(FILE* f=fopen(right.c_str(),"wb")){fprintf(f,"P6\n400 240\n255\n");fwrite(pixels.data(),1,pixels.size(),f);fclose(f);}
    }else presented=false;
    if(!presented){std::string line="FAIL stereo presentation ";line+=path;report(line.c_str());}
}
// Stereo menus (docs/STEREO_3D.md), Mario Kart 7's garage: the backdrop pane
// (quad 0) at the garage's back wall behind the selection models, enlarged
// about the screen centre by its shift so neither eye bares an edge; the
// models in front of it; the other panes on the screen plane.
static void drawMenuBackdrop(mkw::Renderer& renderer,mkw::MenuRenderer& menuRenderer,const std::vector<mkw::UiQuad>& quads,float power=1.f){
    const float parallax=mkw::MenuModels::backdropParallax(renderer);
    unsigned count=quads.empty()?0u:1u;
    // Only the leading title wall belongs to the upper backdrop. The later
    // ordinary Background quad supplies the lower LCD, even when a fading
    // Press A emits no content quads between those two groups.
    while(count<quads.size()&&quads[count].titleWall)++count;
    if((parallax==0&&power>=1.f)||!count){menuRenderer.draw(renderer,quads,false,0,count);return;}
    static std::vector<mkw::UiQuad> backdrop;
    backdrop.assign(quads.begin(),quads.begin()+count);
    const float grow=(400.f+std::fabs(parallax))/400.f;
    // Only the signal expands. The glass, bezel and raster stay full-size,
    // including clipped columns. Hidden feeds were primed before drawing.
    const float t=std::clamp((power-.13f)/.87f,0.f,1.f);
    const float height=.018f+.982f*t*t*(3.f-2.f*t);
    for(auto& q:backdrop){
        if(power<1.f&&q.titleWall&&q.movie!=~0u&&!q.moviePreload){
            if(power<=0.f)q.moviePreload=true;
            q.y+=q.h*.5f*(1.f-height);
            q.h*=height;
        }
        q.x=200.f+(q.x-200.f)*grow;q.y=120.f+(q.y-120.f)*grow;q.w*=grow;q.h*=grow;
    }
    renderer.setScreenDepth(parallax);
    menuRenderer.draw(renderer,backdrop,false,power<1.f?1:0,count);
    if(power>0.f&&power<.6f){
        // Each mask stores its clipped range within a 100px tube. Inset the
        // phosphor line at *real* cell edges, never at the viewport edge.
        for(const auto& q:backdrop){
            if(!q.titleWall||q.movie!=~0u||q.u1<=q.u0)continue;
            const float width=q.w/(q.u1-q.u0);
            const float l=q.x+width*std::max(0.f,.055f-q.u0);
            const float r=q.x+q.w-width*std::max(0.f,q.u1-.055f);
            if(r<=l)continue;
            const float y=q.y+q.h*.5f;
            const float corners[4][2]={{l,y-1},{r,y-1},{l,y+1},{r,y+1}},uv[4][2]{};
            const uint32_t colors[4]={0xcceeffff,0xcceeffff,0xcceeffff,0xcceeffff};
            renderer.drawScreenMaterialQuad(nullptr,corners,uv,colors,0,0xffffffff,1.f-power/.6f,true);
        }
    }
    renderer.setScreenDepth(renderer.stereoLayer(mkw::stereo::PaneLayer));
}
static bool capturePauseBackdrop(mkw::Renderer& renderer,mkw::Texture& picture){
    using namespace mkw::pauseBackdrop;
    std::unique_ptr<std::uint8_t[]> frame(new(std::nothrow) std::uint8_t[FrameBytes]);
    if(!frame||!renderer.captureTop(frame.get()))return false;
    std::unique_ptr<std::uint8_t[]> scratch(new(std::nothrow) std::uint8_t[ScratchBytes]);
    std::unique_ptr<std::uint8_t[]> pixels(new(std::nothrow) std::uint8_t[TextureBytes]);
    if(!scratch||!pixels)return false;
    blur(frame.get(),scratch.get(),pixels.get());
    return picture.initRgba8(TextureWidth,TextureHeight,pixels.get(),TextureBytes);
}
static void drawPauseBackdrop(mkw::Renderer& renderer,const mkw::Texture& picture){
    using namespace mkw::pauseBackdrop;
    renderer.drawScreenSprite(picture,0,0,ScreenWidth,ScreenHeight,
        float(Width)/TextureWidth,float(Height)/TextureHeight,1.f,0xc8c8c8ff);
}
// Menu content is composed once, then its semantic groups are independently
// laid out for the preview LCD and the lower selection LCD.
static bool menuOnBottom(mkw::UiPage page){
    // Opaque pause pages keep the upper LCD until the renderer can retain
    // the paused race image independently of the released scenery meshes.
    return page!=mkw::UiPage::Strap&&page!=mkw::UiPage::Intro&&
           page!=mkw::UiPage::Pause&&page!=mkw::UiPage::QuitConfirm;
}
// Runs a frame-local lambda as a JobWorker job.
template<class F> void runJob(void* f){(*static_cast<F*>(f))();}
static int startupFailure(const char* message){
    consoleInit(GFX_BOTTOM,nullptr);
    printf("MKW startup failed\n%s\n\n",message);
    printf("3DSX needs SD resources in:\n/3ds/rd-3ds/\n\nAzahar: set the virtual SD root\nto the packaged build/playable\ndirectory.\n\nPress B or START to exit.\n");
    while(aptMainLoop()){
        if(!mkw::scanInput())continue;
        if(hidKeysDown()&(KEY_B|KEY_START))break;
        gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();
    }
    gfxExit();return 1;
}
struct CourseLayerContext {const mkw::Model* model;const char* content;bool transparent,roadOverlay;std::size_t start,end;};
bool mkw::coursePressure::visible(void* data,std::size_t i){
        const auto& c=*static_cast<const CourseLayerContext*>(data);
        if(i<c.start||i>=c.end)return false;
        const auto& sub=c.model->submeshes[i];
        return mkw::rr1191ShadowOrder::selected(c.content,c.model->indexCount,sub.first,sub.count,
                                                sub.flags,sub.lighting,c.transparent,c.roadOverlay);
}
// Source DrawXlu surfaces do not write depth. Submit them after opaque
// actors: Koopa Cape's tunnel must cover morays, and Coconut Mall's glass
// floor must composite over the submerged palm trunks like the scenery.
// Context is copied by Renderer.
static void drawCourseLayer(mkw::Renderer& renderer,const mkw::Model& model,
                            const C3D_Mtx& transform,const char* content,bool transparent,bool roadOverlay=false,
                            std::size_t start=0,std::size_t end=SIZE_MAX){
    const CourseLayerContext context{&model,content,transparent,roadOverlay,start,end};
    renderer.draw(model,transform,false,nullptr,context,mkw::coursePressure::visible);
}


// NW4R draws opaque geometry before DrawXlu, including vrcorn materials.
// A transparent sky plane may write depth, so opaque sky objects must already
// supply the background before its source-alpha blend is evaluated.
static void drawSkyLayer(mkw::Renderer& renderer,const mkw::Model& model,
                         const C3D_Mtx& transform,bool transparent){
    // Original vrcorn CLR0 animates C0 alpha on its three lightning planes.
    const bool lightning=std::strcmp(Courses[courseChoice].content,"rd_dx_70_0")==0&&model.submeshes.size()==4;
    mkw::SubmeshOverride overrides[4]{};
    if(lightning){
        for(unsigned i=0;i<3;++i){
            overrides[i+1].flags=mkw::SubmeshOverride::Tint;
            std::fill_n(overrides[i+1].tint,3,1.f);
            overrides[i+1].tint[3]=mkw::rdNgcLightning::Alpha[i][renderer.animationFrame%mkw::rdNgcLightning::Frames]/255.0f;
        }
        renderer.setOverrides(overrides,4);
    }
    struct Context {const mkw::Model* model;bool transparent;};
    const Context context{&model,transparent};
    C3D_Mtx skyTransform=transform;
    // This sky's source TopN raises its dome by 40000. Lower that authored
    // offset for the 3DS race framing so the cloud band reaches the horizon.
    if(std::strcmp(Courses[courseChoice].content,"rd_dx_60_1")==0)
        Mtx_Translate(&skyTransform,0,-40000.f,0,true);
    renderer.draw(model,skyTransform,true,nullptr,context,[](void* data,std::size_t i){
        const auto& c=*static_cast<const Context*>(data);
        const auto& sub=c.model->submeshes[i];
        const bool authoredOpaque=sub.lighting&(mkw::retail::AuthoredOpaqueBlend|(1u<<27));
        return (bool(sub.flags&2)&&!authoredOpaque)==c.transparent;
    });
    if(lightning)renderer.setOverrides(nullptr,0);
}

int main() {
    osSetSpeedupEnable(true); // Supported New 3DS CPU/L2 mode; simulation remains fixed at 60 Hz.
    gfxInitDefault();
    mkw::NotificationLed notificationLed;
    // Saves are writable SD data for both CIA and external-resource 3DSX.
    mkdir("sdmc:/3ds",0777);mkdir(LicenseDirectory,0777);
    if(kQa)mkdir(DATA,0777);
    if(kQa)if(FILE* f=fopen("sdmc:/3ds/rd-3ds/runtime.log","w")){fputs("MKW ARM11 startup\n",f);fclose(f);}
    // Embedded assets are read in place; writable diagnostics stay on SD.
    struct AssetMount {
        bool mounted=R_SUCCEEDED(romfsInit());
        ~AssetMount(){mkw::pack::close();if(mounted)romfsExit();}
    } assets;
    // Packaging, not QA/release mode, determines where the assets live.
    // CIA has embedded RomFS; the ordinary 3DSX uses its matching SD package.
    const char* assetRoot=assets.mounted?"romfs:/":DATA;
    report(assets.mounted?"assets: embedded RomFS":"assets: external SD package");
    if(chdir(assetRoot)!=0||!exists("Race/Common.szs")){
        report("FAIL asset directory or Race/Common.szs");
        return startupFailure("Game resources could not be found.");
    }
    // ARM11 VFP: round-to-nearest, flush denormals. Keep Kinoko's explicit Wii
    // arithmetic and disable compiler FP contraction; ghost trace is the oracle.
    unsigned fpscr;asm volatile("vmrs %0, fpscr":"=r"(fpscr));
    fpscr=(fpscr&~(3u<<22))|(1u<<24);asm volatile("vmsr fpscr, %0"::"r"(fpscr));
    void* memory=memalign(32,K::MEMORY_SPACE_SIZE);
    if(!memory){report("FAIL simulation heap reservation");return startupFailure("Simulation memory allocation failed.");}
    auto* heap=K::EGG::ExpHeap::create(memory,K::MEMORY_SPACE_SIZE,K::DEFAULT_OPT);
    if(!heap){report("FAIL simulation heap create");return startupFailure("Simulation heap creation failed.");}
    heap->becomeCurrentHeap();K::EGG::SceneManager::SetRootHeap(heap);
    char line[256];LOGF("heap_reserved=%lu heap_free=%lu fpscr=%08x",(unsigned long)K::MEMORY_SPACE_SIZE,(unsigned long)heap->getAllocatableSize(),fpscr);
    K::EGG::Vector3f test(3,4,0);
    LOGF("math_length=%.9f bits=%08lx",test.length(),(unsigned long)K::f2u(test.length()));
    if(kQa)setenv("KINOKO_FILESYSTEM_ROOT",assetRoot,1);
    bool qaMode=false;if(kQa)for(const char* test:{"trace","smoke","controls","replay","effects","animation","roster","garage","garage_controls","menu","objects"}){char marker[64];snprintf(marker,sizeof marker,"sdmc:/3ds/rd-3ds/%s-test.txt",test);qaMode|=exists(marker);}
    fullRace=!qaMode;
    GyroTrickDevice gyroTrick;
    // consoleInit changes the bottom LCD to RGB565 and disables double buffering.
    // The normal dual-screen renderer transfers RGB8 frames, so only QA modes
    // that actually use the text console may take ownership of that screen.
    if(qaMode&&!exists("sdmc:/3ds/rd-3ds/menu-test.txt"))consoleInit(GFX_BOTTOM,nullptr);
    auto profiler=std::make_unique<mkw::RuntimeProfile>();
    using Profile=mkw::RuntimeProfile;
    auto autopilot=std::make_unique<mkw::MenuAutopilot>();
    const bool autoplay=kQa&&!qaMode&&autopilot->open("sdmc:/3ds/rd-3ds/menu-autoplay.txt");
    // race-capture.txt holds the sampling interval in simulation steps (default 20);
    // a second nonzero number also captures every presented frame from the
    // end-of-race menu's choice until the race is left (its fade to black).
    unsigned raceCaptureEvery=0,raceCaptured=~0u;bool raceCaptureLeave=false;
    if(autoplay)if(kQa)if(FILE* f=fopen("sdmc:/3ds/rd-3ds/race-capture.txt","r")){unsigned n=0,leave=0;const int got=fscanf(f,"%u %u",&n,&leave);raceCaptureEvery=got>=1&&n>1?n:20;raceCaptureLeave=got==2&&leave;fclose(f);}
    const bool raceCapture=raceCaptureEvery>0;
    auto menuProfile=std::make_unique<mkw::MenuProfile>();
    if(autoplay||(kQa&&exists("sdmc:/3ds/rd-3ds/menu-performance.txt")))menuProfile->enable();
    using MenuStage=mkw::MenuProfile::Stage;
    uint64_t raceLoadStart=0;
    // QA: race load stage timing with file-open counts.
    uint64_t stageTick=0;unsigned stageOpens=0;unsigned long long stageOpenTicks=0;
    auto stage=[&](const char* name){
        const auto now=svcGetSystemTick();const unsigned opens=mkw::fileOpens.load();const auto openTicks=mkw::fileOpenTicks.load();
        if(stageTick&&menuProfile->enabled()){char text[160];snprintf(text,sizeof text,"load %s %.1f ms, %u opens (%.1f ms opening)",name,double(now-stageTick)*1000.0/SYSCLOCK_ARM11,opens-stageOpens,double(openTicks-stageOpenTicks)*1000.0/SYSCLOCK_ARM11);menuProfile->event(text);report(text);}
        stageTick=now;stageOpens=opens;stageOpenTicks=openTicks;
    };
    auto finishAutoplay=[&](){
        if(!menuProfile->enabled())return;
        menuProfile->write("sdmc:/3ds/rd-3ds/menu-performance.csv");
        if(autoplay)if(FILE* f=fopen("sdmc:/3ds/rd-3ds/menu-autoplay-result.json","w")){fprintf(f,"{\"pass\":%s,\"races\":%u,\"failure\":\"%s\"}\n",autopilot->passed()?"true":"false",autopilot->racesStarted(),autopilot->failure());fclose(f);}
    };
    // Persistent renderer state must not consume the ARM11 main stack.
    auto rendererStorage=std::make_unique<mkw::Renderer>();
    auto& renderer=*rendererStorage;
    if(!renderer.init()){report("FAIL Citro3D initialization");return startupFailure("Citro3D initialization failed.");}
    // The startup save read also needs an RGB8 lower LCD (the debug console
    // otherwise leaves RGB565 active until the first menu).
    if(!renderer.enableBottom()){renderer.shutdown();return startupFailure("Lower LCD initialization failed.");}
    mkw::initializeLoadingScreen(renderer);
    // Stereo 3D (docs/STEREO_3D.md): New 3DS with a 3D screen only. QA can pin
    // the slider with stereo-slider.txt (0..1) for lockstep captures.
    if(renderer.stereoCapable()){
        float slider=-1;
        if(kQa)if(FILE* f=fopen("sdmc:/3ds/rd-3ds/stereo-slider.txt","r")){if(fscanf(f,"%f",&slider)!=1)slider=-1;fclose(f);}
        renderer.setSliderOverride(slider);
        LOGF("stereo capable slider_override=%.2f",slider);
    }else report("stereo unavailable (2D model)");
    // Second-core presentation jobs (racer posing); none run while the race steps.
    if(!mkw::jobWorker().start())report("job worker unavailable: presentation jobs run on core 0");
    // Race frames draw on the second core one frame behind their recording
    // (src/render_thread.cpp); menus draw immediately.
    if(!renderer.startRenderThread())report("render thread unavailable: race frames draw on core 0");
    mkw::MenuState menu;
    bool new3ds=false;APT_CheckNew3DS(&new3ds);
    mkw::GraphicsSettings savedGraphics;
    mkw::loadGraphicsSettings(GraphicsSettingsPath,savedGraphics);
    menu.graphics=savedGraphics;menu.oldGraphics=!new3ds;
    if(menu.oldGraphics)mkw::restrictOldGraphics(menu.graphics);
    renderer.setGraphicsDisplay(menu.graphics.wide,menu.graphics.crt);
    std::shared_ptr<GraphicsSettingsWrite> graphicsWrite;
    const auto titleEntropy=svcGetSystemTick()^(osGetTime()*0x9e3779b97f4a7c15ull);
    menu.titleRandom=std::uint32_t(titleEntropy^(titleEntropy>>32))|1u;
    menu.vsRandom=std::uint32_t(svcGetSystemTick());
    menu.cpuRandom.state=std::uint32_t(svcGetSystemTick());
    mkw::LicenseLoad loaded;
    {mkw::LoadingScope loading;loaded=mkw::loadLicenseSaves(LicenseDirectory,licenseSaves);
    for(unsigned slot=0;slot<4;++slot){
        auto& save=licenseSaves[slot];
        damagedLicenses[slot]=loaded==mkw::LicenseLoad::Damaged;
        if(loaded==mkw::LicenseLoad::Missing){
            const bool times=mkw::loadLicenseTimes(LicenseDirectory,slot,save.times);
            const bool records=mkw::loadLicenseRecords(LicenseDirectory,slot,save.records);
            save.occupied=times||records;
        }
        menu.licenseBestTimes[slot]=save.times;menu.licenseOccupied[slot]=save.occupied;menu.licenseCups[slot]=save.cups;menu.licenseNames[slot]=save.name;menu.licenseUnlocks[slot]=save.unlockFlags;menu.saveFailed|=damagedLicenses[slot];
    }
    }
    {unsigned last=mkw::lastLicenseSlot(LicenseDirectory);
     if(last>=4||!menu.licenseOccupied[last]){last=0;for(unsigned i=0;i<4;++i)if(menu.licenseOccupied[i]){last=i;break;}}
     // Load the selected profile before any strap/title input can reach
     // the shared menu autosave path. Rules must never be replaced by UiSelection defaults.
     if(licenseSaves[last].occupied)menu.selection=licenseSaves[last].settings;
     else menu.selection.license=last;}
    mkw::MenuRenderer menuRenderer;
    struct LicensePortraitCache {mkw::NativeMii identity{};bool checked=false;std::vector<std::uint8_t> rgba;};
    std::array<LicensePortraitCache,4> licensePortraits;
    auto publishLicensePortraits=[&](const std::vector<mkw::UiQuad>& visible){
        std::array<bool,4> needed{};
        for(const auto& q:visible)if(q.licensePortrait<4)needed[q.licensePortrait]=true;
        for(unsigned slot=0;slot<4;++slot){
            auto& cached=licensePortraits[slot];const auto& save=licenseSaves[slot];
            if(!save.occupied||cached.identity!=save.nativeMii){
                menuRenderer.clearLicensePortrait(renderer,slot);cached.rgba.clear();cached.checked=false;cached.identity=save.nativeMii;
            }
            if(!needed[slot]||!save.occupied)continue;
            if(!cached.checked){
                renderer.waitForGpu();cached.checked=true;
                mkw::composeNativeMiiPortrait(save.nativeMii,128,cached.rgba);
                if(cached.rgba.empty())report("Native Mii portrait unavailable: CFL resource or model failure");
            }
            if(!cached.rgba.empty()&&!menuRenderer.hasLicensePortrait(slot)){
                renderer.waitForGpu();menuRenderer.setLicensePortrait(renderer,slot,128,128,cached.rgba.data(),cached.rgba.size());
            }
        }
    };
    // CFL portrait baking is synchronous GPU work. Finish all saved-license
    // portraits before the opening/title is shown, not during its cross-LCD exit.
    {
        mkw::LoadingScope loading;
        std::vector<mkw::UiQuad> portraits(licenseSaves.size());
        for(unsigned slot=0;slot<portraits.size();++slot)portraits[slot].licensePortrait=slot;
        publishLicensePortraits(portraits);
    }
    // Original animation banks keep palette workspaces; they must not occupy
    // the 3DS main thread's small stack alongside the race renderer.
    auto menuModelStorage=std::make_unique<mkw::MenuModels>();
    auto& menuModels=*menuModelStorage;
    mkw::SettingsPreview settingsPreview;
    for(unsigned slot=0;slot<licenseSaves.size();++slot)menuModels.setIdentity(renderer,slot,slot==menu.selection.license&&menu.selection.miiSelected?selectedRaceMii:licenseSaves[slot].nativeMii);
    mkw::MenuMovieAudio menuAudio;
    mkw::MenuVehicleIcons menuIcons;
    mkw::UiRaceView uiRace;
    // Wii presentation is confined to the upper LCD. Keep both lower buffers
    // black rather than allocating a second GPU render target.
    if(fullRace){
        for(unsigned i=0;i<2;++i){
            u16 w=0,h=0;auto* framebuffer=gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,&w,&h);
            if(framebuffer)std::memset(framebuffer,0,size_t(w)*h*3);
            gfxSwapBuffers();
        }
        gfxFlushBuffers();
    }
    hidSetRepeatParameters(24,6); // Source menus repeat directions; A/B are edge-triggered.
    if(fullRace){
        mkw::MenuMovieAudio::initialize();
        // Retail sound engine (docs/AUDIO_SOURCE.md); silent when the DSP is unavailable.
        const bool sound=mkw::SoundSystem::instance().start();
        LOGF("sound: %s linear_free=%lu",sound?"engine running":mkw::MenuMovieAudio::dspReady()?"archive unavailable, silent":"DSP unavailable, silent",(unsigned long)linearSpaceFree());
    }
    // Preview fixture used by the explicit one-shot file launcher.
    // The fixture is ephemeral: no race results or license progress are saved.
    K::EGG::SceneManager* menuAwardScenes=nullptr;
    auto previewAward=[&](unsigned rank,K::EGG::SceneManager* existingScenes=nullptr){
        mkw::AwardResults preview;preview.valid=true;preview.count=12;preview.mode=0;
        preview.cup=0;preview.engineClass=2;preview.grade=rank==1?6:0;
        for(unsigned i=0;i<preview.count;++i){
            const auto& choice=mkw::GarageChoices[i*mkw::VehiclesPerDriver];
            preview.players[i]={uint8_t(i),uint8_t(choice.character),uint8_t(choice.vehicle),i+1==rank,mkw::RaceTeam::None,60-i*4};
        }
        mkw::pack::open();
        // Preview has not created the normal root yet. Bootstrap its services
        // with the ceremony archive, then leave the root for AwardPhysicsScene.
        const auto previewStart=svcGetSystemTick();
        K::Host::SceneCreatorDynamic previewCreator;
        K::EGG::SceneManager localPreviewScenes(&previewCreator);
        auto& previewScenes=existingScenes?*existingScenes:localPreviewScenes;
        if(!existingScenes&&mkw::hasAwardPodium(preview)){
            K::System::RaceConfig::RegisterInitCallback([](K::System::RaceConfig* cfg,void*){
                auto& s=cfg->raceScenario();s.course=K::Course::Win_Demo;s.playerCount=1;
                s.gameMode=K::System::RaceConfig::Scenario::GameMode::Awards;
                s.players[0].type=K::System::RaceConfig::Player::Type::CPU;
            },nullptr);
            {mkw::LoadingScope loading;previewScenes.changeScene(0);}
            previewScenes.currentScene()->heap()->enableAllocation();
            previewScenes.destroyCurrentSceneNoIncoming(false);
            K::System::RaceConfig::RegisterInitCallback(nullptr,nullptr);
        }
        if(existingScenes&&previewScenes.currentSceneId()==2){
            previewScenes.currentScene()->heap()->enableAllocation();
            previewScenes.destroyCurrentSceneNoIncoming(false);
        }
        const auto outcome=mkw::runAwardPodium(renderer,preview,report,previewStart,&previewScenes);
        // A title preview owns its temporary root; restore all singleton services
        // before the normal first race creates its own root. AwardPhysicsScene
        // has already retired its child on return from runAwardPodium.
        if(!existingScenes)while(previewScenes.currentScene()){
            previewScenes.currentScene()->heap()->enableAllocation();
            previewScenes.destroyCurrentSceneNoIncoming(true);
        }
        return outcome;
    };
    // One-shot manual ceremony test. Consumed before entry.
    if(fullRace)if(FILE* f=fopen("sdmc:/3ds/rd-3ds/award-preview.txt","r")){
        unsigned rank=1;const int parsed=fscanf(f,"%u",&rank);fclose(f);
        if(parsed!=1)rank=1;rank=std::clamp(rank,1u,12u);
        std::remove("sdmc:/3ds/rd-3ds/award-preview.txt");
        const auto outcome=previewAward(rank);
        mkw::jobWorker().stop();mkw::pack::close();
        mkw::SoundSystem::instance().stop();mkw::MenuMovieAudio::shutdown();
        mkw::shutdownLoadingScreen();renderer.shutdown();gfxExit();
        return outcome==mkw::AwardSceneResult::Failed?1:0;
    }
    static mkw::MenuSound menuSound;
    static mkw::RaceSound raceSound;
    static mkw::RaceAudioFrame actors;
    mkw::menuRigidModels=!(kQa&&exists("sdmc:/3ds/rd-3ds/menu-cpu-skin.txt"));
    // Everything a page needs to appear: textures, movie streams and models.
    // The key changes only when the composed resident set can change.
    struct ResidencyKey {
        mkw::UiPage page=mkw::UiPage::Strap;unsigned cursor=0;mkw::UiSelection selection{};bool unavailable=false;
        unsigned unlockCondition=~0u,unlockBit=~0u,titleArtwork=0,titleWallColumn=~0u;
        unsigned cupPage=0,cupFromPage=~0u,cupFromCursor=0,underlayCupPage=0;
        bool modal=false;mkw::UiPage underlayPage=mkw::UiPage::Strap;unsigned underlayCursor=0;
        bool operator==(const ResidencyKey&)const=default;
    };
    auto residencyKey=[](const mkw::MenuState& state,const mkw::MenuState* underlay){
        ResidencyKey key;key.page=state.page;key.cursor=state.cursor;key.selection=state.selection;key.unavailable=state.unavailable;key.titleArtwork=state.titleArtwork;
        if(mkw::uiTitleWallPage(state.page)){
            const auto clock=state.titleMovieTicks%(mkw::RaceCupCount*2u*mkw::UiTitleWallColumnTicks);
            key.titleWallColumn=unsigned(clock/mkw::UiTitleWallColumnTicks)*2u+unsigned(clock%mkw::UiTitleWallColumnTicks!=0);
        }
        key.unlockCondition=state.unlockCondition;key.unlockBit=state.unlockBit;
        key.cupPage=state.cupPage;
        if((state.page==mkw::UiPage::Cup||state.page==mkw::UiPage::BattleCup)&&state.cupTurn.elapsed<mkw::MenuState::CupTurnFrames){
            key.cupFromPage=state.cupTurn.page;key.cupFromCursor=state.cupTurn.cursor;
        }
        if(underlay){key.modal=true;key.underlayPage=underlay->page;key.underlayCursor=underlay->cursor;key.underlayCupPage=underlay->cupPage;}
        return key;
    };
    auto residentQuads=[&](const mkw::MenuState& state,const mkw::UiTransitionView* motion,std::vector<mkw::UiQuad>& out){
        // Load the complete authored page before its first visible frame.
        // Clipping during a slide must not load and retire textures row by row.
        mkw::UiTransitionView view=motion?*motion:mkw::UiTransitionView{};
        view.active=false;view.entering=false;view.back=false;view.preload=true;view.holdFrame=0;view.selectedControl=mkw::uiSelectedMenuControl(state);
        mkw::composeMenu(state,uiRace,out,view);
    };
    std::array<std::uint32_t,mkw::UiModeCount> pauseReserves{};
    auto pauseMenuQuads=[&](const mkw::MenuState& source,std::vector<mkw::UiQuad>& paused){
        auto state=source;
        state.enter(mkw::UiPage::Pause);residentQuads(state,nullptr,paused);
        state.enter(mkw::UiPage::QuitConfirm);
        std::vector<mkw::UiQuad> confirmation;
        residentQuads(state,nullptr,confirmation);
        paused.insert(paused.end(),confirmation.begin(),confirmation.end());
    };
    std::vector<mkw::UiQuad> pauseResident;
    auto pauseTextureReserve=[&](){
        auto& reserve=pauseReserves[unsigned(menu.selection.mode)];
        if(reserve)return reserve;
        auto state=menu;
        std::vector<mkw::UiQuad> paused,confirmation;
        pauseMenuQuads(state,paused);
        if(state.freeRoam()){
            state.enter(mkw::UiPage::RoamItems);residentQuads(state,nullptr,confirmation);
            paused.insert(paused.end(),confirmation.begin(),confirmation.end());
        }
        // Plan the space without reading textures during driving. Use the
        // fitted allocation sizes and leave headroom for allocation overhead.
        reserve=std::max<std::uint32_t>(2u<<20,mkw::uiResidentTextureBytes(paused)+(128u<<10));
        return reserve;
    };
    // Set once a race's assets are resident; releaseRace (assigned with them
    // below) frees them. The menus never draw race assets.
    bool raceResident=false,raceGraphicsSuspended=false;
    std::function<void()> drawPausedBottom;
    std::function<void()> releaseRace,suspendRaceGraphics;
    std::function<bool()> restoreRaceGraphics;
    // Retail course fog object (StaticR 0x805A30C8..0x805A36CC): KMP AREA
    // type 2 selects the BFG state; DK Summit fades on the race timer.
    mkw::RetailFogState retailFog;unsigned retailFogSteps=0;int retailFogArea=-1;
    mkw::RetailBloomState retailBloom;
    auto stepRetailFog=[&](mkw::Vec3 eye,unsigned steps){
        const auto* lighting=mkw::courseLighting(Courses[courseChoice].archive);
        const auto* map=K::System::CourseMap::Instance();
        if(!lighting||!map)return;
        const auto* race=K::System::RaceManager::Instance();
        const K::EGG::Vector3f position(eye.x,eye.y,eye.z);
        retailFogArea=map->getCurrentAreaID(s16(retailFogArea),position,K::System::MapdataAreaBase::Type(2));
        const auto* area=retailFogArea>=0?map->getArea(u16(retailFogArea)):nullptr;
        for(unsigned i=0;i<steps;++i)retailFog.step(*lighting,area?area->param(0):0,Courses[courseChoice].id==K::Course::DK_Summit,race?race->timer():0);
        renderer.setRetailFog(retailFog.value);
    };
    // Set when the race faded out for a section change (the end-of-race menu):
    // the next menu page starts with the scene fader's fade in.
    bool sectionFadeIn=false;
    auto nextUnlock=[&](){
        const unsigned slot=std::min(menu.selection.license,3u);
        auto& save=licenseSaves[slot];
        menu.unlockNextRequested=false;
        if(damagedLicenses[slot]||!save.occupied)return false;
        const auto available=save.availableUnlocks();
        if(available.empty()){
            if(menu.page==mkw::UiPage::Unlock)menu.enter(mkw::UiPage::MainMenu);
            menu.unlockCondition=menu.unlockBit=~0u;return false;
        }
        auto notice=available.front();
        const auto result=mkw::activateNextLicenseUnlock(LicenseDirectory,slot,save,notice);
        menu.saveFailed=result==mkw::LicenseUnlockActivation::SaveFailed;
        menu.unlockCondition=notice.condition;menu.unlockBit=notice.completionBit;
        menu.licenseUnlocks[slot]=save.unlockFlags;
        menu.enter(mkw::UiPage::Unlock);
        return true;
    };
    auto beginMenuScene=[&](const mkw::MenuState& visual){
        if(mkw::SettingsPreview::active(visual))settingsPreview.begin(renderer,visual);
        else{
            renderer.setGraphicsDisplay(menu.graphics.wide,menu.graphics.crt);
            menuModels.begin(renderer);
        }
    };
    auto drawMenuScene=[&](const mkw::MenuState& visual,const mkw::UiTransitionView& motion){
        if(mkw::SettingsPreview::active(visual))settingsPreview.draw(renderer,visual);
        else menuModels.draw(renderer,visual,motion);
    };
    auto runMenu=[&](){
        mkw::Texture pausePicture;
        mkw::animationStride.store(1);
        notificationLed.clear();
        gyroTrick.reset();
        for(unsigned slot=0;slot<4;++slot)menu.licenseUnlocks[slot]=licenseSaves[slot].unlockFlags;
        for(unsigned slot=0;slot<4;++slot)menu.licenseSkipMainMenu[slot]=licenseSaves[slot].settings.skipMainMenu;
        if(menu.page==mkw::UiPage::MainMenu||(menu.page==mkw::UiPage::Mode&&menu.selection.skipMainMenu))nextUnlock();
        if(menu.page==mkw::UiPage::Pause){mkw::animationStride.store(1);recordPauseStage("menu-enter",true);profiler->finish();}
        renderer.setDualScreenIntro(false);
        renderer.frameSync=true;
        renderer.setDeferred(false);
        renderer.waitForGpu();
        if(menu.page==mkw::UiPage::Pause)recordPauseStage("renderer-drained");
        if(!mkw::SoundSystem::instance().available()){
            if(mkw::SoundSystem::instance().start())menuSound.resetAfterEngineRestart();
        }
        if(menu.page==mkw::UiPage::Pause){
            if(raceResident)capturePauseBackdrop(renderer,pausePicture);
            pauseMenuQuads(menu,pauseResident);
            const auto& paused=pauseResident;
            // As in RR3DS, keep the current racers and course objects if the
            // pause textures fit. The existing unload/restore path is a fallback.
            mkw::AssetLoader::instance().stop();
            bool ready=menuRenderer.prepare(paused);
            if(!ready){
                menuRenderer.release(renderer);renderer.waitForGpu();
                if(suspendRaceGraphics)suspendRaceGraphics();
                if(raceResident&&!pausePicture.ready)capturePauseBackdrop(renderer,pausePicture);
                ready=menuRenderer.prepare(paused);
            }
            recordPauseStage(raceGraphicsSuspended?"race-graphics-released":"race-graphics-kept");
            recordPauseStage(ready?"pause-menu-ready":"pause-menu-allocation-failed");
            while(!ready&&aptMainLoop()){
                if(!mkw::scanInput())continue;
                const unsigned down=hidKeysDown();
                if(down&(KEY_B|KEY_START)){
                    renderer.waitForGpu();menu.enter(mkw::UiPage::Race);return mkw::UiAction::ResumeRace;
                }
                if(down&KEY_A){menuRenderer.release(renderer);renderer.waitForGpu();ready=menuRenderer.prepare(paused);}
                renderer.begin({0,0,1000},{0,0,0},{0,1,0});
                if(pausePicture.ready)drawPauseBackdrop(renderer,pausePicture);
                else renderer.drawScreenFade(1.f,false);
                renderer.drawScreenText("Pause menu could not load",24,65,1.5f,0xffffffffu);
                renderer.drawScreenText("A: retry   B: resume",24,105,1.5f,0xffffffffu);renderer.end();
            }
            if(!ready){renderer.waitForGpu();return mkw::UiAction::Exit;}
        }
        auto& loader=mkw::AssetLoader::instance();
        if(!loader.start())report("FAIL menu asset thread; loading on demand");
        mkw::pack::open();
        auto last=svcGetSystemTick();double pending=0;
        int activeAudio=-1;
        u64 titleCueStart=0;
        mkw::MenuTransition transition;
        if(sectionFadeIn){sectionFadeIn=false;menu.age=menu.focusAge=0;transition.enterSection(menu);}
        else if(menu.page==mkw::UiPage::Pause){menu.age=menu.focusAge=0;transition.enterPage(menu);}
        else transition.enterStartup(menu);
        std::vector<mkw::UiQuad> quads,topMenuQuads,bottomMenuQuads,visualResident,incomingResident;
        std::vector<mkw::UiQuad> prefetchResident,prefetchPage;std::vector<mkw::MenuState> prefetchStates;
        ResidencyKey visualKey,incomingKey;bool visualKeyed=false,incomingKeyed=false,prefetched=false;
        // The first page appears only once resident; until then the previous
        // frame (race or black) stays on screen instead of a partial page.
        bool revealed=false,pendingRaceMiiConfirm=false;unsigned stable=0,heldFrames=0,cupPrefetchCount=0,prefetchComposed=0;
        std::unique_ptr<mkw::LoadingScope> revealLoading;
        u64 loadWaitStart=0;bool loadRecovery=false;
        bool graphicsTouch=false,graphicsDragged=false;
        int graphicsDragY=0;
        touchPosition graphicsTap{};
        std::shared_ptr<LicenseSelectionSaveJob> selectionSave;
        u64 saveStarted=0;
        auto finishSelectionSave=[&](unsigned slot,const mkw::LicenseSave& updated,bool ok){
            auto& save=licenseSaves[slot];
            if(ok){
                if(save.settings.skipIntro!=updated.settings.skipIntro)
                    ok=mkw::rememberLicenseSlot(LicenseDirectory,slot);
                save.settings=updated.settings;
                menu.licenseSkipMainMenu[slot]=save.settings.skipMainMenu;
            }else{
                // Course and drift selection also drive the next page. Keep
                // the player on the selecting page if that transition failed.
                if(transition.exiting()&&!transition.visual(menu).rulePage()){
                    menu=transition.visual(menu);
                    transition.reset();
                }
                mkw::copyLicenseOptions(menu.selection,save.settings);
            }
            menu.saveFailed=!ok;
        };
        auto leave=[&](mkw::UiAction action){
            loader.stop();renderer.waitForGpu();menuAudio.close();
            settingsPreview.reset(renderer);
            renderer.setGraphicsDisplay(menu.graphics.wide,menu.graphics.crt);
            menuModels.reset(renderer);menuIcons.reset(renderer);
            const bool resumes=action==mkw::UiAction::ResumeRace||action==mkw::UiAction::GrantRoamItem||action==mkw::UiAction::ResetRoamPosition;
            if(resumes&&!raceGraphicsSuspended&&!pauseResident.empty()&&menuRenderer.ready(pauseResident)){
                menuRenderer.prepare(pauseResident);
            }else{
                pauseResident.clear();menuRenderer.release(renderer);
            }
            renderer.setRetailLighting(raceResident?mkw::courseLighting(Courses[courseChoice].archive):nullptr,false);
            renderer.waitForGpu();return action;
        };
        auto chooseIdentity=[&](mkw::LicenseIdentity& identity,bool keepName=false,bool raceMii=false){
            renderer.waitForGpu();menuAudio.close();
            mkw::SoundSystem::instance().stop();loader.stop();
            menuModels.reset(renderer);menuIcons.reset(renderer);menuRenderer.release(renderer);renderer.waitForGpu();
            const auto result=raceMii?mkw::selectRaceMii(identity.nativeMii):keepName?mkw::selectLicenseMii(identity.nativeMii):mkw::selectLicenseIdentity(identity);
            loader.start();
            if(mkw::SoundSystem::instance().start())menuSound.resetAfterEngineRestart();
            activeAudio=-1;visualKeyed=incomingKeyed=prefetched=false;revealed=false;
            stable=heldFrames=0;loadWaitStart=0;loadRecovery=false;
            last=svcGetSystemTick();pending=0;(void)mkw::scanInput();
            return result;
        };
        while(aptMainLoop()){
            if(selectionSave&&selectionSave->done()){
                finishSelectionSave(selectionSave->slot,selectionSave->value,selectionSave->ok);
                selectionSave.reset();saveStarted=0;
            }
            if(graphicsWrite){
                const int result=graphicsWrite->result.load(std::memory_order_acquire);
                if(result){
                    if(result>0)savedGraphics=graphicsWrite->value;
                    else{
                        menu.graphics=savedGraphics;
                        if(menu.oldGraphics)mkw::restrictOldGraphics(menu.graphics);
                    }
                    menu.saveFailed=result<0;
                    graphicsWrite.reset();
                }
            }
            for(unsigned slot=0;slot<4;++slot)menu.licenseUnlocks[slot]=licenseSaves[slot].unlockFlags;
            // After the fade reaches black, free the old race before asking
            // the destination to allocate its textures and movie buffers.
            // The transition can still be holding on the outgoing pause here.
            if(raceResident&&!menu.retainsRaceAssets()&&
               (!transition.visual(menu).retainsRaceAssets()||transition.holding())){
                releaseRace();pausePicture.reset();
            }
            if(!renderer.bottomEnabled()&&!renderer.enableBottom()){report("FAIL lower menu target");return leave(mkw::UiAction::Exit);}
            menuProfile->begin(unsigned(menu.page),transition.active());
            if(!mkw::scanInput())continue;
            unsigned down=hidKeysDown();
            unsigned navigation=down|hidKeysDownRepeat();
            mkw::UiInput input{bool(navigation&(KEY_DUP|KEY_CPAD_UP)),bool(navigation&(KEY_DDOWN|KEY_CPAD_DOWN)),bool(navigation&(KEY_DLEFT|KEY_CPAD_LEFT)),bool(navigation&(KEY_DRIGHT|KEY_CPAD_RIGHT)),bool(down&KEY_A),bool(down&KEY_B),bool(down&KEY_START),bool(down&KEY_Y)};
            input.cupPageTurn=int(bool(navigation&KEY_R))-int(bool(navigation&KEY_L));
            const bool touchReady=revealed&&!transition.active()&&menuOnBottom(menu.page);
            if(touchReady&&menu.scrollingList()){
                if(down&KEY_TOUCH){
                    hidTouchRead(&graphicsTap);
                    graphicsTouch=true;graphicsDragged=false;graphicsDragY=graphicsTap.py;
                }else if(graphicsTouch&&(hidKeysHeld()&KEY_TOUCH)){
                    touchPosition position{};
                    hidTouchRead(&position);
                    const int delta=int(position.py)-graphicsDragY;
                    if(std::abs(delta)>=16&&graphicsTap.py>=30&&graphicsTap.py<203){
                        input.up=delta>0;input.down=delta<0;
                        graphicsDragged=true;graphicsDragY=position.py;
                    }
                }else if(graphicsTouch){
                    if(!graphicsDragged){
                        const auto tapped=mkw::menuTouch(menu,bottomMenuQuads,graphicsTap.px,graphicsTap.py);
                        if(tapped.accept||tapped.back)input=tapped;
                    }
                    graphicsTouch=false;
                }
            }else{
                graphicsTouch=false;
                if((down&KEY_TOUCH)&&touchReady){
                    touchPosition touch{};
                    hidTouchRead(&touch);
                    const auto tapped=mkw::menuTouch(menu,bottomMenuQuads,touch.px,touch.py);
                    if(tapped.accept||tapped.back||tapped.switchType||tapped.touchSlot>=0)input=tapped;
                }
            }
            if(!revealed){
                if(menu.page==mkw::UiPage::Error&&(input.back||input.accept))return leave(mkw::UiAction::Exit);
                // A failed SD read must not expose a partial pause page or
                // trap the player in a frozen race while retries continue.
                if(raceResident&&menu.retainsRaceAssets()&&!menu.simulates()&&(input.back||input.start)){
                    menu.enter(mkw::UiPage::Race);return leave(mkw::UiAction::ResumeRace);
                }
                input={};
            }
            if(autoplay){input=autopilot->menu(menu,revealed&&!transition.active());if(autopilot->finished())return leave(mkw::UiAction::Exit);}
            if(menu.page==mkw::UiPage::Confirm&&!menu.freeRoam()&&(down&KEY_SELECT)&&revealed){
                input.accept=true;input.autoStart=true;
            }
            const auto beforeInput=menu;
            if(selectionSave||pendingRaceMiiConfirm)input={};
            if(graphicsWrite&&(menu.page==mkw::UiPage::Settings||menu.page==mkw::UiPage::GraphicsCustom))
                input.accept=input.left=input.right=false;
            const bool acceptedInput=!transition.active()&&!selectionSave&&!pendingRaceMiiConfirm;
            auto action=transition.input(menu,input);
            if(acceptedInput&&!graphicsWrite&&menu.graphics!=beforeInput.graphics){
                graphicsWrite=std::make_shared<GraphicsSettingsWrite>();
                graphicsWrite->value=menu.oldGraphics?savedGraphics:menu.graphics;
                graphicsWrite->value.rotateMap=menu.graphics.rotateMap;
                graphicsWrite->value.detailedLoading=menu.graphics.detailedLoading;
                if(!startGraphicsWrite(graphicsWrite)){
                    graphicsWrite.reset();menu.graphics=beforeInput.graphics;menu.saveFailed=true;
                }else menu.saveFailed=false;
            }
            if(acceptedInput&&menu.selectRaceMiiRequest>=24){
                mkw::LicenseIdentity identity;mkw::MiiAppearance appearance;mkw::MiiBodySpec body;
                const unsigned outfit=unsigned(menu.selectRaceMiiRequest-24);
                const auto result=chooseIdentity(identity,true,true);
                if(result==mkw::IdentitySelection::Accepted&&mkw::decodeMiiAppearance(identity.nativeMii,appearance)&&mkw::miiBodySpec(appearance,outfit,body)){
                    selectedRaceMii=identity.nativeMii;selectedMiiVoice=mkw::miiVoiceIndex(appearance);menu.selectedMiiVoice=selectedMiiVoice;selectedMiiBody=body;
                    menu.selection.driver=unsigned(menu.selectRaceMiiRequest);menu.selection.miiWeight=body.weightClass;
                    menu.selection.miiCharacter=body.retailCharacter;menu.selection.miiSelected=true;
                    // Restore and present Character first. The system applet
                    // destroyed its models; elapsed applet/loading time is not animation time.
                    pendingRaceMiiConfirm=true;
                }else{menu.selectRaceMiiRequest=-1;menu.saveFailed=result==mkw::IdentitySelection::Failed;}
            }
            const bool chosenLicense=beforeInput.page==mkw::UiPage::License&&
                (menu.page==mkw::UiPage::MainMenu||menu.page==mkw::UiPage::Mode);
            if(acceptedInput){
                const unsigned slot=std::min(menu.selection.license,3u);
                auto& save=licenseSaves[slot];menu.licenseRecords=save.records;
                if(chosenLicense){
                    if(damagedLicenses[slot]){transition.reset();menu.enter(mkw::UiPage::License);menu.saveFailed=true;}
                    else{
                        if(!save.occupied){
                            mkw::LicenseIdentity identity;
                            const auto chosen=chooseIdentity(identity);
                            if(chosen==mkw::IdentitySelection::Accepted){
                                mkw::LicenseSave created;created.occupied=true;created.settings.license=slot;
                                created.name=identity.name;created.nativeMii=identity.nativeMii;
                                created.miiId=mkw::licenseMiiId(identity.nativeMii);
                                menu.saveFailed=!persistLicense(slot,created);
                                if(!menu.saveFailed)save=created;
                            }else menu.saveFailed=chosen==mkw::IdentitySelection::Failed;
                            if(!save.occupied){const bool failed=menu.saveFailed;transition.reset();menu=beforeInput;menu.saveFailed=failed;}

                        }else if(save.nativeMii[0]!=3){
                            // Preserve all imported progress and the license name.
                            mkw::LicenseIdentity identity;identity.name=save.name;
                            const auto chosen=chooseIdentity(identity,true);
                            menu.saveFailed=chosen==mkw::IdentitySelection::Failed;
                            if(chosen==mkw::IdentitySelection::Accepted){
                                auto updated=save;updated.nativeMii=identity.nativeMii;
                                updated.miiId=mkw::licenseMiiId(identity.nativeMii);
                                menu.saveFailed=!persistLicense(slot,updated);
                                if(!menu.saveFailed)save=updated;
                            }
                            if(save.nativeMii[0]!=3){const bool failed=menu.saveFailed;transition.reset();menu=beforeInput;menu.saveFailed=failed;}
                        }else menu.saveFailed=false;
                        if(save.occupied&&menu.page!=mkw::UiPage::License)menu.selection=save.settings;
                        menu.licenseBestTimes[slot]=save.times;menu.licenseOccupied[slot]=save.occupied;
                        menu.licenseNames[slot]=save.name;menu.licenseUnlocks[slot]=save.unlockFlags;
                        if(save.occupied&&menu.page!=mkw::UiPage::License&&!menu.saveFailed){
                         menu.saveFailed=!mkw::rememberLicenseSlot(LicenseDirectory,slot);
                        }
                    }
                }
                if(beforeInput.page==mkw::UiPage::License&&menu.page==mkw::UiPage::LicenseSettings){
                    if(damagedLicenses[slot]){transition.reset();menu=beforeInput;menu.saveFailed=true;}
                    else{menu.selection=save.settings;menu.saveFailed=false;}
                }
                if(menu.editLicenseRequest>=0){
                    const unsigned edited=unsigned(menu.editLicenseRequest);menu.editLicenseRequest=-1;
                    if(edited<licenseSaves.size()&&licenseSaves[edited].occupied){
                        mkw::LicenseIdentity identity;
                        const auto chosen=chooseIdentity(identity);
                        menu.saveFailed=chosen==mkw::IdentitySelection::Failed;
                        if(chosen==mkw::IdentitySelection::Accepted){
                            auto updated=licenseSaves[edited];
                            updated.name=identity.name;updated.nativeMii=identity.nativeMii;
                            updated.miiId=mkw::licenseMiiId(identity.nativeMii);
                            menu.saveFailed=!persistLicense(edited,updated);
                            if(!menu.saveFailed){licenseSaves[edited]=updated;menu.licenseNames[edited]=updated.name;}
                        }
                    }
                }
                if(menu.eraseLicenseRequest>=0){
                    const unsigned erased=unsigned(menu.eraseLicenseRequest);menu.eraseLicenseRequest=-1;
                    mkw::LicenseSave empty;empty.settings.license=erased;
                    // Persist the empty slot as a tombstone: never reimport the
                    // older separate time/stat files after an explicit erase.
                    if(persistLicense(erased,empty)){
                        licenseSaves[erased]=empty;menu.licenseBestTimes[erased]={};damagedLicenses[erased]=false;menu.licenseOccupied[erased]=false;menu.licenseSkipMainMenu[erased]=false;menu.licenseCups[erased]={};
                        menu.selection=empty.settings;menu.saveFailed=false;
                    }else menu.saveFailed=true;
                }else if(mkw::licenseSelectionNeedsSave(menu,save,damagedLicenses[slot])){
                    const bool vsRulesOnly=beforeInput.page==mkw::UiPage::VSRules;
                    auto settings=save.settings;
                    if(vsRulesOnly)mkw::copyLicenseVsRules(settings,menu.selection);
                    else settings=menu.selection;
                    if(!mkw::licenseOptionsChanged(settings,save.settings)){
                        save.settings=settings;
                    }else if(loader.running()&&action==mkw::UiAction::None){
                        // Publish the cached settings only after the atomic save
                        // succeeds. Render/audio continue while SD I/O is slow;
                        // navigation waits so another write cannot race it.
                        selectionSave=std::make_shared<LicenseSelectionSaveJob>();
                        selectionSave->slot=slot;selectionSave->value=save;
                        selectionSave->value.settings=settings;
                        selectionSave->label="license options";saveStarted=svcGetSystemTick();
                        loader.submit(selectionSave,mkw::AssetPriority::Urgent);
                    }else{
                        auto updated=save;updated.settings=settings;
                        finishSelectionSave(slot,updated,mkw::writeLicenseOptions(LicenseDirectory,slot,updated));
                    }
                }
            }
            if(acceptedInput&&(menu.unlockNextRequested||
                (chosenLicense&&menu.page!=mkw::UiPage::License&&!menu.saveFailed))){
                const auto previous=menu;
                nextUnlock();
                // Keep License -> MainMenu's transition when there is no
                // notification. Replacing it with MainMenu -> itself erases it.
                if(menu.page!=previous.page||(menu.page==mkw::UiPage::Unlock&&
                    (menu.unlockCondition!=previous.unlockCondition||menu.unlockBit!=previous.unlockBit))){
                    transition.reset();transition.begin(beforeInput,menu);
                }
            }
            // StartRace/RestartRace remain on the same logical page while
            // their OK animation runs. Notify audio once at accepted input,
            // rather than mistaking repeated presses during that hold for
            // additional clicks.
            if(acceptedInput&&!pendingRaceMiiConfirm){
                menuSound.input(beforeInput,menu,input,action);
                if(beforeInput.page==mkw::UiPage::Character&&menu.page!=beforeInput.page&&!input.back)
                    notificationLed.characterSelected(menu.selection.driver,menu.selection.ledMode,menu.selection.ledBrightness);
            }
            if(transition.active())loader.cancelPrefetch();
            loader.setForeground(!revealed||transition.active());
            if(action!=mkw::UiAction::None){if(action==mkw::UiAction::StartRace||action==mkw::UiAction::RestartRace)menuSound.leave();return leave(action);}
            auto now=svcGetSystemTick();pending+=std::min(double(now-last)/SYSCLOCK_ARM11,.1)*60;last=now;
            unsigned ticks=unsigned(pending);pending-=ticks;
            for(unsigned slot=0;slot<licenseSaves.size();++slot)menuModels.setIdentity(renderer,slot,slot==menu.selection.license&&menu.selection.miiSelected?selectedRaceMii:licenseSaves[slot].nativeMii);
            // While the outgoing page is visible, the logical state is the page
            // that appears next: start its loads now and gate its entrance.
            const bool releasingRace=raceResident&&!menu.retainsRaceAssets();
            if(transition.exiting()&&!releasingRace){
                const auto key=residencyKey(menu,nullptr);
                if(!incomingKeyed||!(key==incomingKey)){residentQuads(menu,nullptr,incomingResident);incomingKey=key;incomingKeyed=true;}
                if(menu.page==mkw::UiPage::License)publishLicensePortraits(incomingResident);
                menuRenderer.request(incomingResident,mkw::AssetPriority::Urgent);
                menuModels.request(menu,mkw::AssetPriority::Urgent);menuIcons.request(mkw::MenuVehicleIcons::driverFor(menu),mkw::AssetPriority::Urgent);
            }else incomingKeyed=false;
            const bool texturesReady=menuRenderer.ready(incomingResident),modelsReady=menuModels.ready(menu),iconsReady=menuIcons.ready(mkw::MenuVehicleIcons::driverFor(menu));
            const bool incomingReady=!transition.exiting()||(!releasingRace&&texturesReady&&modelsReady&&iconsReady);
            if(transition.holding()&&menuProfile->enabled()&&++heldFrames%30==0){
                snprintf(line,sizeof line,"hold page=%u frames=%u textures=%d(pending %u) models=%d icons=%d queue=%u",unsigned(menu.page),heldFrames,int(texturesReady),menuRenderer.loadsPending(),int(modelsReady),int(iconsReady),loader.pending());
                menuProfile->event(line);
            }else if(!transition.holding())heldFrames=0;
            // Page readiness is a real resource gate, not an unbounded wait.
            // Slow cards get five seconds of async loading, then one clean
            // retry without speculative caches competing for LINEAR memory.
            if(!releasingRace&&(!incomingReady||!revealed)){
                if(!loadWaitStart)loadWaitStart=now;
                if(now-loadWaitStart>u64(SYSCLOCK_ARM11)*5){
                    mkdir("sdmc:/3ds",0777);mkdir(DATA,0777);
                    std::vector<mkw::UiQuad> retry;
                    auto retryMotion=transition.view();
                    residentQuads(menu,&retryMotion,retry);
                    menuRenderer.logPending(retry,"sdmc:/3ds/rd-3ds/menu-load-errors.txt");
                    loader.stop();renderer.waitForGpu();
                    menuModels.reset(renderer);menuIcons.reset(renderer);menuRenderer.release(renderer);renderer.waitForGpu();
                    bool recovered=false;
                    if(!loadRecovery){
                        recovered=menuRenderer.prepare(retry);
                        menuModels.prepare(renderer,menu);recovered=menuIcons.prepare(renderer,menu)&&recovered;
                    }
                    loadRecovery=true;
                    if(!recovered){
                        // This failure precedes race loading; it used to show
                        // only Choose another, with no retained failure cause.
                        char reason[96];
                        const unsigned selected=std::min(menu.selectedContent(),unsigned(std::size(Courses)-1));
                        snprintf(reason,sizeof reason,"FAIL menu content=%s page=%u textures=%d models=%d icons=%d",Courses[selected].content,unsigned(menu.page),int(texturesReady),int(modelsReady),int(iconsReady));
                        report(reason);
                        transition.reset();menu.enter(mkw::UiPage::Error);
                    }
                    loader.start();revealed=false;visualKeyed=incomingKeyed=false;prefetched=false;stable=0;
                    loadWaitStart=0;last=svcGetSystemTick();pending=0;
                    continue;
                }
            }else {loadWaitStart=0;loadRecovery=false;}
            if(!revealed)ticks=0;
            menu.licenseScrollRate=1.f;
            if(revealed&&!autoplay&&mkw::uiLicenseCardPage(transition.visual(menu).page)){
                const unsigned held=hidKeysHeld();
                if(held&(KEY_L|KEY_R)){
                    menu.licenseScrollRate=12.f*(int(bool(held&KEY_R))-int(bool(held&KEY_L)));
                }else{
                    circlePosition stick{};hidCstickRead(&stick);
                    const float deflection=std::clamp((std::abs(int(stick.dx))-24)/132.f,0.f,1.f);
                    if(deflection>0)menu.licenseScrollRate=std::copysign(2.f+10.f*deflection,float(stick.dx));
                }
            }
            mkw::uiFocusMovieChapter(menu,menuRenderer.cupMovieChapter(menu));
            auto& audio=mkw::SoundSystem::instance();
            if(titleCueStart){
                if(mkw::titleMusic::tubePower(audio.titleElapsedMs())>=1.f || now-titleCueStart>=3ULL*SYSCLOCK_ARM11)titleCueStart=0;
                else ticks=0; // bounded wait if the stream fails after opening
            }
            if(!selectionSave && transition.advance(menu,ticks,incomingReady)){
                const auto cut=transition.view();
                if(cut.entering && cut.from==mkw::UiPage::Intro && cut.to==mkw::UiPage::Title && audio.hasTitleStream()){
                    audio.armTitleCue();
                    titleCueStart=now;
                }
            }
            if(transition.holding())menuProfile->hold();
            menuModels.advance(ticks);
            action=transition.takeAction();
            if(action!=mkw::UiAction::None){if(action==mkw::UiAction::StartRace||action==mkw::UiAction::RestartRace)menuSound.leave();return leave(action);}
            menuProfile->mark(MenuStage::Input);
            const auto& visual=transition.visual(menu);auto motion=transition.view();
            const bool titleIntro=motion.entering && motion.from==mkw::UiPage::Intro &&
                                  visual.page==mkw::UiPage::Title && audio.hasTitleStream();
            const int titleMs=visual.page==mkw::UiPage::Title?audio.titleElapsedMs():-1;
            const bool openingTitle=titleIntro&&(titleMs>=0||titleCueStart);
            const float tubes=openingTitle?mkw::titleMusic::tubePower(titleMs):1.f;
            const float topBlack=openingTitle?1.f-std::clamp(float(titleMs)/100.f,0.f,1.f):motion.blackAlpha;
            const float lowerBlack=openingTitle?1.f-std::clamp(float(titleMs)/300.f,0.f,1.f):motion.blackAlpha;
            motion.licenseSubframe=revealed?float(pending)*menu.licenseScrollRate:0.f;
            mkw::composeMenu(visual,uiRace,quads,motion,titleMs);
            const bool showPausePicture=pausePicture.ready&&visual.retainsRaceAssets()&&!visual.simulates();
            menuProfile->mark(MenuStage::Compose);
            const auto key=residencyKey(visual,motion.underlay);
            if(!visualKeyed||!(key==visualKey)){
                residentQuads(visual,&motion,visualResident);visualKey=key;visualKeyed=true;
                // The user moved on: queued prefetches for the old state are stale.
                loader.cancelPrefetch();prefetched=false;stable=0;
            }
            menuRenderer.request(visualResident,mkw::AssetPriority::Urgent);
            if(raceResident&&!raceGraphicsSuspended&&!pauseResident.empty()&&visual.retainsRaceAssets())
                menuRenderer.request(pauseResident,mkw::AssetPriority::Urgent);
            menuModels.request(visual,mkw::AssetPriority::Urgent);menuIcons.request(mkw::MenuVehicleIcons::driverFor(visual),mkw::AssetPriority::Urgent);
            settingsPreview.request(visual,mkw::AssetPriority::Urgent);
            // Once a page is settled, warm the pages and selections one input away.
            if(menu.page!=mkw::UiPage::Intro&&!transition.active()&&revealed&&++stable>=2){
                if(!prefetched){
                    prefetched=true;prefetchStates.clear();prefetchResident.clear();
                    cupPrefetchCount=prefetchComposed=0;
                    for(bool left:{true,false}){
                        mkw::MenuState next;
                        if(mkw::uiCupTurnNeighbour(menu,left,next)){
                            prefetchStates.push_back(next);
                            ++cupPrefetchCount;
                        }
                    }
                    const mkw::UiInput moves[]={{false,false,false,false,true},{false,false,false,false,false,true},{true},{false,true},{false,false,true},{false,false,false,true}};
                    for(const auto& move:moves){
                        auto next=menu;const auto result=next.input(move);
                        if(result!=mkw::UiAction::None||next.unavailable)continue;
                        if(next.page==menu.page&&next.cursor==menu.cursor)continue;
                        if(cupPrefetchCount&&next.page==menu.page&&next.cupPage!=menu.cupPage)continue;
                        prefetchStates.push_back(next);
                    }
                }
                // One neighbour per frame keeps composition out of any single frame.
                if(prefetchComposed<prefetchStates.size()){
                    residentQuads(prefetchStates[prefetchComposed++],nullptr,prefetchPage);
                    prefetchResident.insert(prefetchResident.end(),prefetchPage.begin(),prefetchPage.end());
                }
                if(prefetchComposed)menuRenderer.request(prefetchResident,mkw::AssetPriority::Prefetch);
                for(unsigned i=0;i<prefetchComposed;++i){
                    menuModels.request(prefetchStates[i],mkw::AssetPriority::Prefetch);
                    if(i<cupPrefetchCount)menuRenderer.prewarmCupMovie(prefetchStates[i]);
                }
                // The highlighted character's twelve machines, after a short dwell.
                if(stable>=30&&menu.page==mkw::UiPage::Character&&menu.characterDriver(menu.cursor)<24)menuIcons.request(int(menu.characterDriver(menu.cursor)),mkw::AssetPriority::Prefetch);
            }
            menuRenderer.update(renderer);menuModels.update(renderer,visual,motion);menuIcons.update(renderer,visual);
            settingsPreview.update(renderer,visual);
            if(menuProfile->enabled())loader.drainSlow([](const char* label,const char* detail,float run,float wait,void* profile){char text[256];snprintf(text,sizeof text,"slow job %.1f ms (queued %.1f ms): %s %s",run,wait,label,detail);static_cast<mkw::MenuProfile*>(profile)->event(text);},menuProfile.get());
            menuProfile->mark(MenuStage::Resident);
            if(!revealed){
                revealed=menuRenderer.ready(visualResident)&&menuModels.ready(visual)&&menuIcons.ready(mkw::MenuVehicleIcons::driverFor(visual));
                // Direct boot has no outgoing movie frame. Arm only when the
                // title is resident, immediately before MenuSound starts it.
                if(revealed&&titleIntro&&!titleCueStart){
                    audio.armTitleCue();
                    titleCueStart=svcGetSystemTick();
                }
            }
            menuProfile->mark(MenuStage::Textures);
            // The engine plays the title stream (or retail W_BGM_TITLE) and every other menu sound;
            // the THP opening keeps its own stream. The cooked title WAV remains the
            // fallback when the sound archive is missing.
            const bool engineAudio=mkw::SoundSystem::instance().available();
            menuSound.frame(visual,revealed);
            // QA: sound engine health as profiler events (in memory; written at the end).
            if(menuProfile->enabled()&&engineAudio){static unsigned soundLog=0;if(++soundLog%300==0){const auto st=mkw::SoundSystem::instance().stats();
                snprintf(line,sizeof line,"sound page=%u voices=%lu sounds=%lu dropped=%lu underruns=%lu missing=%lu failed=%lu audio_ms=%.3f peak_ms=%.3f waves=%lu linear_free=%lu",unsigned(visual.page),(unsigned long)st.voices,(unsigned long)st.sounds,(unsigned long)st.dropped,(unsigned long)st.underruns,(unsigned long)st.missing,(unsigned long)st.failed,st.audioMs,st.audioPeakMs,(unsigned long)mkw::SoundSystem::instance().residentWaveBytes(),(unsigned long)linearSpaceFree());menuProfile->event(line);}}
            const int wantedAudio=!revealed?-1:visual.page==mkw::UiPage::Intro&&menuRenderer.videosEnabled()?0:visual.page==mkw::UiPage::Title&&!engineAudio?1:-1;
            if(wantedAudio!=activeAudio){
                menuAudio.close();activeAudio=wantedAudio;
                if(activeAudio==0)menuAudio.open("movies/title.wav");
                if(activeAudio==1){menuAudio.open(mkw::UiTitleMusicPath,true,mkw::UiTitleMusicLoopSample);menuAudio.setVolume(mkw::UiTitleMusicVolume);}
                last=svcGetSystemTick();pending=0;
            }
            menuProfile->mark(MenuStage::Audio);
            menuRenderer.streamMovies(quads,motion.underlay?motion.underlay->age:visual.age,
                                      revealed);
            if(!transition.active()&&menu.page==mkw::UiPage::Intro&&menuRenderer.moviesFinished()){const auto before=menu;menu.enter(mkw::UiPage::Title);transition.begin(before,menu);continue;}
            menuProfile->mark(MenuStage::Movies);
            if(activeAudio>=0)menuAudio.update();
            menuProfile->mark(MenuStage::Audio);
            // A first page with a movie (the course choice after Next Race) is
            // ready only once a frame is uploaded; nothing is drawn before the
            // reveal, so the GPU is idle here.
            if(!revealed){
                // There is no drawing frame to release evicted resources yet.
                // Reclaim them while the GPU is idle so pending loads can use
                // the actual freed memory, not just update()'s retirement count.
                renderer.waitForGpu();menuRenderer.uploadMovies();
                if(!revealLoading)revealLoading=std::make_unique<mkw::LoadingScope>();
                renderer.begin({0,0,1000},{0,0,0},{0,1,0});
                if(showPausePicture)drawPauseBackdrop(renderer,pausePicture);
                else renderer.drawScreenFade(1,false);
                renderer.end();
                menuProfile->mark(MenuStage::Begin);menuProfile->end(renderer,0);continue;
            }
            revealLoading.reset();
            publishLicensePortraits(quads);
            beginMenuScene(visual);
            menuProfile->mark(MenuStage::Begin);
            // GPU idle: publish streamed movie frames for this frame.
            menuRenderer.uploadMovies();
            menuProfile->mark(MenuStage::Movies);
            if(showPausePicture){
                drawPauseBackdrop(renderer,pausePicture);
                if(!quads.empty()){
                    // The normal menu stripe texture already has the authored
                    // scroll. Add its light over the still race without its black.
                    const auto original=quads.front();
                    quads.front().additive=true;
                    const bool resuming=motion.active&&!motion.entering&&motion.to==mkw::UiPage::Race;
                    const float leave=std::clamp(motion.elapsed/mkw::UiPageMotionFrames,0.f,1.f);
                    quads.front().alpha*=.75f*(resuming?1.f-leave:1.f);
                    menuRenderer.draw(renderer,quads,false,0,1);
                    quads.front()=original;
                }
            }else{
                renderer.drawScreenFade(1.f,false);
                drawMenuBackdrop(renderer,menuRenderer,quads,tubes);
            }
            menuProfile->mark(MenuStage::Background);
            drawMenuScene(visual,motion);
            menuProfile->mark(MenuStage::Scene);
            const bool lowerMenu=menuOnBottom(visual.page);
            if(lowerMenu){
                mkw::layoutMenuScreens(visual,quads,topMenuQuads,bottomMenuQuads);
                mkw::slideMenuChrome(visual,motion,topMenuQuads);
                if(openingTitle){
                    // Scrolling stripes first, then the two bands, then the
                    // complete license (portrait, lettering and light sweep).
                    auto bands=motion;
                    bands.elapsed=10.f*std::clamp((titleMs-211)/422.f,0.f,1.f);
                    mkw::slideMenuChrome(visual,bands,bottomMenuQuads);
                    const float t=std::clamp((titleMs-634)/634.f,0.f,1.f);
                    const float dx=320.f*(1.f-t)*(1.f-t)*(1.f+2.f*t);
                    for(auto& q:bottomMenuQuads)if(q.menu.role==mkw::UiMenuRole::TitleCard){
                        q.x+=dx;
                        if(q.affine)for(auto& point:q.positions)point[0]+=dx;
                    }
                }else mkw::slideMenuChrome(visual,motion,bottomMenuQuads);
                menuRenderer.draw(renderer,topMenuQuads,false,0,~0u,&menuIcons);
                if(topBlack>0)renderer.drawScreenFade(topBlack,false);
                renderer.beginBottom();
                if(visual.page==mkw::UiPage::RoamItems){
                    const float opacity=mkw::roamItemGridOpacity(motion);
                    if(opacity<1.f&&drawPausedBottom)drawPausedBottom();
                    else renderer.drawScreenFade(1.f,false);
                    for(auto& quad:bottomMenuQuads)quad.alpha*=opacity;
                }else renderer.drawScreenFade(1.f,false);
                menuRenderer.draw(renderer,bottomMenuQuads,true,0,~0u,&menuIcons);
                if(!openingTitle&&motion.blackAlpha>0)renderer.drawScreenFade(motion.blackAlpha,false);
            }else{
                mkw::slideMenuChrome(visual,motion,quads);
                menuRenderer.draw(renderer,quads,false,1,~0u,&menuIcons);
            }
            if(menu.page==mkw::UiPage::Error&&resourceFailure[0]){
                renderer.drawScreenFade(1.f,false);
                renderer.drawScreenText("LOAD FAILED",16,55,1.7f,0xffcc88ffu);
                const char* cursor=resourceFailure;
                for(unsigned row=0;*cursor&&row<3;++row){
                    const auto length=std::min<size_t>(34,std::strlen(cursor));
                    char text[41];std::memcpy(text,cursor,length);text[length]=0;
                    renderer.drawScreenText(text,16,95+row*22,1.3f,0xffffffffu);cursor+=length;
                }
                renderer.drawScreenText("A/B: return to menu",16,195,1.3f,0xffffffffu);
            }
            if(lowerBlack>0)renderer.drawScreenFade(lowerBlack,false);
            if(!lowerMenu){
                renderer.beginBottom();
                if((visual.page==mkw::UiPage::Pause||visual.page==mkw::UiPage::QuitConfirm)&&drawPausedBottom)drawPausedBottom();
                else renderer.drawScreenFade(1.f,false);
                if(motion.blackAlpha>0)renderer.drawScreenFade(motion.blackAlpha,false);
            }
            if(!incomingReady&&!releasingRace)mkw::drawLoadingWheel(renderer,loadWaitStart);
            if(selectionSave)mkw::drawLoadingWheel(renderer,saveStarted);
            menuProfile->mark(MenuStage::Foreground);
            renderer.end();
            menuProfile->mark(MenuStage::Submit);menuProfile->end(renderer,unsigned(quads.size()));
            if(pendingRaceMiiConfirm){
                renderer.waitForGpu(); // actual restored picture, not just resident files
                const auto before=menu;
                menu.confirmRaceMii(selectedMiiBody.weightClass,selectedMiiBody.retailCharacter);
                transition.begin(before,menu);transition.holdConfirmation(menuModels.confirmationFrames());
                mkw::UiInput confirm{};confirm.accept=true;
                menuSound.input(before,menu,confirm,mkw::UiAction::None);
                notificationLed.characterSelected(menu.selection.driver,menu.selection.ledMode,menu.selection.ledBrightness);
                pendingRaceMiiConfirm=false;last=svcGetSystemTick();pending=0;
            }
            // QA (autoplay + menu-capture.txt): sample menu frames for review.
            static const unsigned menuCaptureEvery=[]{unsigned n=0;if(kQa)if(FILE* f=fopen("sdmc:/3ds/rd-3ds/menu-capture.txt","r")){if(fscanf(f,"%u",&n)!=1)n=0;fclose(f);}return n;}();
            static unsigned menuFrames=0;
            if(autoplay&&menuCaptureEvery&&++menuFrames%menuCaptureEvery==0){
                std::vector<uint8_t> pixels(400*240*3);char path[64];snprintf(path,sizeof path,"sdmc:/3ds/rd-3ds/menu-auto-%02u-%05u.ppm",unsigned(visual.page),menuFrames);
                if(renderer.captureTop(pixels.data()))if(FILE* f=fopen(path,"wb")){fprintf(f,"P6\n400 240\n255\n");fwrite(pixels.data(),1,pixels.size(),f);fclose(f);}
                saveRightEye(renderer,path);
                std::vector<uint8_t> lower(320*240*3);std::string lowerPath(path);lowerPath.insert(lowerPath.size()-4,"-bottom");
                if(renderer.captureBottom(lower.data()))if(FILE* f=fopen(lowerPath.c_str(),"wb")){fprintf(f,"P6\n320 240\n255\n");fwrite(lower.data(),1,lower.size(),f);fclose(f);}
            }
        }
        return leave(mkw::UiAction::Exit);
    };
    if((kQa&&exists("sdmc:/3ds/rd-3ds/menu-test.txt"))){
        struct Snapshot {const char* name;mkw::UiPage page;unsigned cursor;mkw::UiEngineClass engine=mkw::UiEngineClass::CC150;};
        const Snapshot pages[]={{"strap",mkw::UiPage::Strap,0},{"license",mkw::UiPage::License,0},{"class",mkw::UiPage::EngineClass,1},{"title",mkw::UiPage::Title,0},{"main",mkw::UiPage::MainMenu,0},{"single-player",mkw::UiPage::Mode,0},{"character",mkw::UiPage::Character,8},{"vehicle",mkw::UiPage::Vehicle,0},{"drift",mkw::UiPage::Drift,1},{"cup",mkw::UiPage::Cup,0},{"course",mkw::UiPage::Course,0},{"confirm",mkw::UiPage::Confirm,0},{"pause",mkw::UiPage::Pause,0},
            {"vs-mode",mkw::UiPage::VSMode,0},{"vs-rules",mkw::UiPage::VSRules,0},{"battle-mode",mkw::UiPage::BattleMode,0},{"battle-cup",mkw::UiPage::BattleCup,0},{"battle-stage",mkw::UiPage::BattleStage,0},{"team-confirm",mkw::UiPage::TeamConfirm,0},{"drift-help",mkw::UiPage::DriftHelp,0},{"settings",mkw::UiPage::Settings,0},{"license-settings",mkw::UiPage::LicenseSettings,0},{"erase-license",mkw::UiPage::EraseLicense,1},{"quit-confirm",mkw::UiPage::QuitConfirm,1},
            {"vehicle-karts",mkw::UiPage::Vehicle,0,mkw::UiEngineClass::CC50},{"vehicle-bikes",mkw::UiPage::Vehicle,0,mkw::UiEngineClass::CC100}};
        bool snapshotsOnly=false;
        if(FILE* f=fopen("sdmc:/3ds/rd-3ds/menu-test.txt","r")){char mode[24]{};if(fscanf(f,"%23s",mode)==1)snapshotsOnly=!strcmp(mode,"snapshots");fclose(f);}
        bool ok=renderer.enableBottom();renderer.setDualScreenIntro(false);
        unsigned captured=0,expected=std::size(pages),motionFrames=0;std::vector<uint8_t> pixels(400*240*3);mkw::UiRaceView fixture{};
        auto capture=[&](const char* name,const mkw::MenuState& visual,const mkw::UiTransitionView& motion,bool save=true,bool models=true){
            std::vector<mkw::UiQuad> quads,resident,upper,lower;mkw::composeMenu(visual,fixture,quads,motion);
            auto preload=motion;preload.active=false;preload.entering=false;preload.back=false;preload.preload=true;preload.holdFrame=0;preload.selectedControl=mkw::uiSelectedMenuControl(visual);
            mkw::composeMenu(visual,fixture,resident,preload);
            for(const auto& quad:quads)ok&=!quad.bottom;
            renderer.waitForGpu();ok&=menuRenderer.prepare(resident);ok&=menuRenderer.updateMovies(motion.underlay?motion.underlay->age:visual.age);
            menuModels.prepare(renderer,visual);ok&=menuIcons.prepare(renderer,visual);settingsPreview.prepare(renderer,visual);
            beginMenuScene(visual);renderer.drawScreenFade(1.f,false);
            drawMenuBackdrop(renderer,menuRenderer,quads);if(models)drawMenuScene(visual,motion);
            if(menuOnBottom(visual.page)){
                mkw::layoutMenuScreens(visual,quads,upper,lower);menuRenderer.draw(renderer,upper,false,0,~0u,&menuIcons);
                if(motion.blackAlpha>0)renderer.drawScreenFade(motion.blackAlpha,false);
                renderer.beginBottom();renderer.drawScreenFade(1.f,false);menuRenderer.draw(renderer,lower,true,0,~0u,&menuIcons);
            }else{
                menuRenderer.draw(renderer,quads,false,1,~0u,&menuIcons);
                if(motion.blackAlpha>0)renderer.drawScreenFade(motion.blackAlpha,false);
                renderer.beginBottom();renderer.drawScreenFade(1.f,false);
            }
            if(motion.blackAlpha>0)renderer.drawScreenFade(motion.blackAlpha,false);
            renderer.end();
            if(!save)return;
            char path[96];snprintf(path,sizeof path,"sdmc:/3ds/rd-3ds/menu-%s.ppm",name);
            if(renderer.captureTop(pixels.data())){if(FILE* f=fopen(path,"wb")){fprintf(f,"P6\n400 240\n255\n");fwrite(pixels.data(),1,pixels.size(),f);fclose(f);++captured;}else ok=false;}else ok=false;
            saveRightEye(renderer,path);
            std::string lowerPath(path);lowerPath.insert(lowerPath.size()-4,"-bottom");
            if(renderer.captureBottom(pixels.data())){if(FILE* f=fopen(lowerPath.c_str(),"wb")){fprintf(f,"P6\n320 240\n255\n");fwrite(pixels.data(),1,320*240*3,f);fclose(f);}else ok=false;}else ok=false;
        };
        for(const auto& page:pages){
            menu.selection={};menu.selection.mode=mkw::UiMode::GrandPrix;
            menu.selection.engineClass=page.engine;
            if(page.page==mkw::UiPage::Vehicle||page.page==mkw::UiPage::Drift||page.page==mkw::UiPage::Cup||page.page==mkw::UiPage::Confirm){menu.selection.driver=10;menu.selection.vehicle=page.page==mkw::UiPage::Vehicle?0:4;}
            menu.enter(page.page);menu.cursor=page.cursor;menu.advance(54);
            for(unsigned tick=0;tick<6;++tick){menu.advance(1);capture(page.name,menu,{},false);}
            capture(page.name,menu,{});
            if(page.page==mkw::UiPage::Mode){++expected;capture("single-player-flat",menu,{},true,false);}
        }
        struct MotionCase {const char* name;mkw::UiPage page;unsigned cursor;bool back;mkw::UiMode mode=mkw::UiMode::GrandPrix;};
        const MotionCase motions[]={{"forward",mkw::UiPage::Mode,0,false},{"back",mkw::UiPage::EngineClass,2,true},{"section",mkw::UiPage::MainMenu,0,false},{"modal",mkw::UiPage::Cup,0,false},
            {"cup-course",mkw::UiPage::Cup,1,false,mkw::UiMode::VS},{"course-cup",mkw::UiPage::Course,2,true,mkw::UiMode::VS}};
        for(const auto& test:motions){
            if(snapshotsOnly)break;
            menu.selection={};menu.selection.mode=test.mode;menu.selection.driver=10;menu.selection.vehicle=4;
            menu.enter(test.page);menu.cursor=test.cursor;menu.advance(54);
            for(unsigned tick=0;tick<6;++tick){menu.advance(1);capture(test.name,menu,{},false);}
            mkw::MenuTransition transition;mkw::UiInput key;key.accept=!test.back;key.back=test.back;transition.input(menu,key);
            for(unsigned frame=0;frame<120;++frame){
                char name[80];snprintf(name,sizeof name,"motion-%s-%03u",test.name,frame);++expected;++motionFrames;
                capture(name,transition.visual(menu),transition.view());
                if(!transition.active())break;
                transition.advance(menu,1);
                if(frame==119)ok=false;
            }
        }
        if(FILE* f=fopen("sdmc:/3ds/rd-3ds/menu-result.json","w")){fprintf(f,"{\"pass\":%s,\"pages\":%u,\"transition_frames\":%u,\"top_only\":false}\n",ok&&captured==expected?"true":"false",unsigned(std::size(pages)),motionFrames);fclose(f);}else ok=false;
        report(ok?"MENU SCREENSHOT PASS":"MENU SCREENSHOT FAIL");renderer.waitForGpu();settingsPreview.reset(renderer);menuModels.reset(renderer);menuIcons.reset(renderer);menuRenderer.release();mkw::shutdownLoadingScreen();renderer.shutdown();gfxExit();return ok?0:4;
    }
    mkw::WaterSurface waterSurface;
    mkw::PlatformControls platformControls;
    auto applySelection=[&](){
        mkw::renderQuality().halfLargeTextures=menu.graphics.lowTextures;
        mkw::renderQuality().lowOpponents=menu.graphics.lowOpponents;
        selectedRoster=menu.cpuRoster;battleMode=menu.selection.mode==mkw::UiMode::Battle;coinRunnersMode=battleMode&&menu.selection.coinRunners;timeTrial=menu.selection.mode==mkw::UiMode::TimeTrials;freeRoam=menu.freeRoam();activeLicense=menu.selection.license;activeRecords=licenseSaves[activeLicense].records;if(timeTrial)loadBestTimes();courseChoice=menu.selectedContent();mkw::ActiveCourse=courseChoice;mkw::pack::selectCourse(Courses[courseChoice].content);waterSurface.load(Courses[courseChoice].content);driverChoice=menu.selection.driver;vehicleChoice=menu.selection.vehicle;automaticDrift=menu.selection.automatic;selectedAutoRace=menu.autoRace;
        const unsigned platform=mkw::raceCoursePlatform(courseChoice);
        mkw::ActivePlatformFeatures=mkw::activePlatformFeatures(menu.selection.platformFeatures,platform);
        mkw::ActiveN64Effects=mkw::n64EffectsForCourse(menu.selection.n64Effects,platform);
        unsigned courseFamily=~0u,courseLayout=~0u;
        std::sscanf(Courses[courseChoice].content,"rd_dx_%u_%u",&courseFamily,&courseLayout);
        mkw::ActiveAcornHeights=!battleMode&&courseFamily==207&&courseLayout==0;
        mkw::ActiveHoverCoursePolicy=battleMode?mkw::HoverCoursePolicy::PanelsOnly:
            mkw::hoverCoursePolicy(platform,courseFamily,courseLayout);
        selectedRaceMode=timeTrial||freeRoam?2:menu.selection.mode==mkw::UiMode::GrandPrix?0:menu.selection.mode==mkw::UiMode::Battle?3:1;
        const bool vs=menu.selection.mode==mkw::UiMode::VS;
        selectedTeams=battleMode||(vs&&menu.selection.teams);selectedHumanTeam=menu.selection.humanTeam;
        const unsigned cc=vs?menu.selection.vsClass:menu.selection.mode==mkw::UiMode::GrandPrix?unsigned(menu.selection.engineClass):2;
        selected200cc=cc==3&&menu.selection.replaceMirrorWith200cc&&!battleMode;selectedMirror=cc==3&&!selected200cc;selectedEngineClass=std::min(cc,2u);
        selectedCpu=battleMode?menu.selection.battleCpu:vs?mkw::RetailCpuHard+menu.selection.vsCpu:
            selectedRaceMode==0?mkw::RetailCpuHard:1u;
        selectedCpuVehicles=battleMode?menu.selection.battleVehicles:vs?menu.selection.vsVehicles:0;
        selectedItems=battleMode?menu.selection.battleItems:vs?menu.selection.vsItems:0;
    };
    // A section transition can complete between presented frames. Submit
    // black screens before the software loader takes the lower LCD, unless a save wheel owns it.
    std::optional<mkw::LoadingScope> courseLoading;
    auto beginCourseLoading=[&](){
        renderer.begin({0,0,1000},{0,0,0},{0,1,0});
        renderer.drawScreenFade(1.f,false);
        if(!mkw::courseLoadingHasWheelHandoff()){
            renderer.beginBottom();renderer.drawScreenFade(1.f,false);
        }
        renderer.end();
        const unsigned course=menu.selectedContent();
        const unsigned platform=mkw::raceCoursePlatform(course);
        if(!menu.graphics.detailedLoading){courseLoading.emplace(platform);return;}
        const auto mode=menu.selection.mode;
        const unsigned cc=mode==mkw::UiMode::VS?menu.selection.vsClass:
            mode==mkw::UiMode::GrandPrix?unsigned(menu.selection.engineClass):2;
        const auto& entry=Courses[course];
        mkw::DetailedRaceInfo info;
        info.content=entry.content;
        info.preview=Courses[entry.base].content;
        info.arena=entry.battle;
        info.mirror=cc==3&&!menu.selection.replaceMirrorWith200cc;
        info.cup=entry.base/4;
        info.slot=entry.base%4;
        info.gameCubePrefix=menu.selection.gameCubePrefix;
        info.switchPrefixNS=menu.selection.switchPrefixNS;
        info.arcadePrefixARC=menu.selection.arcadePrefixARC;
        constexpr const char* classes[]={"50cc","100cc","150cc","Mirror"};
        const char* engine=cc==3&&!info.mirror?"200cc":classes[std::min(cc,3u)];
        const char* modeName=mode==mkw::UiMode::GrandPrix?"Grand Prix":mode==mkw::UiMode::TimeTrials?"Time Trials":
            mode==mkw::UiMode::VS?(menu.selection.teams?"Team VS":"VS"):"Free Roam";
        if(info.arena)modeName=menu.selection.coinRunners?"Coin Runners":"Balloon Battle";
        std::snprintf(info.mode,sizeof info.mode,"%s",modeName);
        if(!info.arena)std::snprintf(info.engine,sizeof info.engine,"%s",engine);
        courseLoading.emplace(platform,&info);
    };
    if(fullRace){if(runMenu()!=mkw::UiAction::StartRace){
        // System exit from the initial menu never reaches the race teardown.
        // Join workers before their stack-owned render lists are destroyed.
        mkw::jobWorker().stop();
        renderer.waitForGpu();
        menuModels.reset(renderer);menuIcons.reset(renderer);menuRenderer.release(renderer);
        mkw::SoundSystem::instance().stop();mkw::MenuMovieAudio::shutdown();
        mkw::shutdownLoadingScreen();renderer.shutdown();gfxExit();return 0;
        }
        beginCourseLoading();
        raceLoadStart=svcGetSystemTick();
        applySelection();menu.raceStarted();
    }

    bool dataReady=exists("Race/Common.szs")&&courseAvailable(courseChoice);
    if(dataReady&&(kQa&&exists("sdmc:/3ds/rd-3ds/trace-test.txt"))) {
        courseLoading.reset();
        // Invoke upstream's complete per-frame KRKG comparison, not just final position.
        freopen("trace-console.log","w",stdout);setvbuf(stdout,nullptr,_IONBF,0);
        auto* sys=K::KTestSystem::CreateInstance();
        char a0[]="-g",a1[]="lc.rkg",a2[]="-k",a3[]="lc.krkg";
        char* args[]={a0,a1,a2,a3};sys->parseOptions(4,args);
        auto start=svcGetSystemTick();sys->init();bool ok=sys->run();
        double ms=(svcGetSystemTick()-start)*1000.0/SYSCLOCK_ARM11;
        if(FILE* f=fopen("sdmc:/3ds/rd-3ds/trace-result.json","w")){fprintf(f,"{\"pass\":%s,\"elapsed_ms\":%.3f,\"hardware_verified\":false}\n",ok?"true":"false",ms);fclose(f);}
        report(ok?"TRACE PASS":"TRACE FAIL");gfxExit();return ok?0:2;
    }
    const bool effectsTest=(kQa&&exists("sdmc:/3ds/rd-3ds/effects-test.txt"));
    // QA (autoplay + lakitu-test.txt): drop the player out of bounds at this step.
    // QA: "step [request]" forces an out-of-bounds activation; the optional camera
    // request is the KartCollide one (0x408 solid-style hold, 0x418 fall rise).
    unsigned lakituRespawnStep=0,lakituRequest=0x408;if(kQa)if(FILE* f=fopen("sdmc:/3ds/rd-3ds/lakitu-test.txt","r")){if(fscanf(f,"%u %x",&lakituRespawnStep,&lakituRequest)<1)lakituRespawnStep=0;fclose(f);}
    // QA (autoplay + give-test.txt): "step item holdFrom holdTo [player]".
    // Player defaults to 0; hold its button over [holdFrom,holdTo).
    // The grant retries until the slot is free; the hold window follows the grant.
    // QA (autoplay + cpu-log.txt): per-racer AI state every N steps in runtime.log.
    unsigned cpuLogEvery=0;if(kQa)if(FILE* f=fopen("sdmc:/3ds/rd-3ds/cpu-log.txt","r")){if(fscanf(f,"%u",&cpuLogEvery)!=1)cpuLogEvery=0;fclose(f);}
    struct QaGive{unsigned step=0,item=0,from=0,to=0,granted=0,player=0;};std::vector<QaGive> qaGives;
    if(kQa)if(FILE* f=fopen("sdmc:/3ds/rd-3ds/give-test.txt","r")){
        char row[192];while(fgets(row,sizeof row,f)){QaGive g{};
            const int fields=sscanf(row,"%u %u %u %u %u",&g.step,&g.item,&g.from,&g.to,&g.player);
            if(fields>=4&&g.player<12&&g.item<21&&g.from>=g.step&&g.to>=g.from)qaGives.push_back(g);
        }fclose(f);
    }
    const bool garageTest=(kQa&&exists("sdmc:/3ds/rd-3ds/garage-test.txt"));
    const bool animationTest=(kQa&&exists("sdmc:/3ds/rd-3ds/animation-test.txt"))||garageTest;
    const unsigned fixtureFrames=garageTest?64:300,fixtureChoices=garageTest?72:12;
    bool animationPass=true;unsigned checkedDrivers=0,checkedClips=0,checkedFrames=0,rollingChoices=0;
    bool fixtureRolling=false;
    const bool replay=dataReady&&(kQa&&exists("sdmc:/3ds/rd-3ds/replay-test.txt"));
    if(replay){size_t size;replayData=K::Abstract::File::LoadHost("lc.rkg",size);}
    report("Citro3D hardware-r2 ready (queue callback fence, whole-triangle effects, UV4)");
    K::Host::SceneCreatorDynamic creator;
    K::EGG::SceneManager scenes(&creator);
    menuAwardScenes=&scenes;
    mkw::RaceGrid raceGrid;
    mkw::AdaptiveRaceShadow adaptiveShadow;
    mkw::AutoCinema cinema;
    mkw::AutoSpectator spectator;
    mkw::RacerVisuals opponents;
    auto shadowRoutes=std::make_unique<mkw::ShadowRoutes>();
    unsigned itemCooldown=0;
    bool routeEligible=false;
    double routeLastFrame=0;
    mkw::ItemShoulderInput itemShoulders;
    mkw::AutoRaceAdvance autoAdvance;
    auto raceShadowMode=[&](){return fullRace?adaptiveShadow.mode():(menu.selection.dynamicShadows==3?0u:menu.selection.dynamicShadows);};
    auto eventShadowFallback=[&](){return fullRace&&adaptiveShadow.eventOnly();};
    float boostFov=0,maxFov=0;unsigned trickCount=0;bool wasTricking=false,wasBoosting=false;uint16_t lastMushroomUses=0;
    mkw::WorldTrickInput worldTrickInput;
    mkw::TrickPresentation trickModel; // the local driver model's trick gate (sparkle + SE_VCL_JUMP_ACTION)
    // Course preview before every race. While it plays Kinoko keeps simulating
    // but holds its intro stage; its own 172 frames then lead into the countdown.
    mkw::RaceIntro intro;mkw::IntroClearancePath introClearance;mkw::IntroMotionPath introMotion;unsigned introTick=0,introCaptured=~0u;
    // Race camera director (src/race_camera.cpp): start pan, out-of-bounds
    // holds and wipe, respawn re-seat, goal and KMP TV cameras. It reads the
    // simulation after each step and never writes it.
    auto cameraCourse=std::make_unique<mkw::RaceCameraCourse>();
    auto cameraDirector=std::make_unique<mkw::RaceCameraDirector>();
    // Heap-held like the director: main's frame already fills most of the
    // main-thread stack that runMenu and its callees share.
    mkw::RaceChaseCamera chaseCamera;auto startPanStorage=std::make_unique<mkw::StartPanParam>();auto& startPan=*startPanStorage;
    mkw::RaceCameraInput cameraInput;
    auto& raceEvents=mkw::RaceEvents::instance();
    raceEvents.subscribe([](const mkw::RaceEventInfo& e,void* context){if(e.event==mkw::RaceEvent::PreviewEnd)static_cast<mkw::RaceSound*>(context)->previewEnded();},&raceSound);
    if(menuProfile->enabled())raceSound.setTrace([](const char* text,void* context){static_cast<mkw::MenuProfile*>(context)->event(text);},menuProfile.get());
    mkw::RaceFlowUi flowUi;
    // Retail post-race flow (src/race_results.cpp): FINISH, HUD exit, result
    // boards and the end-of-race menu, over the still-running race. A VS set
    // runs four races (RaceMenu::IsFinalRace) and scores them all.
    auto resultsStorage=std::make_unique<mkw::RaceResultsFlow>();auto& results=*resultsStorage;mkw::RaceFlowInput resultsInput;bool resultsReported=false,autoResultsManual=false;
    mkw::AwardResults awardResults;
    bool awardPending=false;
    bool raceSavePending=false;
    auto saveRacePreference=[&](auto field,bool value){
        auto& save=licenseSaves[activeLicense];
        if(!save.occupied||damagedLicenses[activeLicense])return true;
        const bool previous=save.settings.*field;
        if(previous==value)return true;
        save.settings.*field=value;
        const bool ok=mkw::writeLicenseOptions(LicenseDirectory,activeLicense,save);
        if(!ok)save.settings.*field=previous;
        menu.saveFailed=!ok;
        return ok;
    };
    auto flushRaceSave=[&](mkw::LoadingWheel wheel=mkw::LoadingWheel::Normal){
        if(!raceSavePending)return;
        menu.saveFailed=!persistLicense(activeLicense,licenseSaves[activeLicense],wheel);
        if(!menu.saveFailed)raceSavePending=false;
    };

    mkw::GpTelemetry gpTelemetry;
    auto raceCount=[&](){
        if(menu.selection.mode==mkw::UiMode::VS)return menu.selection.vsRaces;
        if(menu.selection.mode==mkw::UiMode::GrandPrix)return mkw::raceCupSize(menu.selection.course/4);
        return 4u;
    };
    struct VsSet {unsigned race=0,driver=~0u;std::array<uint8_t,12> finishPositions{};std::array<uint16_t,12> points{},roundStartPoints{};std::array<mkw::GpRacePerformance,4> performance{};std::array<bool,4> performanceCaptured{};std::array<unsigned,4> performanceCourses{};bool next=false;};
    auto vsSetStorage=std::make_unique<VsSet>();auto& vsSet=*vsSetStorage;bool nextRaceQueued=false;
    mkw::BattleSession battleSession;battleSession.reset(menu.selection.battleWins);bool sessionCoin=coinRunnersMode;
    auto startVsRace=[&](bool restart){
        if(battleMode){
            if(restart){battleSession.restartRound();vsSet.next=false;nextRaceQueued=false;return;}
            if(vsSet.next&&vsSet.driver==driverChoice&&sessionCoin==coinRunnersMode)battleSession.nextRound();
            else{battleSession.reset(menu.selection.battleWins);sessionCoin=coinRunnersMode;vsSet.driver=driverChoice;}
            vsSet.race=battleSession.round();vsSet.next=false;return;
        }
        if(restart){vsSet.points=vsSet.roundStartPoints;vsSet.next=false;nextRaceQueued=false;return;}
        if(vsSet.next&&vsSet.race<raceCount()&&vsSet.driver==driverChoice){++vsSet.race;selectedStartPositions=vsSet.finishPositions;}
        else{vsSet=VsSet{};vsSet.race=1;vsSet.driver=driverChoice;selectedStartPositions.fill(0);}
        vsSet.next=false;vsSet.roundStartPoints=vsSet.points;
    };
    vsSet.race=1;vsSet.driver=driverChoice; // the first race was chosen above
    struct FlowState {unsigned stage=0;bool preview=false,fall=false,respawn=false,finished=false;} flow;
    auto driverAnimationStorage=std::make_unique<mkw::DriverAnimation>();
    auto& driverAnimation=*driverAnimationStorage;
    mkw::VehicleAnimation vehicleAnimation;
    using RaceStage=K::System::RaceManager::Stage;
    const auto drivingStage=[](RaceStage stage){
        return stage==RaceStage::Countdown||stage==RaceStage::Race;
    };
    const auto firstPersonEnabled=[&]{
        return !cinema.shot&&mkw::racePlatformFeature(mkw::PlatformFeature::FirstPerson)&&platformControls.firstPerson;
    };
    const auto cockpitRequested=[&](RaceStage stage){
        return drivingStage(stage)&&firstPersonEnabled();
    };
    const auto sideRampTrick=[](const K::Kart::KartObject& kart){
        using S=K::Kart::eStatus;
        if(kart.status().onBit(S::ZipperTrick)&&kart.move()->halfPipe()->sideTrick())return true;
        if(!kart.status().onBit(S::InATrick)||!kart.jump()->isBoostRampEnabled())return false;
        const auto direction=kart.jump()->direction();
        return direction==K::System::Trick::Left||direction==K::System::Trick::Right;
    };
    bool cockpitLookUp=false;
    mkw::rd_glider::StandardGliders standardGliders;
    auto fillCameraInput=[&](mkw::RaceCameraInput& in){
        auto* kart=K::Kart::KartObjectManager::Instance()->object(spectator.viewed);auto* race=K::System::RaceManager::Instance();
        const auto& params=kart->param()->camera();const auto& status=kart->status();
        in.chaseEye=chaseCamera.eye();in.chasePivot=chaseCamera.pivot();
        circlePosition right{};hidCstickRead(&right);
        const u32 stickKeys=hidKeysHeld();
        const bool cockpitStick=cockpitRequested(race->stage())||cameraDirector->cockpitPoseNeeded();
        in.inCannon=status.onBit(K::Kart::eStatus::InCannon);
        const auto& wing=standardGliders.flight(spectator.viewed);
        const bool digitalFallback=cockpitStick||in.inCannon||wing.visible();
        const auto cStickAxis=[stickKeys,digitalFallback](int analog,u32 positive,u32 negative){
            if(!digitalFallback||std::abs(analog)>12)return float(analog)/156.f;
            return float(bool(stickKeys&positive))-float(bool(stickKeys&negative));
        };
        in.orbitX=cStickAxis(right.dx,KEY_CSTICK_RIGHT,KEY_CSTICK_LEFT);
        in.orbitY=cStickAxis(right.dy,KEY_CSTICK_UP,KEY_CSTICK_DOWN);
        in.mirror=selectedMirror;
        if(autoplay||qaMode||replay)in.orbitX=in.orbitY=0;
        in.moving=std::fabs(kart->speed())>1.f;
        in.collideEye=[](void*,float radius,mkw::Vec3 eye,mkw::Vec3 previous,mkw::Vec3& push,bool& wall){
            K::EGG::Vector3f offset;
            const bool hit=K::Field::CollisionDirector::Instance()->checkCameraSphere(radius,
                K::EGG::Vector3f(eye.x,eye.y,eye.z),K::EGG::Vector3f(previous.x,previous.y,previous.z),offset,wall);
            push=vec(offset);return hit;
        };
        if(const auto* camera=K::Render::KartCamera::Instance()){
            in.lookBack=camera->lookingBack();in.rearEye=vec(camera->rearPosition());in.rearPivot=vec(camera->rearTarget());
        }
        in.kartPos=vec(kart->pos());in.kartForward=vec(kart->move()->smoothedForward());
        if(spectator.viewed){
            // Native rear state belongs to player zero. Reverse the watched chase bearing.
            in.lookBack=(stickKeys&KEY_X)&&status.offBit(K::Kart::eStatus::BeforeRespawn,K::Kart::eStatus::InRespawn);
            in.rearPivot=in.chasePivot;
            in.rearEye=in.chasePivot*2.f-in.chaseEye;in.rearEye.y=in.chaseEye.y;
        }
        in.firstPersonInterrupted=platformControls.cockpitInterrupted(status.onBit(K::Kart::eStatus::InAction))||sideRampTrick(*kart);
        in.firstPerson=cockpitRequested(race->stage())&&!in.firstPersonInterrupted;
        in.firstPersonLookUp=cockpitLookUp;
        if(in.firstPerson||cameraDirector->cockpitPoseNeeded()){
            const auto seat=spectator.viewed?opponents.viewerSeat(spectator.viewed):
                mkw::Vec3{0,selectedVehicle().seatY,selectedVehicle().seatZ};
            const auto& body=spectator.viewed?opponents.vehicleAnimation(spectator.viewed-1)->body():vehicleAnimation.body();
            const auto& driverBank=spectator.viewed?*opponents.driverAnimation(spectator.viewed-1):driverAnimation;
            const float unpress=1.f/std::clamp(kart->move()->kartScale()->pressScale().y,.30f,1.f);
            const auto seatPoint=[&](mkw::Vec3 anchor){
                const auto point=Mtx_MultiplyFVec4(&body,FVec4_New(
                    anchor.x,(anchor.y+seat.y)*unpress,anchor.z+seat.z,1));
                return mkw::Vec3{point.x,point.y,point.z};
            };
            mkw::Vec3 head,controls;
            driverBank.cockpitAnchors(head,controls);
            head.y+=9.f;
            head.z=std::clamp(controls.z-105.f,head.z-30.f,head.z-12.f);
            mkw::Vec3 lean;
            if(status.offBit(K::Kart::eStatus::InATrick,K::Kart::eStatus::ZipperTrick))
                driverBank.cockpitLean(lean);
            in.firstPersonUp=vec(kart->move()->smoothedUp());
            in.firstPersonForward={body.r[0].z,body.r[1].z,body.r[2].z};
            if(kart->isBike()&&status.onBit(K::Kart::eStatus::Wheelie)){
                const float lift=mkw::dot(mkw::normalized(in.firstPersonForward),in.firstPersonUp);
                const float clearance=std::clamp((lift-.025f)/.20f,0.f,1.f);
                head+=mkw::Vec3{0,16.f,20.f}*clearance;
            }
            in.firstPersonEye=seatPoint(head+lean);
        }
        const auto loopFrame=raceGrid.loopCameraFrame(spectator.viewed);
        in.loopForward=loopFrame.forward;in.loopUp=loopFrame.up;in.loopWeight=loopFrame.weight;
        in.cameraDistY=kart->cameraDistY();in.targetPosY=params.targetPosY;in.cameraFov=params.fov;in.boostFov=boostFov;
        in.bullet=status.onBit(K::Kart::eStatus::Bullet);
        in.gliderWeight=0.f;
        if(!in.lookBack&&wing.visible()){
            const float t=std::clamp(2.1f*std::max(wing.width,wing.height),0.f,1.f);
            in.gliderWeight=t*t*(3.f-2.f*t);
            const auto up=mkw::normalized(vec(kart->move()->smoothedUp()),{0,1,0});
            const auto forward=mkw::normalized(in.kartForward,{0,0,1});
            const float scale=std::clamp(kart->scale().y,.7f,1.5f);
            // Frame the wing and landing approach before applying manual orbit.
            const float retreat=(kart->isBike()?800.f:860.f)+standardGliders.aftBracket(spectator.viewed)*.85f;
            in.gliderView={
                in.kartPos+(up*(kart->isBike()?350.f:370.f)-forward*retreat)*scale,
                in.kartPos+(up*94.f+forward*85.f)*scale,
                37.f+7.f*(1.f-std::min(1.f,wing.height)),up};
        }
        in.cameraPosY=params.posY;in.cameraDistance=params.dist;
        in.stage=unsigned(race->stage());in.previewActive=intro.active();
        in.beforeRespawn=status.onBit(K::Kart::eStatus::BeforeRespawn);in.inRespawn=status.onBit(K::Kart::eStatus::InRespawn);
        in.respawnTimer=kart->collide()->respawnTimer();in.battleWipeSerial=kart->move()->battleWipeSerial();
        in.finished=raceGrid.finished();in.oobRequest=kart->collide()->oobCameraRequest();
        in.findArea=[](void*,int current,mkw::Vec3 p){return int(K::System::CourseMap::Instance()->getCurrentAreaID(int16_t(current),K::EGG::Vector3f(p.x,p.y,p.z),K::System::MapdataAreaBase::Type(0)));};
        return loopFrame;
    };
    auto startCamera=[&](){
        if(!fullRace)return;
        auto* resources=K::System::ResourceManager::Instance();
        size_t size=0;const void* kmp=resources->getFile("course.kmp",&size,K::System::ArchiveId::Course);
        cameraDirector->setCourse(cameraCourse->load(kmp,size)?cameraCourse.get():nullptr);
        // RaceCameraMgr::ctor (PAL 0x805A8468): race_camera.bcp, else start_camera.bcp.
        const void* bcp=resources->getFile("race_camera.bcp",&size,K::System::ArchiveId::Core);
        if(!bcp||!startPan.load(bcp,size)){bcp=resources->getFile("start_camera.bcp",&size,K::System::ArchiveId::Core);if(!bcp||!startPan.load(bcp,size))startPan.defaults();}
        auto* kart=K::Kart::KartObjectManager::Instance()->object(0);
        K::EGG::Vector3f startPos,startAngles;K::System::RaceManager::Instance()->findKartStartPoint(startPos,startAngles,0);
        spectator={};chaseCamera.init(*kart);boostFov=0;fillCameraInput(cameraInput);
        cameraDirector->reset(startPan,vec(startPos),vec(startAngles),cameraInput);
        flow={};flow.preview=intro.active();
        results.reset();resultsInput={};resultsReported=false;flowUi.unloadResults();
        {const auto* move=K::Kart::KartObjectManager::Instance()->object(0)->move();
         gpTelemetry.reset(K::System::RaceConfig::Instance()->raceScenario().players[0].driftIsAuto,
            move->miniTurboSerial(),move->offroadFrameSerial(),move->objectDamageSerial());}
        if(selectedRaceMode==0&&vsSet.race>=1&&vsSet.race<=4)vsSet.performanceCaptured[vsSet.race-1]=false;
        LOGF("race camera: start pan %u points, goal camera %d, camera areas %u",startPan.count,cameraCourse->goalCamera,unsigned(cameraCourse->areaCamera.size()));
    };
    // GPVSLeaderboardUpdate::FillRows (USA 0x8085A1C8): rows in finishing
    // order with the VS points before this race and the points it adds.
    auto fillResults=[&](){
        const auto& scenario=K::System::RaceConfig::Instance()->raceScenario();
        const unsigned n=std::min(raceGrid.count(),12u);
        std::array<unsigned,12> order{};for(unsigned i=0;i<n;++i)order[i]=i;
        std::stable_sort(order.begin(),order.begin()+n,[&](unsigned a,unsigned b){return battleMode?battleRank(a)<battleRank(b):raceGrid.rank(a)<raceGrid.rank(b);});
        if(battleMode){
            std::array<uint16_t,12> scores{};std::array<mkw::RaceTeam,12> teams;
            teams.fill(mkw::RaceTeam::None);
            for(unsigned i=0;i<n;++i){scores[i]=uint16_t(battleScore(i));teams[i]=mkw::RaceTeam(scenario.players[i].team);}
            battleSession.seal(scores,teams,n);
        }
        std::array<mkw::RaceResultEntry,12> rows{};
        int length=kQa?snprintf(line,sizeof line,"results race %u/%u:",vsSet.race,raceCount()):0;
        for(unsigned p=0;p<n;++p){
            const unsigned i=order[p];auto& r=rows[p];
            if(!battleMode)vsSet.finishPositions[i]=uint8_t(p+1);
            r.racer=uint8_t(i);r.character=uint8_t(scenario.players[i].character);r.human=i==0;
            r.team=scenario.teams?mkw::RaceTeam(scenario.players[i].team):mkw::RaceTeam::None;
            r.previous=battleMode?uint16_t(battleSession.previousScore(i)):vsSet.points[i];r.gain=battleMode?uint16_t(battleSession.roundScore(i)):timeTrial?0:uint16_t(mkw::RaceResultsFlow::points(n,p+1));
            if(!battleMode)vsSet.points[i]=uint16_t(std::min(99999u,unsigned(r.previous)+r.gain));
            if(kQa&&length>0&&size_t(length)<sizeof line)length+=snprintf(line+length,sizeof line-size_t(length)," %u:%u+%u",i,unsigned(r.previous),unsigned(r.gain));
        }
        report(line);
        // Time Trials: Next returns to the course choice; no set to finish.
        results.fill(rows.data(),n,battleMode?battleSession.complete():(!timeTrial&&vsSet.race>=raceCount()));
        if(battleMode)results.setBattle(battleSession.wins(mkw::RaceTeam::Red),battleSession.wins(mkw::RaceTeam::Blue),battleSession.target());
    };
    auto introInfo=[&](){return mkw::RaceIntroInfo{courseChoice,selected200cc?4u:selectedMirror?3u:selectedEngineClass,menu.selection.course/4,vsSet.race?vsSet.race-1:0,raceCount(),selectedRaceMode==3&&menu.selection.coinRunners?4:selectedRaceMode,menu.selection.teams,menu.selection.gameCubePrefix,menu.selection.switchPrefixNS,menu.selection.arcadePrefixARC};};
    std::vector<std::unique_ptr<mkw::Model>> track,sky;
    float courseFarPlane=400000.f;
    unsigned raceWarmupFrames=0;
    auto startIntro=[&](){
        intro.stop();introClearance.clear();introMotion.clear();
        if(!fullRace)return;
        size_t size=0;const void* kmp=K::System::ResourceManager::Instance()->getFile("course.kmp",&size,K::System::ArchiveId::Course);
        if(intro.load(kmp,size)){
            mkw::IntroMeshClearance visibleScenery;
            if(Courses[courseChoice].id==K::Course::Dry_Dry_Ruins){
                for(const auto& model:track)for(const auto& sub:model->submeshes){
                    if(!mkw::playerShadow::receives(sub.flags))continue;
                    for(unsigned i=sub.first;i+2<sub.first+sub.count;i+=3)
                        visibleScenery.add(model->vertices[model->indices[i]].position,
                            model->vertices[model->indices[i+1]].position,model->vertices[model->indices[i+2]].position);
                }
                visibleScenery.build();
            }
            auto query=[](void* context,float radius,mkw::Vec3 center,mkw::Vec3& out){
                out={};bool hit=false;
                if(auto* collision=K::Field::CollisionDirector::Instance()){
                    K::EGG::Vector3f push;bool wall=false;
                    hit=collision->checkCameraSphere(radius,{center.x,center.y,center.z},{center.x,center.y,center.z},push,wall);
                    if(hit)out=vec(push);
                }
                mkw::Vec3 visiblePush;
                if(static_cast<mkw::IntroMeshClearance*>(context)->correction(radius,center,visiblePush)){
                    hit=true;if(mkw::dot(visiblePush,visiblePush)>mkw::dot(out,out))out=visiblePush;
                }
                return hit;
            };
            size_t plannedSize=0;const void* planned=K::System::ResourceManager::Instance()->getFile("course_intro.bin",&plannedSize,K::System::ArchiveId::Course);
            const auto nativeFrames=intro.previewFrames();
            mkw::IntroClearancePath placement;
            const bool cachedPlacement=std::strcmp(Courses[courseChoice].content,"rd_dx_181_0")!=0&&placement.load(planned,plannedSize);
            introClearance.build(nativeFrames,query,&visibleScenery,nullptr,8192.f,cachedPlacement?&placement:nullptr);
            LOGF("intro clearance cached-placement=%u frames=%u unresolved=%u",cachedPlacement,introClearance.frames(),introClearance.residual());
            introMotion.build(nativeFrames,introClearance,query,&visibleScenery);
            LOGF("intro speed-limited frames=%u",introMotion.changed());
            intro.start();
        }
        LOGF("course preview %s: %u frames",intro.active()?"playing":"absent",intro.frames());
        introTick=0;introCaptured=~0u;
        if(intro.active()&&!flowUi.loadIntro(introInfo()))LOGF("course preview labels failed to load");
        K::System::RaceManager::Instance()->setIntroHeld(intro.active());
        startCamera();
    };
    auto endIntro=[&](){intro.stop();introClearance.clear();introMotion.clear();renderer.waitForGpu();flowUi.unloadIntro();K::System::RaceManager::Instance()->setIntroHeld(false);};
    // Race audio (docs/AUDIO_SOURCE.md "Race"): after the race's graphics, so its
    // residency fits the LINEAR they left.
    auto prepareRaceSound=[&](){
        if(!fullRace)return true;
        const auto& scenario=K::System::RaceConfig::Instance()->raceScenario();
        mkw::RaceSound::Setup setup;setup.course=unsigned(Courses[courseChoice].id);setup.musicCourse=Courses[courseChoice].musicSlot;setup.customMusic=*Courses[courseChoice].musicNormal;setup.lapCount=K::System::RaceManager::Instance()->lapCount();setup.engineClass=scenario.engineClass;setup.mirror=scenario.mirror;
        setup.graphicsReserve=pauseTextureReserve();
        setup.coinBattle=coinRunnersMode;setup.mode=unsigned(scenario.gameMode);setup.preview=intro.active();
        setup.racers=std::min<unsigned>(scenario.playerCount,12);
        for(unsigned i=0;i<setup.racers;++i){const auto& p=scenario.players[i];setup.racer[i]={uint8_t(p.character),uint8_t(p.vehicle),p.type==K::System::RaceConfig::Player::Type::Local};}
        if(driverChoice>=24)setup.racer[0].miiVoice=selectedMiiVoice;
        std::destroy_at(&actors);std::construct_at(&actors);mkw::resetRaceAudioObjects();raceSound.begin(setup,true);
        mkw::snd::setPowerThemeMode(scenario.itemMode,battleMode);
        mkw::snd::meltdownMix.store(!battleMode&&scenario.itemMode==mkw::MeltdownItemMode,std::memory_order_relaxed);
        return raceSound.prepareScene();
    };
    auto raceItems=std::make_unique<mkw::RaceItems>();
    std::array<mkw::CpuFeather,mkw::RaceItems::MaxRacers> cpuFeathers{};
    mkw::RaceHud raceHud;
    // The lower LCD during races (docs/BOTTOM_SCREEN.md); menus keep it black.
    mkw::RaceBottomScreen bottomScreen;
    static mkw::BottomView bottomView;
    drawPausedBottom=[&](){
        // Keep the last race snapshot frozen. No physics/roulette ticks move
        // while the upper LCD owns the pause menu.
        if(bottomScreen.active())bottomScreen.draw(renderer,bottomView);
        else renderer.drawScreenFade(1.f,false);
    };
    mkw::Lakitu lakitu;
    mkw::DriverEffectAnchor driverEffectAnchor;
    mkw::DriverController driverController;
    mkw::DriverPose driverPose;
    std::unique_ptr<mkw::LumaVisual> playerLuma;
    mkw::CameraShake cameraShake;uint32_t shakeActionStarts=~0u;mkw::LightningFlash lightningFlash;
    auto driftEffectsStorage=std::make_unique<mkw::DriftEffects>();
    auto& driftEffects=*driftEffectsStorage;
    mkw::Texture sparkTexture[3];
    auto raceEffectsStorage=std::make_unique<mkw::RaceEffects>();
    auto& raceEffects=*raceEffectsStorage;
    auto effectTextures=std::make_unique<std::vector<mkw::Texture>>();
    struct EffectIds{int flame,flameBurst,wheelie,itemBox,trick,speedLines,chip[6],shellTail[3],shellBreak[2],bombBlast,blueBlast,bananaBreak,blueBlastSmoke,propellerBubble;} fx{};
    // Every racer's KartEffect power-up emitters (docs/POWERUPS_SOURCE.md); player 0 is local.
    mkw::KartFxSlots kartFxSlots;
    // Heap, like the other presentation state above: the slipstream timers grew it and
    // main's frame shares the 64 KiB main-thread stack.
    auto kartFxStorage=std::make_unique<std::array<mkw::KartItemEffects,mkw::KartFxSlots::MaxRacers>>();
    auto& kartFx=*kartFxStorage;
    std::array<K::Kart::KartMove::SoundCues,mkw::KartFxSlots::MaxRacers> kartContacts{};
    std::array<mkw::DriverCollisionLook,12> driverCollisionLooks{};
    // EffectManager's kart effect LOD (docs/VFX_RESEARCH.md): the ranking, and each racer's
    // clip on the presented camera, taken after a step for the next one (race start: visible,
    // distance FLT_MAX).
    struct KartFxLod{mkw::KartEffectLod lod;std::array<mkw::EffectClip,mkw::KartFxSlots::MaxRacers> clip{};bool ready=false;};
    auto kartFxLodStorage=std::make_unique<KartFxLod>();
    auto& kartFxLod=*kartFxLodStorage;
    mkw::KartSmokeState playerSmoke;
    std::array<mkw::KartSurfaceEffects,12> surfaceEffects;
    auto remoteSmokeStorage=std::make_unique<mkw::RemoteKartSmoke>();
    auto& remoteSmoke=*remoteSmokeStorage;
    mkw::KartLandingEffects landingEffects;
    mkw::KartBrakeEffects brakeEffects;
    mkw::KartWheelSpinEffects wheelSpinEffects;
    mkw::OpponentDrivingEffects opponentDrivingEffects;
    mkw::BikeDriftEffects bikeDriftEffects;
    mkw::BikeScrapeEffects bikeScrapeEffects;
    auto creatureEffectsStorage=std::make_unique<mkw::CreatureEffects>();
    auto& creatureEffects=*creatureEffectsStorage;
    mkw::BlooperScreenEffects blooperScreenEffects;
    std::array<bool,12> lavaBeforeRespawn{};
    std::array<mkw::Feedback14WaterEdge,12> feedbackWaterEdges{};
    std::array<bool,12> feedbackWater{},feedbackNativeWater{},feedbackWaterEntry{};
    std::array<float,12> feedbackWaterHeight{};
    std::vector<float> feedbackPochaHeights;
    mkw::WaterPropellers waterPropellers;
    auto setupGliders=[&](const mkw::Model* playerModel,const mkw::Model* playerChassis){
        if(!standardGliders.ready())return true;
        const auto& local=selectedVehicle();
        if(!standardGliders.setLivery(0,driverChoice,local.character,selectedMiiBody.clothingRGBA,
                                      local.vehicle,local.seatY,local.seatZ,
                                      &driverAnimation,playerModel,playerChassis))return false;
        for(unsigned i=1;i<raceGrid.count()&&i<12;++i){
            const unsigned index=raceGrid.garageChoice(i);
            const auto& choice=mkw::raceGarageChoice(index);
            const unsigned driver=std::min(index/mkw::VehiclesPerDriver,24u);
            if(!standardGliders.setLivery(i,driver,choice.character,0,choice.vehicle,choice.seatY,choice.seatZ,
                                          opponents.driverAnimation(i-1),opponents.driverLodModel(i-1),
                                          opponents.chassisModel(i-1)))
                return false;
        }
        return true;
    };

    mkw::WaterPropellerMount playerPropellerMount;
    auto resetKartFx=[&](){waterPropellers.reset();standardGliders.reset();lavaBeforeRespawn={};feedbackWaterEdges={};feedbackWater={};feedbackNativeWater={};feedbackWaterEntry={};feedbackWaterHeight={};for(unsigned i=0;i<kartFx.size();++i)kartFx[i].reset(i,i==0);kartFxLod=KartFxLod{};playerSmoke={};for(auto& surface:surfaceEffects)surface.reset();remoteSmoke.reset();opponentDrivingEffects.reset();bikeDriftEffects.reset();bikeScrapeEffects.reset();landingEffects.reset();brakeEffects.reset();creatureEffects.reset();blooperScreenEffects.reset();driverEffectAnchor.reset();};
    resetKartFx();
    bool raceVfxReady=false;
    auto loadRaceVfx=[&](){
        if(raceVfxReady)return true;
        const char* sparks[]={"textures/drift_sparkTex2.t3x","textures/drift_flash2.t3x","textures/drift_rk_smoke2.t3x"};
        for(unsigned i=0;i<3;++i)if(!sparkTexture[i].ready&&!sparkTexture[i].load(sparks[i])){report("FAIL required drift texture");return false;}
        if(!driftEffects.load(replay?"textures/drift-effects-bike.bin":"textures/drift-effects.bin")){report("FAIL required drift definitions");return false;}
        char effectBank[64];snprintf(effectBank,sizeof effectBank,"textures/%s-effects%s.bin",Courses[courseChoice].content,battleMode?(coinRunnersMode?"-coin":"-balloon"):"");
        if(!raceEffects.ready&&!raceEffects.load(effectBank)){char failure[96];snprintf(failure,sizeof failure,"FAIL race-effects.bin: %s errno=%d",raceEffects.loadError(),raceEffects.loadErrno());report(failure);return false;}
        if(!mkw::courseEffectRootsPresent(raceEffects,1000+Courses[courseChoice].assetIndex)){report("FAIL required course effect roots");return false;}
        effectTextures->resize(raceEffects.textures.size());
        for(unsigned i=0;i<raceEffects.textures.size();++i){
            auto& texture=(*effectTextures)[i];
            if(texture.ready)continue;
            const char* name=raceEffects.textures[i].name;
            char path[64];snprintf(path,sizeof path,"textures/%s.t3x",name);
            bool vram=false;
            for(const char* slip:{"fx_rk_wave0","fx_rk_wave5_5","fx_rk_wave2"})vram|=!std::strcmp(name,slip);
            if(!(vram?texture.loadVram(path):texture.load(path))){char failure[96];snprintf(failure,sizeof failure,"FAIL effect texture %s",path);report(failure);return false;}
        }
        fx=EffectIds{
        raceEffects.find("rk_miniTurbo"),raceEffects.find("rk_miniTurbo1T"),raceEffects.find("rk_wheelie"),raceEffects.find("rk_itemBox"),
        raceEffects.find("rk_jumpSeikou"),raceEffects.find("rk_koukasen"),
        {raceEffects.find("rk_driftSpark1L_Chip00"),raceEffects.find("rk_driftSpark1R_Chip00"),raceEffects.find("rk_driftSpark2L_Chip00"),
         raceEffects.find("rk_driftSpark2R_Chip00"),raceEffects.find("rk_driftSpark1LB_Chip00"),raceEffects.find("rk_driftSpark1RB_Chip00")},
        {raceEffects.find("rk_kouraTailG"),raceEffects.find("rk_kouraTailR"),raceEffects.find("rk_kouraTailB")},
        {raceEffects.find("rk_kouraBrkG"),raceEffects.find("rk_kouraBrkR")},raceEffects.find("rk_bombHei"),raceEffects.find("rk_haneKoura"),raceEffects.find("rk_bananaSmk"),raceEffects.find("rk_bombBlue")};
        for(int spec:{fx.flame,fx.flameBurst,fx.wheelie,fx.itemBox,fx.trick,fx.speedLines,
                      fx.chip[0],fx.chip[1],fx.chip[2],fx.chip[3],fx.chip[4],fx.chip[5],
                      fx.shellTail[0],fx.shellTail[1],fx.shellTail[2],fx.shellBreak[0],fx.shellBreak[1],
                      fx.bombBlast,fx.blueBlast,fx.bananaBreak,fx.blueBlastSmoke})
            if(spec<0){report("FAIL required kart/item effect root");return false;}
        if(battleMode&&!coinRunnersMode&&(raceEffects.find("rk_baloonR")<0||raceEffects.find("rk_baloonB")<0)){report("FAIL original balloon burst roots");return false;}
        if(coinRunnersMode)for(const char* root:mkw::CoinPresentation::Roots)if(raceEffects.find(root)<0){report("FAIL original coin roots");return false;}
        if(!bikeDriftEffects.bind(raceEffects)){report("FAIL local bike chassis sparks");return false;}
        if(!bikeScrapeEffects.bind(raceEffects)){report("FAIL bike body scrape");return false;}
        fx.propellerBubble=raceEffects.find("rk_awa");
        if(!kartFxSlots.bind(raceEffects)){report("FAIL required power-up effect roots");return false;}
        if(!opponentDrivingEffects.bind(raceEffects)){report("FAIL required opponent driving effect roots");return false;}
        if(!remoteSmoke.bind(raceEffects)){report("FAIL required remote smoke roots");return false;}
        if(!brakeEffects.bind(raceEffects)){report("FAIL required bike brake smoke root");return false;}
        if(!landingEffects.bind(raceEffects)){report("FAIL required landing smoke roots");return false;}
        if(!creatureEffects.bind(raceEffects)){report("FAIL required creature effect roots");return false;}
        if(!blooperScreenEffects.bind(raceEffects)){report("FAIL required ink effect roots");return false;}
        raceVfxReady=true;
        return true;
    };
    auto unloadRaceVfx=[&](){
        raceEffects.unload();driftEffects.reset();driftEffects.ready=false;
        for(auto& t:sparkTexture)t.reset();for(auto& t:*effectTextures)t.reset();
        raceVfxReady=false;
    };
    std::array<int,16> tailActor;tailActor.fill(-1);
    std::unique_ptr<mkw::Model> vehicle,driver,vehicleShadow;
    std::unique_ptr<mkw::NativeMiiHead> playerMiiHead;
    std::array<std::unique_ptr<mkw::Model>,4> wheels;
    std::array<std::unique_ptr<mkw::Model>,9> accessories;
    std::unique_ptr<mkw::DriverAnimation> bodyAnimation;
    std::array<std::unique_ptr<mkw::DriverAnimation>,9> accessoryAnimations;
    struct PartClock {int clip=-1;unsigned start=0;};
    PartClock bodyClock;std::array<PartClock,9> accessoryClocks;
    auto partClip=[](mkw::DriverAnimation* bank,const K::Kart::KartObject& kart,bool handle){
        if(!bank)return -1;
        bool airborne=kart.status().offBit(K::Kart::eStatus::TouchingGround),tricking=kart.status().onBit(K::Kart::eStatus::InATrick);
        const char* name=handle&&bank->find("handle_drive")>=0?"handle_drive":tricking&&bank->find("sjump")>=0?"sjump":tricking&&bank->find("jump2")>=0?"jump2":airborne&&bank->find("jump")>=0?"jump":kart.status().onBit(K::Kart::eStatus::Boost)&&bank->find("dash")>=0?"dash":"shake";
        return bank->find(name);
    };
    auto prepareGarageFixture=[&](){
        if(!garageTest)return;
        auto* pad=K::System::KPadDirector::Instance()->hostController();
        pad->setInputsRawStick(0,7,7,K::System::Trick::None);
        for(unsigned i=0;i<412;++i)scenes.calc();
        vehicleAnimation.reset();vehicleAnimation.step(*K::Kart::KartObjectManager::Instance()->object(0));
        fixtureRolling=false;
    };
    auto loadDriver=[&](){
        mkw::Model::setLightingCourse(mkw::courseLighting(Courses[courseChoice].archive));
        bodyClock={};accessoryClocks={};
        driverEffectAnchor.reset();driverAnimation.reset();bodyAnimation.reset();vehicle.reset();driver.reset();playerMiiHead.reset();playerLuma.reset();vehicleShadow.reset();for(auto& w:wheels)w.reset();for(auto& a:accessoryAnimations)a.reset();for(auto& a:accessories)a.reset();
        if(!replay&&driverChoice>=24){
            playerMiiHead=std::make_unique<mkw::NativeMiiHead>();
            if(!playerMiiHead->load(selectedRaceMii)){report("FAIL selected Mii head");return false;}
        }
        const char* prefix=replay?"replay_":selectedVehicle().prefix;
        auto teamSuffix=[&](const char* name){return replay||!std::strcmp(name,"driver")||!std::strcmp(name,"shadow")?"":mkw::teamVehicleSuffix(selectedVehicle().vehicle,selectedTeams?selectedHumanTeam:mkw::RaceTeam::None);};
        auto part=[&](const char* name){auto model=std::make_unique<mkw::Model>();char path[128];snprintf(path,sizeof path,"models/%s%s%s.gmdl",prefix,teamSuffix(name),name);if(!model->load(path,true))model.reset();return model;};
        vehicle=part("body");driver=part("driver");if(!replay)vehicleShadow=part("shadow");
        static const char* wheelNames[]={"tire_fl","tire_fr","tire_rl","tire_rr"};
        bool bike=replay||selectedVehicle().bike;
        for(unsigned i=0;i<(bike?2u:4u);++i)wheels[i]=part(wheelNames[i]);
        playerPropellerMount=vehicle&&!replay?
            mkw::WaterPropellerMount::forVehicle(selectedVehicle().vehicle,vehicle->minimum.z):
            mkw::WaterPropellerMount{};
        auto animation=[&](const char* name,mkw::Model& model){auto bank=std::make_unique<mkw::DriverAnimation>();char path[128];snprintf(path,sizeof path,"models/%s%s%s.dskm",prefix,teamSuffix(name),name);if(!bank->load(path,model))bank.reset();else bank->prepareLitSkinning(model);return bank;};
        if(!replay){const auto& entry=selectedVehicle();
            if(vehicle&&entry.bodyAnimation)bodyAnimation=animation("body",*vehicle);
            for(unsigned i=0;i<accessories.size();++i)if(entry.extrasMask&(1u<<i)){
                accessories[i]=part(mkw::GarageExtraNames[i]);
                if(accessories[i]&&(entry.extraAnimationMask&(1u<<i)))accessoryAnimations[i]=animation(mkw::GarageExtraNames[i],*accessories[i]);
            }
        }
        driftEffects.load(bike?"textures/drift-effects-bike.bin":"textures/drift-effects.bin");
        vehicleAnimation.reset();vehicleAnimation.step(*K::Kart::KartObjectManager::Instance()->object(0));
        char path[128];snprintf(path,sizeof path,"models/%sdriver.dskm",prefix);
        bool ok=driver&&driverAnimation.load(path,*driver);
        if(ok&&mkw::racePlatformFeature(mkw::PlatformFeature::FirstPerson)){
            driverAnimation.prepareCockpit(*driver,selectedVehicle().character==unsigned(K::Character::King_Boo));
        }
        driverAnimation.fullRate=true;driverController.reset();driverAnimation.resetLook();driverPose={};
        if(driver)driverAnimation.prepareLitSkinning(*driver);else driverAnimation.skinNormals(false);
        for(const char* name:mkw::DriverController::names){
            const int clip=driverAnimation.find(mkw::driverVehicleClipName(name,bike));
            if(clip>=0)driverController.setDuration(name,driverAnimation.duration(clip));
        }
        driverController.setBlink(driverAnimation.faceDuration(driverAnimation.face("wink")),selectedVehicle().character+1);
        LOGF("driver_loaded %s clips=%u animation=%d linear_free=%lu",prefix,driverAnimation.count(),ok,(unsigned long)linearSpaceFree());
        bool complete=ok&&vehicle&&(replay||vehicleShadow);
        if(!replay&&selectedVehicle().character==23){
            playerLuma=std::make_unique<mkw::LumaVisual>();
            complete=playerLuma->load()&&complete;
        }
        for(unsigned i=0;i<(bike?2u:4u);++i)complete&=bool(wheels[i]);
        if(!replay){const auto& entry=selectedVehicle();
            complete&=!entry.bodyAnimation||bool(bodyAnimation);
            for(unsigned i=0;i<accessories.size();++i){
                if(entry.extrasMask&(1u<<i))complete&=bool(accessories[i])&&vehicleAnimation.accessorySupported(mkw::GarageExtraNames[i]);
                if(entry.extraAnimationMask&(1u<<i))complete&=bool(accessoryAnimations[i]);
            }
        }
        if(complete&&playerMiiHead){
            const auto rgba=selectedMiiBody.clothingRGBA;
            const auto clothing=(rgba>>24)|((rgba>>8)&0xff00)|((rgba<<8)&0xff0000)|((rgba&255)<<24);
            char name[128];std::snprintf(name,sizeof name,"%sdriver",prefix);
            for(const auto& role:mkw::MiiRaceMaterials)if(!std::strcmp(role.model,name)){
                auto sub=std::find_if(driver->submeshes.begin(),driver->submeshes.end(),[&](const auto& s){return s.first==role.first&&s.count==role.count;});
                if(sub==driver->submeshes.end()){report("FAIL Mii material region");return false;}
                sub->constant=role.skin?playerMiiHead->skinConstant():clothing;
            }
        }
        if(complete&&!replay){
            driver->dynamicLightTextures=true;vehicle->dynamicLightTextures=true;
            for(auto& model:accessories)if(model)model->dynamicLightTextures=true;
            for(auto& model:wheels)if(model)model->dynamicLightTextures=true;
        }
        if(!complete)report("FAIL selected vehicle asset or animation load");
        return complete;
    };
    auto miiHeadTransform=[&](const C3D_Mtx& seated,C3D_Mtx& world){
        C3D_Mtx joint,local,attached;
        if(!playerMiiHead||!driverAnimation.headTransform(joint))return false;
        Mtx_Identity(&local);Mtx_Translate(&local,selectedMiiBody.headX,selectedMiiBody.headY,0,true);
        Mtx_RotateZ(&local,3.141592741f,true);Mtx_RotateY(&local,-1.570796371f,true);
        Mtx_Scale(&local,selectedMiiBody.headScale,selectedMiiBody.headScale,selectedMiiBody.headScale);
        Mtx_Multiply(&attached,&joint,&local);Mtx_Multiply(&world,&seated,&attached);return true;
    };
    mkw::CourseObjects courseObjects;
    mkw::SceneShadows sceneShadows;
    std::vector<mkw::SceneShadowLight> sceneShadowLights;
    unsigned sceneShadowSlots=0;
    bool sceneDaylight=false,sceneLampSheltered=false;
    unsigned sceneLampProbeTick=~0u;
    mkw::Vec3 sceneLampProbePosition{};
    courseObjects.setAllocationReserve(pauseTextureReserve());
    bool trackLoadFailed=false;
    int trackCourse=-1; // Course whose scenery is completely resident, or -1.
    auto resetRaceSystems=[&](bool reload){
        cinema.reset();
        if(!fullRace)return;
        shadowRoutes->begin(LicenseDirectory,Courses[courseChoice].content,
            !mkw::autoRefillMode(selectedItems)&&
            !battleMode&&!freeRoam&&!qaMode&&!replay&&
            (menu.selection.dynamicShadows==1||menu.selection.dynamicShadows==2));
        itemCooldown=0;routeEligible=false;routeLastFrame=0;
        platformControls={};
        platformControls.firstPerson=!qaMode&&!replay&&licenseSaves[activeLicense].settings.firstPersonCamera;
        raceHud.speedometer=!qaMode&&!replay&&licenseSaves[activeLicense].settings.speedometer;
        battleTicks=0;raceHud.resetBattleView();
        if(battleMode){
            size_t ruleSize=0;
            const void* ruleData=K::System::ResourceManager::Instance()->getFile("minigame.kmg",&ruleSize,K::System::ArchiveId::Core);
            mkw::BattleRules rules;
            if(!rules.load(ruleData,ruleSize,unsigned(Courses[courseChoice].id),raceGrid.count(),coinRunnersMode?mkw::BattleMode::Coin:mkw::BattleMode::Balloon)){
                trackLoadFailed=true;report("FAIL original battle rules load");
            }else{
                const auto& scenario=K::System::RaceConfig::Instance()->raceScenario();
                std::array<mkw::RaceTeam,12> teams;teams.fill(mkw::RaceTeam::None);
                if(scenario.teams)for(unsigned i=0;i<raceGrid.count();++i)teams[i]=mkw::RaceTeam(scenario.players[i].team);
                balloonBattle.configure(rules,teams);
                if(coinRunnersMode&&!coinBattle.reset(rules,raceGrid.count(),teams,unsigned(Courses[courseChoice].id))){
                    trackLoadFailed=true;report("FAIL original coin battle resources");
                }
            }
        }
        balloonBattle.reset(raceGrid.count());
        K::Kart::BattleEvents::SetHook([](void*,const K::Kart::BattleEvents::Event& event){
            auto* race=K::System::RaceManager::Instance();
            if(!battleMode||!race||!race->isStageReached(K::System::RaceManager::Stage::Race)||
                race->isStageReached(K::System::RaceManager::Stage::FinishGlobal))return false;
            const unsigned victim=unsigned(event.victim),attacker=unsigned(event.attacker);
            if(coinRunnersMode)return event.kind==K::Kart::BattleEvents::Kind::Steal?
                coinBattle.steal(attacker,victim):coinBattle.hit(victim,event.kind==K::Kart::BattleEvents::Kind::Fall);
            const bool changed=event.kind==K::Kart::BattleEvents::Kind::Steal?
                balloonBattle.stealBalloon(attacker,victim):balloonBattle.loseBalloon(victim,attacker);
            if(changed){
                if(event.kind==K::Kart::BattleEvents::Kind::Steal)balloonRuntime.steal(attacker,victim);
                else balloonRuntime.lose(victim,event.kind!=K::Kart::BattleEvents::Kind::Fall);
            }
            if(changed&&!balloonBattle.balloons(victim))
                K::Kart::KartObjectManager::Instance()->object(victim)->move()->loseAllBalloons();
            return changed;
        },nullptr);
        K::Kart::KartMove::SetBattleRefillHook([](void*,size_t racer){
            auto* race=K::System::RaceManager::Instance();
            if(battleMode&&!coinRunnersMode&&race&&race->isStageReached(K::System::RaceManager::Stage::Race)&&
                !race->isStageReached(K::System::RaceManager::Stage::FinishGlobal))
                if(balloonBattle.replenish(unsigned(racer)))balloonRuntime.replenish(unsigned(racer));
        },nullptr);
        sceneShadows={};
        if(!raceGrid.reset()){trackLoadFailed=true;report("FAIL course CPU route: race suspended; choose another map");}
        // Free Roam restarts need a fresh stream. Keep race/ghost seeds unchanged.
        const auto entropy=freeRoam?(svcGetSystemTick()^(osGetTime()*0x9e3779b97f4a7c15ull)):0;
        const auto itemSeed=freeRoam?std::uint32_t(entropy^(entropy>>32)):0x4d4b5749u;
        cpuFeathers={};
        raceItems->resetFromCourse(raceGrid.count(),itemSeed,freeRoam?mkw::AllSwitchItems:menu.selection.vsItemMask);raceItems->setSpeedModifier(selected200cc?1.5f:1.f);
        if(battleMode&&!raceGrid.ai().setBattleSources(*raceItems,coinRunnersMode?&coinBattle:nullptr)){
            trackLoadFailed=true;report("FAIL original battle search graph");
        }
        if(!raceItems->oddsReady()){trackLoadFailed=true;report("FAIL original item odds load");}
        if(battleMode&&!coinRunnersMode){
            const auto& scenario=K::System::RaceConfig::Instance()->raceScenario();
            std::array<mkw::RaceTeam,12> teams;teams.fill(mkw::RaceTeam::None);
            for(unsigned i=0;i<raceGrid.count();++i)teams[i]=mkw::RaceTeam(scenario.players[i].team);
            if(!balloonRuntime.reset(raceGrid.count(),teams)){trackLoadFailed=true;report("FAIL original balloon models");}
        }
        if(timeTrial){raceItems->reset({},raceGrid.count());raceItems->setSpeedModifier(1.f);raceItems->give(0,mkw::ItemKind::TripleMushroom);}
        if(reload){if(!opponents.load()){trackLoadFailed=true;report("FAIL opponent graphics load");}}
        else opponents.resetAnimation();
        LOGF("race_grid count=%u opponents=%u route=%d item_boxes=%u",raceGrid.count(),opponents.count(),raceGrid.routeReady(),unsigned(raceItems->boxes().size()));
    };
    // The race bottom screen (docs/BOTTOM_SCREEN.md). Bloom's VRAM targets come
    // first, so the course's first bloom request (below) still finds its room.
    auto loadBottomScreen=[&](){
        // Keep course Bloom, but do not load or request course depth-of-field.
        // Requested visual policy: clear racers/road with authored light glow.
        renderer.configureDof(nullptr);
        if(!effectsTest&&menu.graphics.bloom&&retailBloom.mayEnable()&&!renderer.reserveBloom()){report("FAIL required bloom targets");return false;}
        // Shadow captures and batching storage belong to this race, even
        // while the adaptive policy draws the original volume. An impact
        // can then restore dynamic rendering without entering the GPU allocator.
        if(!effectsTest&&!renderer.configurePlayerShadow(raceShadowMode()!=0||eventShadowFallback(),adaptiveShadow.extendedOnly())){
            adaptiveShadow.unavailable();
            report("WARN player shadow target unavailable; native volume retained");
        }
        if(!renderer.configureStadiumScreen(!effectsTest&&mkw::stadium::courseEnabled(unsigned(Courses[courseChoice].id),Courses[courseChoice].content))){report("FAIL stadium screen targets");return false;}
        if(!bottomScreen.load(renderer,courseChoice)){report("FAIL required bottom screen");return false;}
        if(freeRoam)bottomScreen.configureView(true,true,false,menu.graphics.rotateMap);
        else bottomScreen.configureView(menu.selection.minimapWholeView(),menu.selection.minimapTouchEnabled(),menu.selection.minimapMode==3,menu.graphics.rotateMap);
        if(driverChoice>=24&&!bottomScreen.setMiiPortrait(renderer,selectedRaceMii)){report("FAIL Mii map portrait");return false;}
        const bool localShadows=(raceShadowMode()==2||eventShadowFallback())&&renderer.playerShadowReady()&&
            (courseObjects.hasShadowLights()||std::any_of(std::begin(mkw::sceneShadowData::EffectBindings),std::end(mkw::sceneShadowData::EffectBindings),[&](const auto& source){return !std::strcmp(source.content,Courses[courseChoice].content);})||fullRace);
        if(!renderer.configureSceneShadow(localShadows))report("WARN local shadow targets unavailable");
        sceneShadowSlots=0;while(renderer.sceneShadowReady(sceneShadowSlots))++sceneShadowSlots;
        if(kQa){bottomScreen.describe(line,sizeof line);report(line);}
        return true;
    };
    // Reduced quality: the course's textures move to VRAM once bloom and the
    // bottom screen have theirs, which frees their LINEAR (render_quality.hpp).
    auto moveCourseTexturesToVram=[&](){
        if(!mkw::renderQuality().vramCourseTextures)return;
        renderer.waitForGpu();
        const auto reserve=mkw::RenderQuality::vramReserve;unsigned moved=0;
        if(new3ds){
            // RR prioritizes the sky, then track textures by surface
            // area per allocated VRAM byte. Retain RD's race/UI reserve.
            for(auto& model:sky)for(auto& t:model->textures)if(t)moved+=renderer.moveToVram(*t,reserve);
            struct Entry {mkw::Texture* texture;float area;};
            std::vector<Entry> order;
            auto add=[&](mkw::Texture* texture,float area){
                auto found=std::find_if(order.begin(),order.end(),[&](const auto& entry){return entry.texture==texture;});
                if(found==order.end())order.push_back({texture,area});
                else found->area+=area;
            };
            for(const auto& model:track){
                for(const auto& material:model->submeshes){
                    float area=0;
                    for(unsigned at=material.first;at+2<material.first+material.count;at+=3){
                        const auto a=model->vertices[model->indices[at]].position;
                        const auto b=model->vertices[model->indices[at+1]].position;
                        const auto c=model->vertices[model->indices[at+2]].position;
                        area+=mkw::length(mkw::cross(b-a,c-a));
                    }
                    for(int slot:{material.texture,material.secondary})
                        if(slot>=0&&unsigned(slot)<model->textures.size()&&model->textures[slot])
                            add(model->textures[slot].get(),area);
                }
                for(auto& texture:model->textures)if(texture)add(texture.get(),0);
            }
            for(auto& entry:order){
                const auto& texture=*entry.texture;
                const unsigned scale=texture.usesUnitOne()&&texture.gpu.fmt==GPU_ETC1?2:1;
                entry.area/=float(std::max<std::size_t>(1,scale*texture.bytes()));
            }
            std::stable_sort(order.begin(),order.end(),[](auto a,auto b){return a.area>b.area;});
            for(const auto& entry:order)moved+=renderer.moveToVram(*entry.texture,reserve);
        }else{
            for(auto* parts:{&track,&sky})for(auto& model:*parts)for(auto& t:model->textures)
                if(t)moved+=renderer.moveToVram(*t,reserve);
        }
        moved+=courseObjects.moveTexturesToVram(renderer,reserve);
        LOGF("course textures in VRAM moved=%u linear_free=%lu vram_free=%lu",moved,(unsigned long)linearSpaceFree(),(unsigned long)vramSpaceFree());
    };
    // Course meshes and their spatial indices are loaded for a race and kept
    // across pause. Only race teardown/course changes release this scenery.
    std::vector<mkw::Bounds> courseScreenBounds;
    std::vector<std::size_t> courseOpaquePrefix;
    bool lateCourseSky=false;
    auto loadSceneryMeshes=[&](){
        mkw::Model::setLightingCourse(mkw::courseLighting(Courses[courseChoice].archive));
        bool failed=false;
        track.clear();sky.clear();courseScreenBounds.clear();courseOpaquePrefix.clear();
        lateCourseSky=false;
        auto loadList=[&](const char* list,auto& parts,bool required){
            if(!*list)return;
            FILE* f=fopen(list,"r");
            if(!f){failed=true;report("FAIL course model list");return;}
            unsigned listed=0;
            char name[64];while(fscanf(f,"%63s",name)==1){
                ++listed;
                if(strchr(name,'/')||strstr(name,"..")){failed=true;report("FAIL invalid course model name");break;}
                auto model=std::make_unique<mkw::Model>();char path[128];snprintf(path,sizeof path,"models/%s.gmdl",name);
                if(model->load(path)){
                    if(required)model->enableCourseCacheOrder(path);
                    parts.push_back(std::move(model));
                }else {failed=true;report(path);report("FAIL course part load");}
            }
            if(ferror(f)){failed=true;report("FAIL course model list read");}
            fclose(f);
            // A valid source vrcorn can contain shapes/nodes/textures but no draw
            // commands (Detroit). Its empty cooked sky list is not a missing
            // race course; the required main scenery must still be nonempty.
            if(required&&!listed&&!failed){failed=true;report("FAIL empty course model list");}
        };
        loadList(Courses[courseChoice].models,track,true);
        loadList(Courses[courseChoice].sky,sky,false);
        const auto& entry=Courses[courseChoice];
        const bool castle=!std::strcmp(entry.content,"rd_dx_102_0");
        // World geometry shipped in a sky BRRES (including Rainbow Road)
        // needs its source depth state. Ordinary backdrop layers do not.
        const bool skyWritesDepth=std::any_of(sky.begin(),sky.end(),[](const auto& model){
            return std::any_of(model->submeshes.begin(),model->submeshes.end(),[](const auto& material){
                return (material.flags&((1u<<31)|(1u<<24)))==((1u<<31)|(1u<<24));
            });
        });
        lateCourseSky=castle||(!skyWritesDepth&&entry.id!=K::Course::Rainbow_Road&&!sky.empty());
        for(const auto& model:track){
            std::size_t stable=SIZE_MAX;
            for(std::size_t i=0;i<model->submeshes.size();++i){
                const auto& m=model->submeshes[i];
                const bool native=m.flags&(1u<<31);
                constexpr unsigned depth=(1u<<23)|(1u<<24);
                if(native&&(m.flags&depth)!=depth&&
                   mkw::rr1191ShadowOrder::selected(entry.content,model->indexCount,m.first,m.count,m.flags,m.lighting,false,false)){
                    stable=i;break;
                }
            }
            courseOpaquePrefix.push_back(stable);
        }
        const auto* content=Courses[courseChoice].content;
        if(!std::strcmp(content,"rd_dx_56_1"))
            for(auto& model:sky)model->enableStaticCulling(true);
        if(!std::strcmp(content,"rd_dx_26_1")){
            // DX8.1 Choco Mountain puts the upper road in vrcorn, after
            // the dome. Add the opaque road to the existing receiver path.
            for(auto& model:sky){
                if(model->vertexCount!=993||model->indexCount!=1656||model->submeshes.size()!=2)continue;
                const auto& road=model->submeshes[1];
                if(road.first!=180||road.count!=1476||!mkw::playerShadow::receives(road.flags))continue;
                model->firstShadowReceiver=1;
                model->enableStaticCulling(true);
            }
        }
        // Custom vrcorn spheres can exceed the retail-sized camera range.
        // Cover their authored bounds from every point on the track.
        float courseRadius=0,skyRadius=0;
        auto radius=[](const mkw::Model& model){
            const auto a=model.minimum,b=model.maximum;
            return mkw::length(mkw::Vec3{std::max(std::abs(a.x),std::abs(b.x)),
                std::max(std::abs(a.y),std::abs(b.y)),std::max(std::abs(a.z),std::abs(b.z))});
        };
        for(const auto& model:track)courseRadius=std::max(courseRadius,radius(*model));
        for(const auto& model:sky)skyRadius=std::max(skyRadius,radius(*model));
        courseFarPlane=std::max(400000.f,courseRadius+skyRadius+1000.f);
        // map_model.brres is the minimap projection, not race scenery. Several
        // courses contain a full-size untextured map mesh that otherwise draws
        // a white sheet over the actual road.
        for(auto& model:track){
            model->denseCourseCulling=std::strcmp(content,"rd_dx_124_0")==0;
            if(mkw::visualFeedback::removeProjectedGlow(Courses[courseChoice].content))
                for(auto& sub:model->submeshes)if(sub.menuReflection==11){
                    sub.reflectionAdd|=mkw::visualFeedback::NoProjectedGlow;
                    mkw::shipFeedback::applyWater(Courses[courseChoice].content,sub);
                }
            if(mkw::stadium::bindNeoCoursePanel(*model,Courses[courseChoice].content))
                for(const auto& sub:model->submeshes)if(sub.texture==model->stadiumTexture)
                    for(unsigned k=sub.first;k+5<sub.first+sub.count;k+=6){
                        const auto first=model->vertices[model->indices[k]].position;
                        mkw::Bounds bounds{first,first};
                        for(unsigned n=0;n<6;++n)bounds.include(model->vertices[model->indices[k+n]].position);
                        courseScreenBounds.push_back(bounds);
                    }
            model->enableStaticCulling(true);
            if(int(Courses[courseChoice].id)==12)model->enableCastleRegions();
            model->weldExactCourseVertices();
        }
        return !failed&&!track.empty();
    };
    mkw::Vec3 playerShadowLight{};
    auto loadTrack=[&](){
        courseObjects.reset();
        trackLoadFailed=!loadSceneryMeshes();stage("course meshes");
        playerShadowLight=mkw::playerShadow::direction(mkw::courseLighting(Courses[courseChoice].archive));
        // Custom maps reuse native slots and may replace a sun with water or
        // decoration. Bind only the reviewed, visible disk of this resource.
        if(const auto* source=mkw::courseShadowLight::find(Courses[courseChoice].content)){
            if(source->kind==1){
                const auto* map=K::System::CourseMap::Instance();
                const auto* object=source->object>=0&&map&&unsigned(source->object)<map->getGeoObjCount()
                    ?map->getGeoObj(unsigned(source->object)):nullptr;
                if(source->object<0||(object&&map->objectActive(object,0)))
                    playerShadowLight=source->center-source->position;
            }else if(source->kind==3){
                // Source-pinned Mushroom Bridge arch bake fixes the horizontal
                // heading of this imported course's unused world-light default.
                playerShadowLight=source->position;
            }else if(source->kind==2){
                // Preserve the accepted original Moonview calibration only
                // on its exact content, never on maps sharing its slot.
                playerShadowLight=source->position;
                playerShadowLight.y=-std::hypot(playerShadowLight.x,playerShadowLight.z)/mkw::playerShadow::MaxLengthPerHeight;
            }
        }
        playerShadowLight=mkw::playerShadow::limitedDirection(playerShadowLight);
        if(Courses[courseChoice].id==K::Course::Coconut_Mall){
            if(!courseObjects.loadCoconut()){trackLoadFailed=true;report("FAIL Coconut object assets");}
            LOGF("Coconut palms=%u; escalators use live collision transforms",courseObjects.palmCount());
        }
        if(!courseObjects.loadCourse(unsigned(Courses[courseChoice].id))){trackLoadFailed=true;report("FAIL course object models");}
        sceneShadows={};sceneShadowLights.clear();sceneShadowSlots=0;
        sceneDaylight=std::any_of(std::begin(mkw::sceneShadowData::DaylightCourses),std::end(mkw::sceneShadowData::DaylightCourses),
            [&](const char* content){return !std::strcmp(content,Courses[courseChoice].content);});
        sceneLampProbeTick=~0u;sceneLampSheltered=false;
        stage("course objects");
        if(const auto* lighting=mkw::courseLighting(Courses[courseChoice].archive)){retailFog.reset(*lighting);retailFogArea=-1;}
        renderer.setRetailLighting(mkw::courseLighting(Courses[courseChoice].archive),false);
        if(!renderer.retailLightingReady(mkw::courseLighting(Courses[courseChoice].archive))){trackLoadFailed=true;report("FAIL required course lighting textures");}
        report(Courses[courseChoice].name);
        const auto* waterObjects=K::Field::ObjectDirector::Instance();
        waterPropellers.load(waterSurface.hasWater()||(waterObjects&&waterObjects->psea()));
        const auto* map=K::System::CourseMap::Instance();
        const bool hoverCannon=mkw::racePlatformFeature(mkw::PlatformFeature::AntiGravity)&&
            mkw::rd_glider::cannonKeepsHover(mkw::ActiveHoverCoursePolicy);
        if(!standardGliders.load(fullRace&&map&&map->getCannonPointCount()&&!hoverCannon)){
            trackLoadFailed=true;
            report("FAIL required MK7 glider models");
        }
        trackCourse=trackLoadFailed?-1:int(courseChoice);
    };
    // Drops every asset of the current race attempt; the GPU must be idle.
    // After a failed load the menus and the next attempt start from the same
    // memory as a first launch, with nothing half-built left behind.
    releaseRace=[&](){
        pauseResident.clear();
        raceWarmupFrames=0;renderer.loadingFrame=false;
        notificationLed.clear();
        flushRaceSave();
        renderer.waitForGpu();balloonRuntime.clear();raceGrid.ai().clearBattleSearch();coinBattle.clear();
        renderer.configureStadiumScreen(false);renderer.configurePlayerShadow(false);
        sceneShadowSlots=0;sceneShadows={};sceneShadowLights.clear();
        renderer.configureDof(nullptr);
        raceGraphicsSuspended=false;
        opponents.reset();raceHud.reset();lakitu.unload();flowUi.unload();
        driverAnimation.reset();bodyAnimation.reset();for(auto& a:accessoryAnimations)a.reset();
        for(auto& a:accessories)a.reset();for(auto& w:wheels)w.reset();vehicle.reset();driver.reset();playerMiiHead.reset();playerLuma.reset();vehicleShadow.reset();
        sky.clear();track.clear();courseObjects.reset();trackCourse=-1;raceResident=false;intro.stop();
        waterPropellers.release();
        standardGliders.release();
        renderer.setRetailLighting(nullptr);raceSound.quit();mkw::snd::setPowerThemeMode(0,false);mkw::snd::meltdownMix.store(false,std::memory_order_relaxed);bottomScreen.unload(renderer);
        unloadRaceVfx();
    };
    decltype(driverController) pausedDriverController;
    decltype(driverPose) pausedDriverPose;
    decltype(bodyClock) pausedBodyClock;
    decltype(accessoryClocks) pausedAccessoryClocks;
    suspendRaceGraphics=[&](){
        if(!raceResident||raceGraphicsSuspended)return;
        mkw::AssetLoader::instance().stop();mkw::jobWorker().finishAll();renderer.waitForGpu();
        pausedDriverController=driverController;pausedDriverPose=driverPose;
        pausedBodyClock=bodyClock;pausedAccessoryClocks=accessoryClocks;
        menuModels.reset(renderer);menuIcons.reset(renderer);menuRenderer.release(renderer);renderer.waitForGpu();
        opponents.reset();driverAnimation.reset();bodyAnimation.reset();
        for(auto& a:accessoryAnimations)a.reset();for(auto& a:accessories)a.reset();for(auto& w:wheels)w.reset();
        vehicle.reset();driver.reset();playerMiiHead.reset();playerLuma.reset();vehicleShadow.reset();
        courseObjects.suspendGraphics();
        // Preserve track/sky meshes, shadow spatial indices, course masks and
        // render targets. Pause only releases racers and object presentation.
        raceGraphicsSuspended=true;
    };
    restoreRaceGraphics=[&](){
        if(!raceGraphicsSuspended)return true;
        mkw::LoadingScope loading;
        renderer.waitForGpu();menuRenderer.release(renderer);menuModels.reset(renderer);menuIcons.reset(renderer);renderer.waitForGpu();
        auto attempt=[&](){
            if(!loadDriver()||!opponents.load()||!courseObjects.resumeGraphics())return false;
            driverController=pausedDriverController;driverPose=pausedDriverPose;
            bodyClock=pausedBodyClock;accessoryClocks=pausedAccessoryClocks;
            moveCourseTexturesToVram();
            raceGraphicsSuspended=false;trackCourse=int(courseChoice);return true;
        };
        if(attempt())return true;
        // Retry after dropping every partially restored presentation, with the
        // race still frozen. Sound caches, items, native objects and EF stay live.
        opponents.reset();driverAnimation.reset();bodyAnimation.reset();
        for(auto& a:accessoryAnimations)a.reset();for(auto& a:accessories)a.reset();for(auto& w:wheels)w.reset();
        vehicle.reset();driver.reset();playerMiiHead.reset();playerLuma.reset();vehicleShadow.reset();
        courseObjects.suspendGraphics();
        return attempt();
    };
    auto loadRequiredRace=[&](){
        if(mkw::ActiveHoverCoursePolicy==mkw::HoverCoursePolicy::Disabled&&
                mkw::racePlatformFeature(mkw::PlatformFeature::AntiGravity)){
            const auto* collision=K::Field::CourseColMgr::Instance();
            const auto* data=collision?collision->data():nullptr;
            // This layout's half-pipe belongs to the placed Mdush collision object.
            const bool movingHalfPipe=!std::strcmp(Courses[courseChoice].content,"rd_dx_159_0");
            if(movingHalfPipe||(data&&std::ranges::any_of(data->prisms(),[](const auto& prism){
                    return KCL_ATTRIBUTE_TYPE(prism.attribute)==COL_TYPE_HALFPIPE_RAMP;
                }))){
                mkw::ActiveHoverCoursePolicy=mkw::HoverCoursePolicy::PanelsOnly;
            }else if(const auto* map=K::System::CourseMap::Instance();!map||!map->getCannonPointCount()){
                mkw::ActivePlatformFeatures&=~(1u<<unsigned(mkw::PlatformFeature::AntiGravity));
            }
        }
        adaptiveShadow.reset(menu.selection.dynamicShadows);
        itemShoulders.reset();autoAdvance.reset();autoResultsManual=false;
        mkw::Model::setLightingCourse(mkw::courseLighting(Courses[courseChoice].archive));
        mkw::LoadingScope loading;
        // Keep the retail confirmation/rev playing while graphics load.
        // The empty-engine race residency reset still happens before planning
        // race banks, but must not truncate the departing menu cue.
        bool finishingMenuCue=mkw::SoundSystem::instance().slotAttached(mkw::MenuSound::RaceConfirmSlot);
        resourceFailure[0]=0;
        auto cleanup=[&](){
            mkw::jobWorker().finishAll();renderer.waitForGpu();
            releaseRace();menuModels.reset(renderer);menuIcons.reset(renderer);menuRenderer.release(renderer);
            menuAudio.close();
            if(!finishingMenuCue){
                auto& sound=mkw::SoundSystem::instance();
                if(sound.carryingMusic()){
                    constexpr uint32_t groups[]={mkw::snd::id::group::GRP_CMN};
                    sound.loadScene(groups,1);
                }else sound.stop();
            }
            renderer.clearUnusedTextureCache();mkw::pack::close();mkw::pack::open();
        };
        auto attempt=[&](){
            trackLoadFailed=false;
            // Begin from an empty audio scene: menu residency/masks cannot
            // suppress race waves or consume the race's allocation budget.
            if(fullRace&&!finishingMenuCue&&!mkw::SoundSystem::instance().carryingMusic()){raceSound.quit();mkw::SoundSystem::instance().stop();
                if(!mkw::SoundSystem::instance().start()){report("FAIL required sound engine");return false;}}
            stage("sound engine");
            if(!loadRaceVfx())return false;stage("race effects");
            if(fullRace&&!lakitu.load()){report("FAIL required Lakitu");return false;}
            stage("Lakitu");
            bool originalWii=false;
            for(unsigned native:mkw::NativeSaveCourses)originalWii|=native==courseChoice;
            retailBloom.reset(Courses[courseChoice].archive,!originalWii);
            loadTrack();if(trackLoadFailed)return false;stage("course lighting");
            if(!loadDriver()){report("FAIL required player graphics");return false;}
            stage("player graphics");
            if(fullRace&&!raceHud.load()){report("FAIL required item/HUD graphics or animation");return false;}
            stage("items and HUD");
            if(fullRace&&!flowUi.load()){report("FAIL required race transitions");return false;}
            stage("race transitions");
            if(fullRace&&!loadBottomScreen())return false;stage("bottom screen");
            moveCourseTexturesToVram();stage("texture VRAM transfer");
            resetRaceSystems(true);if(trackLoadFailed)return false;stage("grid and opponents");
            if(!setupGliders(driver.get(),vehicle.get())){report("FAIL required Wii glider livery");return false;}

            if(fullRace){
                auto& sound=mkw::SoundSystem::instance();
                startIntro();
                if(intro.active()&&!flowUi.loadIntro(introInfo())){report("FAIL required preview labels");return false;}
                stage("intro labels");
                if(finishingMenuCue){
                    const auto cueWait=svcGetSystemTick();
                    while(sound.slotAttached(mkw::MenuSound::RaceConfirmSlot)&&
                          svcGetSystemTick()-cueWait<7ULL*SYSCLOCK_ARM11){
                        if(!aptMainLoop())return false;
                        svcSleepThread(16666667);
                    }
                    sound.stop();finishingMenuCue=false;
                    if(!sound.start()){report("FAIL required sound engine");return false;}
                }
                if(!prepareRaceSound()){report("FAIL required race sound cache budget");return false;}
                stage("sound cache plan");
                const auto started=svcGetSystemTick();
                while(!raceSound.resourcesReady()){
                    // Slow SD cards may need a long first read. Only a
                    // prolonged failure aborts this complete-load attempt.
                    if(!aptMainLoop()||(svcGetSystemTick()-started)>120ULL*SYSCLOCK_ARM11){report("FAIL required race sound banks/cache loading");return false;}
                    svcSleepThread(20*1000000LL);
                }
                stage("sound cache ready");
                const auto reserve=pauseTextureReserve();
                courseObjects.setAllocationReserve(reserve);
                // Fill the reserved menu set during loading where there is
                // room left for race streaming and the first render.
                if(linearSpaceFree()>=reserve+(4u<<20)){
                    pauseMenuQuads(menu,pauseResident);
                    renderer.waitForGpu();
                    if(!menuRenderer.prepare(pauseResident)){
                        pauseResident.clear();menuRenderer.release(renderer);
                    }
                }
            }
            // Execute and retire the first complete render, then its reuse
            // frame while still black. Resource allocation alone does not
            // prime pose uploads, shadow captures or their GPU dependencies.
            raceWarmupFrames=fullRace?2u:0u;
            if(fullRace){
                K::System::RaceManager::Instance()->setIntroHeld(true);
                if(mkw::courseLoadingOwnsBottom())renderer.setBottomOutput(false);
            }
            raceResident=fullRace;return true;
        };
        // Release the preceding race before the first attempt too. A second
        // race must not need room for both generations of graphics/audio.
        cleanup();stage("race cleanup");
        const bool ok=mkw::loadRequiredResources(attempt,cleanup);
        trackLoadFailed=!ok;
        return ok;
    };
    // Old 3DS draws reduced detail; full-quality.txt keeps every draw for QA.
    // Set before the first race loads: some reductions apply at load.
    mkw::renderQuality().setReduced(!new3ds&&!(kQa&&exists("sdmc:/3ds/rd-3ds/full-quality.txt")));
    mkw::renderQuality().halfLargeTextures=menu.graphics.lowTextures;
    mkw::renderQuality().lowOpponents=menu.graphics.lowOpponents;
    mkw::renderQuality().mipmaps=!exists("sdmc:/3ds/rd-3ds/diagnose-no-mipmaps.txt");
    report(mkw::renderQuality().mipmaps?"HW13 authored material mip filters/LOD bias":"LOD0 fallback: full chain retained");
    report(mkw::renderQuality().reduced?"render quality reduced":"render quality full");
    if(dataReady){
        K::System::RaceConfig::RegisterInitCallback(configure,&raceGrid);
        stage("start");report(Courses[courseChoice].name);{mkw::LoadingScope loading;scenes.changeScene(0);}report("Kinoko race initialized");stage("kinoko scene");
        if((kQa&&exists("sdmc:/3ds/rd-3ds/roster-test.txt"))||(kQa&&exists("sdmc:/3ds/rd-3ds/garage_controls-test.txt"))){
            courseLoading.reset();
            bool garageControls=(kQa&&exists("sdmc:/3ds/rd-3ds/garage_controls-test.txt"));
            unsigned count=garageControls?72:12;
            bool pass=true;
            for(unsigned choice=0;choice<count;++choice){
                driverChoice=garageControls?choice/mkw::VehiclesPerDriver:choice;vehicleChoice=garageControls?choice%mkw::VehiclesPerDriver:0;
                if(choice){scenes.currentScene()->heap()->enableAllocation();scenes.changeSiblingScene(2);}
                pass&=mkw::runControlChecks(scenes);
                char path[96];snprintf(path,sizeof path,"sdmc:/3ds/rd-3ds/controls-choice-%u.json",garageControls?driverChoice*mkw::VehiclesPerDriver+vehicleChoice:driverChoice);rename("sdmc:/3ds/rd-3ds/controls-result.json",path);
            }
            if(FILE* f=fopen(garageControls?"garage_controls-result.json":"roster-result.json","w")){fprintf(f,"{\"pass\":%s,\"characters\":%u}\n",pass?"true":"false",count);fclose(f);}
            for(auto& texture:sparkTexture)texture.reset();for(auto& texture:*effectTextures)texture.reset();mkw::shutdownLoadingScreen();renderer.shutdown();gfxExit();return pass?0:3;
        }
        if((kQa&&exists("sdmc:/3ds/rd-3ds/controls-test.txt"))){courseLoading.reset();bool ok=mkw::runControlChecks(scenes);report(ok?"CONTROLS PASS":"CONTROLS FAIL");for(auto& texture:sparkTexture)texture.reset();for(auto& texture:*effectTextures)texture.reset();mkw::shutdownLoadingScreen();renderer.shutdown();gfxExit();return ok?0:3;}
        LOGF("race_heap_free=%lu linear_free=%lu",(unsigned long)scenes.currentScene()->heap()->getAllocatableSize(),(unsigned long)linearSpaceFree());
        if(!loadRequiredRace())courseLoading.reset();
        prepareGarageFixture();
        LOGF("graphics_loaded track_parts=%u vehicle=%d driver=%d linear_free=%lu vram_free=%lu",unsigned(track.size()),!!vehicle,!!driver,(unsigned long)linearSpaceFree(),(unsigned long)vramSpaceFree());
    }else{
        courseLoading.reset();
        report("WAIT required game data absent");
    }
    if(qaMode)showControls(dataReady);
    if(dataReady&&(kQa&&exists("sdmc:/3ds/rd-3ds/objects-test.txt"))){
        // QA: each course object type viewed in place, two captures 20 ticks apart.
        std::vector<unsigned> choices;
        if(kQa)if(FILE* f=fopen("sdmc:/3ds/rd-3ds/objects-test.txt","r")){int id;while(fscanf(f,"%d",&id)==1)for(unsigned c=0;c<CourseCount;++c)if(int(Courses[c].id)==id&&courseAvailable(c))choices.push_back(c);fclose(f);}
        if(choices.empty())for(unsigned c=0;c<CourseCount;++c)if(int(Courses[c].id)<32&&courseAvailable(c))choices.push_back(c);
        bool ok=true;unsigned shots=0,targetsTotal=0,tick=0;std::vector<uint8_t> pixels(400*240*3);
        // Optional framing per target: "course name eyeX eyeY eyeZ lookX lookY lookZ".
        struct Framing{int course;char name[32];mkw::Vec3 eye,look;};std::vector<Framing> framings;
        if(kQa)if(FILE* f=fopen("sdmc:/3ds/rd-3ds/objects-camera.txt","r")){Framing c{};while(fscanf(f,"%d %31s %f %f %f %f %f %f",&c.course,c.name,&c.eye.x,&c.eye.y,&c.eye.z,&c.look.x,&c.look.y,&c.look.z)==8)framings.push_back(c);fclose(f);}
        auto* pad=K::System::KPadDirector::Instance()->hostController();
        auto simulate=[&](unsigned frames){for(unsigned i=0;i<frames;++i){pad->setInputsRawStick(0,7,7,K::System::Trick::None);scenes.calc();++tick;}};
        // Review frames take the race's deferred path; each capture waits for its frame.
        renderer.setDeferred(true);
        for(unsigned choice:choices){
            courseChoice=choice;
            renderer.waitForGpu();
            scenes.currentScene()->heap()->enableAllocation();scenes.changeSiblingScene(2);courseObjects.invalidate();
            loadTrack();
            if(trackLoadFailed){ok=false;LOGF("objects course %u load failed",unsigned(Courses[choice].id));continue;}
            // Past the 172-tick intro and 240-tick countdown: race-only motion runs.
            simulate(480);
            const auto targets=courseObjects.reviewTargets();targetsTotal+=unsigned(targets.size());
            const auto start=vec(K::Kart::KartObjectManager::Instance()->object(0)->pos());
            for(const auto& target:targets){
                LOGF("objects target %u %s %.0f %.0f %.0f %.0f",unsigned(Courses[choice].id),target.name,target.center.x,target.center.y,target.center.z,target.radius);
                for(char shot='a';shot<='b';++shot){
                    mkw::Vec3 center;float radius;
                    if(!courseObjects.reviewBounds(target.visual,center,radius))break;
                    // View from the nearest respawn point (on the road, as a racer
                    // sees it), backed off to frame the object.
                    const float distance=std::clamp(radius*2.6f,450.f,14000.f);
                    mkw::Vec3 road=start;float best=1e30f;
                    const auto* map=K::System::CourseMap::Instance();
                    for(unsigned j=0;j<map->getJugemPointCount();++j){const auto p=vec(map->getJugemPoint(j)->pos());const float dd=mkw::length(p-center);if(dd<best){best=dd;road=p;}}
                    mkw::Vec3 toward=road-center;toward.y=0;toward=mkw::normalized(toward,{0,0,1});
                    const float rise=std::clamp(road.y+250.f-center.y,-distance*.5f,distance*.6f);
                    // Large drivable objects (roads, nets, bridges) are framed from above.
                    const float lift=radius>2500.f?distance*.5f:distance*.15f;
                    mkw::Vec3 eye=center+toward*distance+mkw::Vec3{0,std::max(rise,lift),0};
                    for(const auto& f:framings)if(f.course==int(Courses[choice].id)&&!strcmp(f.name,target.name)){eye=f.eye;center=f.look;}
                    renderer.animationFrame=tick;renderer.begin(eye,center,{0,1,0});
                    C3D_Mtx identity;Mtx_Identity(&identity);
                    renderer.animationFrame=tick;renderer.setCourseLighting(true);
                    for(auto& model:sky)drawSkyLayer(renderer,*model,identity,false);
                    courseObjects.drawSky(renderer,tick,eye);
                    for(auto& model:track)drawCourseLayer(renderer,*model,identity,Courses[choice].content,false);
                    courseObjects.draw(renderer,tick,eye);
                    for(auto& model:track)drawCourseLayer(renderer,*model,identity,Courses[choice].content,true,true);
                    for(auto& model:sky)drawSkyLayer(renderer,*model,identity,true);
                    for(auto& model:track)drawCourseLayer(renderer,*model,identity,Courses[choice].content,true);
                    courseObjects.drawWater(renderer);
                    renderer.setCourseLighting(false);renderer.end();
                    char path[112];snprintf(path,sizeof path,"sdmc:/3ds/rd-3ds/objects-%02u-%s-%c.ppm",unsigned(Courses[choice].id),target.name,shot);
                    if(renderer.captureTop(pixels.data())){if(FILE* f=fopen(path,"wb")){fprintf(f,"P6\n400 240\n255\n");fwrite(pixels.data(),1,pixels.size(),f);fclose(f);++shots;}else ok=false;}else ok=false;
                    if(shot=='a')simulate(20);
                }
            }
            LOGF("objects course %u: %u types, %u models, linear_free=%lu",unsigned(Courses[choice].id),unsigned(targets.size()),courseObjects.modelCount(),(unsigned long)linearSpaceFree());
        }
        if(FILE* f=fopen("sdmc:/3ds/rd-3ds/objects-result.json","w")){fprintf(f,"{\"pass\":%s,\"courses\":%u,\"targets\":%u,\"shots\":%u}\n",ok?"true":"false",unsigned(choices.size()),targetsTotal,shots);fclose(f);}
        renderer.waitForGpu();courseObjects.reset();track.clear();sky.clear();for(auto& texture:sparkTexture)texture.reset();mkw::shutdownLoadingScreen();renderer.shutdown();gfxExit();return ok?0:5;
    }
    std::vector<mkw::UiQuad> raceQuads;
    mkw::PresentationCadence presentation;
    // Simulation stays at 60 Hz on every model. Old 3DS presents races at
    // 30 FPS. New 3DS and New 2DS XL present at 60, or at 30 while the 3D
    // slider is up (stereo draws every frame twice). Dual-screen Intro also
    // presents every two ticks; its camera and simulation still step at 60 Hz.
    auto raceTicksPerFrame=[&]{return mkw::racePresentationTicks(new3ds,renderer.stereoWanted(),fullRace&&intro.active());};
    presentation.setTicksPerSlot(raceTicksPerFrame());
    LOGF("race presentation every %u ticks",presentation.ticksPerSlot());
    // accumulator: simulation ticks owed (1 = 1/60 s). Races owe one per top-screen
    // refresh (59.83 Hz), as retail 3DS games step: a 60.00 Hz clock would gain a
    // tick on the refresh every 6 s and present that frame with an extra tick.
    auto previous=svcGetSystemTick();double accumulator=0,physicsMs=0,maxPhysics=0;unsigned frames=0,restarts=0;
    u32 lastRefresh=C3D_FrameCounter(0);
    unsigned physicsSteps=0,lastMapDraw=0;bool mapDrawn=false;
    mkw::AnimationBudget animationBudget;
    // The presented camera of the current step: drawn each frame and handed to the NW4R
    // effects as their process camera after each step.
    auto presentationCamera=[&](mkw::Vec3& eye,mkw::Vec3& target){
        if(effectsTest&&frames<60){eye={-15800,2700,49500};target={-15900,1200,51000};return;}
        if(intro.active()){
            const auto& pose=introMotion.at(intro.frame());
            eye=pose.eye;target=pose.target;return;
        }
        if(fullRace){
            const auto v=cameraDirector->view();
            const float shake=(1.f-cameraDirector->cockpitStuntWeight())*(1.f-.85f*cameraDirector->firstPersonWeight());
            eye=v.eye+cameraShake.offset(v.eye,v.target)*shake;target=v.target;return;
        }
        auto* camera=K::Render::KartCamera::Instance();auto* cameraKart=K::Kart::KartObjectManager::Instance()->object(0);
        eye=vec(camera->position());target=vec(camera->target());
        target.y+=cameraKart->param()->camera().targetPosY-cameraKart->cameraDistY();
    };
    auto presentationUp=[&](){
        if(intro.active())return introMotion.at(intro.frame()).up;
        return fullRace?cameraDirector->view().up:mkw::Vec3{0,1,0};
    };
    mkw::Job playerJob;bool playerJobQueued=false;
    const bool smoke=(kQa&&exists("sdmc:/3ds/rd-3ds/smoke-test.txt"));
    bool capturedBlue=false;
    bool replayPass=true;unsigned finishes=0;double stepTotal=0,stepMax=0;unsigned replayHeap[2]{};
    uint64_t lastRaceFrame=0;
    // The animation fixtures read posed vertices back while racing: immediate.
    const bool deferredRace=!animationTest;
    renderer.setDeferred(deferredRace);
    unsigned adaptiveResumeGeneration=renderer.resumeGeneration();
    while(aptMainLoop()){
        const unsigned resumed=renderer.resumeGeneration();
        if(resumed!=adaptiveResumeGeneration){
            cinema.pending=false;adaptiveResumeGeneration=resumed;adaptiveShadow.interrupt();itemShoulders.reset();
        }
        // Poll controls and advance source state once per top-screen refresh.
        // Submit once per presentation slot. FrameBegin below retires
        // the prior GPU queue without inserting a second VBlank wait.
        // No presentation job may run while anything below can step the race.
        mkw::jobWorker().finishAll();
        if(awardPending){
            const auto awardTransitionStart=svcGetSystemTick();
            awardPending=false;
            // The result snapshot owns its data. Drain every user of the old
            // race before freeing its child heap; the root keeps configuration
            // and archive/input services alive for the next menu selection.
            mkw::AssetLoader::instance().stop();renderer.waitForGpu();
            releaseRace();menuAudio.close();menuModels.reset(renderer);menuIcons.reset(renderer);menuRenderer.release(renderer);
            if(!mkw::SoundSystem::instance().carryingMusic())mkw::SoundSystem::instance().stop();renderer.clearUnusedTextureCache();
            results.reset();resultsInput={};nextRaceQueued=false;
            if(scenes.currentSceneId()==2){
                scenes.currentScene()->heap()->enableAllocation();
                scenes.destroyCurrentSceneNoIncoming(false);
            }
            auto outcome=mkw::runAwardPodium(renderer,awardResults,report,awardTransitionStart,&scenes);
            const unsigned slot=std::min(menu.selection.license,3u);
            const auto ending=mkw::staffEnding(licenseSaves[slot],awardResults);
            if(outcome==mkw::AwardSceneResult::Complete&&ending!=mkw::StaffEnding::None){
                outcome=mkw::runStaff(renderer,awardResults,licenseSaves[slot].nativeMii,
                    ending==mkw::StaffEnding::True,report,scenes);
                if(outcome==mkw::AwardSceneResult::Complete){
                    auto updated=licenseSaves[slot];const unsigned bit=ending==mkw::StaffEnding::True?56:57;
                    updated.unlockFlags[bit/32]|=1u<<(bit%32);
                    mkw::LoadingScope loading;
                    if(mkw::writeLicenseSave(DATA,slot,updated))licenseSaves[slot]=std::move(updated);
                    else menu.saveFailed=true;
                }
            }
            awardResults={};
            if(outcome==mkw::AwardSceneResult::Exit)break;
            menuSound.resetAfterEngineRestart();
            menu.enter(outcome==mkw::AwardSceneResult::Failed?mkw::UiPage::Error:mkw::UiPage::MainMenu);
            sectionFadeIn=true;renderer.setDeferred(deferredRace);
            accumulator=0;previous=svcGetSystemTick();lastRefresh=C3D_FrameCounter(0);presentation.reset();
            continue;
        }
        // Races wait for the next refresh unless one has passed since the last
        // count. citro3d counts it before libctru sets the (sticky) VBlank0 event,
        // so a stale event costs one recheck and no refresh is ever missed.
        if(fullRace)for(unsigned waits=0;C3D_FrameCounter(0)==lastRefresh&&waits<3;++waits)gspWaitForEvent(GSPGPU_EVENT_VBlank0,false);
        if(!mkw::scanInput())continue;
        auto held=hidKeysHeld(),down=hidKeysDown();
        const bool endMenu=menu.page==mkw::UiPage::Results&&results.phase()==mkw::RaceFlowPhase::Menu;
        gyroTrick.read(fullRace&&!qaMode&&!autoplay&&!replay&&dataReady&&
                       menu.page==mkw::UiPage::Race&&!intro.active()&&!results.active());
        if(autoplay){if(intro.active())held=down=0;else autopilot->race(held,down,physicsSteps,results.active(),endMenu,menu.cursor);if(autopilot->finished())break;}
#ifdef MKW_FRAME_CAPTURE
        // Diagnostic build only: L+R+Down starts a bounded RAM capture.
        // Consume the chord so it does not use an item or hop while arming.
        if(fullRace&&!intro.active()&&menu.page==mkw::UiPage::Race&&
           (held&(KEY_L|KEY_R))==(KEY_L|KEY_R)&&(down&KEY_DDOWN))profiler->start();
        if((held&(KEY_L|KEY_R))==(KEY_L|KEY_R)&&(held&KEY_DDOWN)){
            held&=~u32(KEY_L|KEY_R|KEY_DDOWN);down&=~u32(KEY_L|KEY_R|KEY_DDOWN);
        }
#endif
        if(menu.page!=mkw::UiPage::Race||(down&KEY_START)){cinema.pending=false;platformControls.cancelGestures();}
        if(raceWarmupFrames)held=down=0;
        if(fullRace){
            // A or START skips the course preview; that press does nothing else.
            if(intro.active()&&menu.page==mkw::UiPage::Race&&(down&(KEY_A|KEY_START))){endIntro();down&=~u32(KEY_A|KEY_START);}
            if(results.active()){
                if((down|hidKeysDownRepeat())&(KEY_A|KEY_B|KEY_START|KEY_DUP|KEY_DDOWN|KEY_CPAD_UP|KEY_CPAD_DOWN))
                    autoResultsManual=true;
                // Result boards take A/B/START (Leaderboard, USA 0x8083A5E0);
                // the end-of-race menu moves with the D-pad and confirms with A.
                // Once the RaceHUD page has ended START no longer pauses.
                if(down&(KEY_A|KEY_B|KEY_START))resultsInput.advance=true;
                if(endMenu){
                    const u32 nav=down|(autoplay?0u:hidKeysDownRepeat());
                    const unsigned oldCursor=menu.cursor;
                    if(nav&(KEY_DUP|KEY_CPAD_UP))menu.input({true});
                    else if(nav&(KEY_DDOWN|KEY_CPAD_DOWN))menu.input({false,true});
                    results.setCursor(menu.cursor);
                    if(menu.cursor!=oldCursor)mkw::SoundSystem::instance().play(mkw::snd::id::SE_UI_BTN_IN,0);
                    if(down&KEY_A)resultsInput.accept=true;
                }
                if(results.hudGone())down&=~u32(KEY_START);
            }
            if(down&KEY_START)menu.input({false,false,false,false,false,false,true});
            // Mario Kart 7: a tap on the lower screen switches its map view.
            if((down&KEY_TOUCH)&&menu.page==mkw::UiPage::Race&&!intro.active()&&
                    (freeRoam||menu.selection.minimapTouchEnabled())){
                bottomScreen.toggleView();
                // A Free Roam tap changes only this session's view.
                if(!freeRoam&&!battleMode){
                    if(!qaMode&&!replay&&!saveRacePreference(&mkw::UiSelection::minimapOverview,bottomScreen.overviewView()))
                        bottomScreen.toggleView();
                    menu.selection.minimapOverview=bottomScreen.overviewView();
                }
            }
            if(menu.page!=mkw::UiPage::Race&&menu.page!=mkw::UiPage::Results){
                if(menu.page==mkw::UiPage::Pause){raceSound.pause(true);raceHud.pausePlatformAudio(true);}
                // A Grand Prix's next race starts without visiting the menus.
                auto action=nextRaceQueued?mkw::UiAction::StartRace:runMenu();nextRaceQueued=false;renderer.setDeferred(deferredRace);if(action==mkw::UiAction::Exit)break;
                if(action==mkw::UiAction::ResumeRace||action==mkw::UiAction::GrantRoamItem||action==mkw::UiAction::ResetRoamPosition){
                    if(restoreRaceGraphics&&restoreRaceGraphics()){
                        raceSound.pause(false);raceHud.pausePlatformAudio(false);
                        if(freeRoam&&selectedAutoRace!=menu.autoRace){
                            cinema.reset();mapDrawn=false;selectedAutoRace=menu.autoRace;
                            raceGrid.setLocalAutoDrive(selectedAutoRace);
                        }
                        if(action==mkw::UiAction::GrantRoamItem)
                            raceItems->grantRoamItem(0,mkw::ItemKind(menu.roamItem));
                        if(action==mkw::UiAction::ResetRoamPosition){
                            auto* kart=K::Kart::KartObjectManager::Instance()->object(0);
                            kart->move()->initOob();
                            kart->status().resetBit(K::Kart::eStatus::BeforeRespawn,K::Kart::eStatus::InRespawn);
                            kart->move()->triggerRespawn();
                        }
                    }
                    else {report("FAIL resume graphics load");releaseRace();menu.enter(mkw::UiPage::Error);}
                }
                if(action==mkw::UiAction::StartRace||action==mkw::UiAction::RestartRace){
                    const unsigned round=action==mkw::UiAction::RestartRace?vsSet.race:vsSet.next?vsSet.race+1:1;
                    beginCourseLoading();
                    raceGraphicsSuspended=false;
                    raceLoadStart=svcGetSystemTick();
                    renderer.waitForGpu();menuRenderer.release();
                    applySelection();startVsRace(action==mkw::UiAction::RestartRace);
                    // A different or previously failed course reloads completely;
                    // restarting the same race keeps its scenery.
                    const bool reloadTrack=trackCourse!=int(courseChoice);
                    if(reloadTrack){courseObjects.reset();track.clear();sky.clear();}
                    stage("start");
                    // Kinoko cannot recover from a missing course archive, so check first.
                    trackLoadFailed=!courseAvailable(courseChoice);
                    if(trackLoadFailed)report("FAIL selected course data absent");
                    else{
                        intro.stop(); // Its rail belongs to the scene being replaced.
                        scenes.currentScene()->heap()->enableAllocation();
                        if(scenes.currentSceneId()==0)scenes.createChildScene(2,scenes.currentScene());
                        else scenes.changeSiblingScene(2);
                        courseObjects.invalidate();stage("kinoko scene");
                        driftEffects.reset();raceEffects.reset();resetKartFx();cameraShake.reset();shakeActionStarts=~0u;lightningFlash={};boostFov=0;driverPose={};wasTricking=false;wasBoosting=false;trickModel.reset();++restarts;
                        loadRequiredRace();
                    }
                    raceResident=!trackLoadFailed;
                    if(!trackLoadFailed)menu.raceStarted();
                    else{
                        courseLoading.reset();
                        mkw::SoundSystem::instance().finishCarriedMusic(20);
                        menu.enter(mkw::UiPage::Error);
                    }
                    uiRace={};
                }
                adaptiveShadow.interrupt();itemShoulders.reset();
                accumulator=0;previous=svcGetSystemTick();lastRefresh=C3D_FrameCounter(0);presentation.reset();continue;
            }
        }else if(down&KEY_START)break;
        auto now=svcGetSystemTick();double delta=double(now-previous)/SYSCLOCK_ARM11;previous=now;
        if(fullRace)adaptiveShadow.advance(delta);
        const u32 refresh=C3D_FrameCounter(0),refreshes=refresh-lastRefresh;lastRefresh=refresh;
        // Races: whole refreshes, at most six (the clock's 0.1 s cap). Elsewhere, or
        // should the refresh count ever stall, the clock.
        accumulator+=fullRace&&refreshes?double(std::min<u32>(refreshes,6)):std::min(delta,0.1)*60.0;
        if(raceWarmupFrames)accumulator=1; // settle initial support, never catch up loading wall time
        profiler->begin(unsigned(Courses[courseChoice].id),frames,physicsSteps,float(delta*1000));
        if(dataReady){
            if(trackLoadFailed){
                accumulator=0;
                // Unwind the partial race before the error page's menu runs.
                if(fullRace){renderer.waitForGpu();releaseRace();menu.enter(mkw::UiPage::Error);}
                else if(kQa)printf("\x1b[18;1HCourse load/route failed");
                gspWaitForVBlank();continue;
            }
            if(animationTest&&frames&&frames%fixtureFrames==0&&frames/fixtureFrames<fixtureChoices){
                renderer.waitForGpu();unsigned index=frames/fixtureFrames;
                driverChoice=garageTest?index/mkw::VehiclesPerDriver:index;vehicleChoice=garageTest?index%mkw::VehiclesPerDriver:0;
                scenes.currentScene()->heap()->enableAllocation();scenes.changeSiblingScene(2);courseObjects.invalidate();
                animationPass&=loadDriver();prepareGarageFixture();driftEffects.reset();raceEffects.reset();resetKartFx();accumulator=0;
            }
            const bool raceInput=fullRace&&!qaMode&&!replay&&!autoplay&&!raceWarmupFrames&&
                !intro.active()&&!raceGrid.finished()&&!results.active();
            const bool humanInput=raceInput&&!selectedAutoRace;
            const bool driving=fullRace&&drivingStage(K::System::RaceManager::Instance()->stage());
            const bool cameraKey=raceInput&&driving&&mkw::racePlatformFeature(mkw::PlatformFeature::FirstPerson);
            const auto& localKart=*K::Kart::KartObjectManager::Instance()->object(0);
            const auto& viewKart=*K::Kart::KartObjectManager::Instance()->object(spectator.viewed);
            const bool cameraLocked=platformControls.cockpitInterrupted(viewKart.status().onBit(K::Kart::eStatus::InAction))||sideRampTrick(viewKart);
            const auto inputTime=osGetTime();
            itemShoulders.sample(inputTime,bool(held&KEY_L),bool(held&KEY_ZL));
            const bool filmInput=raceInput&&selectedAutoRace&&menu.page==mkw::UiPage::Race&&
                K::System::RaceManager::Instance()->stage()==RaceStage::Race;
            if(filmInput){
                spectator.select(raceGrid.count(),down&KEY_DLEFT,down&KEY_DRIGHT,down&(KEY_DUP|KEY_DDOWN));
                held&=~u32(KEY_DLEFT|KEY_DRIGHT|KEY_DUP|KEY_DDOWN);
            }
            const auto oldShot=cinema.shot;
            const bool previousView=platformControls.firstPerson;
            // A saved cockpit preference can be temporarily covered by cinema.
            if(oldShot)platformControls.firstPerson=false;
            if(fullRace&&(cameraKey?platformControls.sampleSelect(inputTime,held&KEY_SELECT,down&KEY_SELECT,cameraLocked):bool(down&KEY_SELECT))){
                const bool visible=!raceHud.speedometer;
                if(qaMode||replay||saveRacePreference(&mkw::UiSelection::speedometer,visible)){
                    raceHud.speedometer=visible;
                    if(!qaMode&&!replay)menu.selection.speedometer=visible;
                }
            }
            const bool enteredCockpit=oldShot&&platformControls.firstPerson;
            if(oldShot)platformControls.firstPerson=previousView||enteredCockpit;
            if(filmInput){
                cinema.sample(inputTime,down&KEY_A,down&KEY_B,down&KEY_Y,
                    (held&KEY_X)||enteredCockpit||(!previousView&&platformControls.firstPerson));
                held&=~u32(KEY_A|KEY_B|KEY_Y);
            }else cinema.pending=false;
            if(oldShot!=cinema.shot)mapDrawn=false;
            if(previousView!=platformControls.firstPerson){
                if(!saveRacePreference(&mkw::UiSelection::firstPersonCamera,platformControls.firstPerson))
                    platformControls.firstPerson=previousView;
                menu.selection.firstPersonCamera=platformControls.firstPerson;
            }
            const bool tourThrottle=humanInput&&driving&&mkw::racePlatformFeature(mkw::PlatformFeature::AutoAccelerate);
            if(tourThrottle)platformControls.sampleThrottle(inputTime,down&KEY_A);
            if(qaMode&&((down&KEY_SELECT)||(!replay&&(down&(KEY_X|KEY_Y))))){
                renderer.waitForGpu();
                if(!replay&&(down&(KEY_X|KEY_Y))){
                    if(held&KEY_B)vehicleChoice=(vehicleChoice+mkw::VehiclesPerDriver+(down&KEY_Y?1:-1))%mkw::VehiclesPerDriver;
                    else driverChoice=(driverChoice+mkw::StarterDrivers.size()+(down&KEY_Y?1:-1))%mkw::StarterDrivers.size();
                }
                scenes.currentScene()->heap()->enableAllocation();scenes.changeSiblingScene(2);courseObjects.invalidate();
                if(down&(KEY_X|KEY_Y))loadDriver();
                accumulator=0;driftEffects.reset();raceEffects.reset();resetKartFx();cameraShake.reset();shakeActionStarts=~0u;lightningFlash={};boostFov=0;driverController.reset();driverAnimation.resetLook();driverPose={};vehicleAnimation.reset();vehicleAnimation.step(*K::Kart::KartObjectManager::Instance()->object(0));bodyClock={};accessoryClocks={};wasTricking=false;wasBoosting=false;trickModel.reset();restarts++;report("race restarted");
                resetRaceSystems(bool(down&(KEY_X|KEY_Y)));
            }
            circlePosition pad;hidCircleRead(&pad);
            // QA autoplay owns every input: a stray host controller (Azahar's UDP
            // input server) must not steer the scripted race.
            if(autoplay||raceWarmupFrames)pad={0,0};
            cockpitLookUp=platformControls.sampleLookUp(inputTime,pad.dy,
                cameraKey&&firstPersonEnabled()&&!cameraLocked&&!(held&KEY_X));
            const bool accelerate=mkw::raceThrottle(tourThrottle&&platformControls.automaticThrottle,held&KEY_A,held&KEY_B,held&KEY_R);
            // Preserve the Wii input lattice used by ghost records.
            int stick=mkw::circlePadSteering(pad.dx);
            const auto* localMove=K::Kart::KartObjectManager::Instance()->object(0)->move();
            const bool chargeJumpInput=humanInput&&mkw::racePlatformFeature(mkw::PlatformFeature::ChargeJump)&&
                K::System::RaceManager::Instance()->stage()==K::System::RaceManager::Stage::Race&&
                (mkw::chargeJumpStraight(float(stick)/7.f)||localMove->chargeJumping()||localMove->wallRiding());
            unsigned buttons=mkw::raceInputButtons(accelerate,held&KEY_B,held&KEY_L,held&KEY_R,selected200cc||chargeJumpInput);
            if(fullRace)buttons&=~4u; // Inventory owns L in races; retain stock mushrooms in trace/QA.
            auto trick=K::System::Trick::None;
            if(held&(KEY_DUP|KEY_ZR))trick=K::System::Trick::Up;else if(held&KEY_DDOWN)trick=K::System::Trick::Down;
            else if(held&KEY_DLEFT)trick=K::System::Trick::Left;else if(held&KEY_DRIGHT)trick=K::System::Trick::Right;
            // The D-pad is out of reach while the thumb steers on the Circle Pad.
            // The pad picks the direction like a Wii Remote shake with the stick
            // held; neutral is Up (a wheelie on bikes).
            const bool worldTricks=humanInput&&mkw::racePlatformFeature(mkw::PlatformFeature::ChargeJump);
            auto padTrick=[&]{
                constexpr int Tilt=60;
                if(worldTricks&&(localMove->worldAirInput()||localKart.status().onBit(K::Kart::eStatus::Trickable))){
                    const int pitch=mkw::airTrickPitch(pad.dx,pad.dy);
                    if(pitch)return pitch>0?K::System::Trick::Up:K::System::Trick::Down;
                    const int side=mkw::airTrickSide(pad.dx);
                    if(side)return side<0?K::System::Trick::Left:K::System::Trick::Right;
                    return K::System::Trick::Up;
                }
                if(pad.dy<=-Tilt&&std::abs(pad.dy)>=std::abs(pad.dx))return K::System::Trick::Down;
                if(pad.dx<=-Tilt&&std::abs(pad.dx)>std::abs(pad.dy))return K::System::Trick::Left;
                if(pad.dx>=Tilt&&std::abs(pad.dx)>std::abs(pad.dy))return K::System::Trick::Right;
                return K::System::Trick::Up;
            };
            // R off a ramp (Mario Kart 7): a press shortly before or on a trick
            // ramp's lip (Kinoko's Trickable window) tricks instead of hopping.
            // Y tricks/wheelies anywhere; hold X for rear view. ZR equals D-pad Up. QA owns X/Y.
            static unsigned rampTrickFrames=0;
            if(worldTricks&&(localMove->worldAirInput()||localMove->wallRiding()))rampTrickFrames=0;
            else if(down&KEY_R)rampTrickFrames=8;else if(rampTrickFrames)--rampTrickFrames;
            const bool rampTrick=fullRace&&rampTrickFrames&&(held&KEY_R)&&
                !localMove->chargeJumping()&&!localMove->preparingChargeJump()&&
                !localMove->wallRiding()&&!localMove->wallHopping()&&
                !(stick==0&&localMove->poleChargeInput())&&
                K::Kart::KartObjectManager::Instance()->object(0)->status().onBit(K::Kart::eStatus::Trickable);
            if(trick==K::System::Trick::None){
                if(rampTrick){trick=padTrick();buttons=(buttons&~10u)|(held&KEY_B?2u:0u);}
                else if(!qaMode&&(held&KEY_Y))trick=padTrick();
            }
            if(auto* camera=K::Render::KartCamera::Instance())
                camera->requestLookBack(raceInput&&driving&&bool(held&KEY_X));
            if(garageTest){buttons=1;stick=frames%fixtureFrames<32?-4:4;}
            auto* controller=K::System::KPadDirector::Instance()->hostController();
            auto start=svcGetSystemTick();
            if(replay||effectsTest||animationTest)accumulator=1;
            // QA race captures: lockstep, two source ticks per presented frame, so
            // pacing-dependent presentation (name balloons) matches across builds.
            else if(raceCapture)accumulator=2;
            while(accumulator>=1){auto tick=svcGetSystemTick();bool jumpAction=false,worldPress=false;
                // Restore current human input every simulation tick before any
                // temporary autopilot override, including catch-up frame exits.
                auto raceTrick=trick;
                const auto motionTrick=gyroTrick.step();
                if(raceTrick==K::System::Trick::None)raceTrick=motionTrick;
                raceTrick=worldTrickInput.step(bool(held&KEY_R),worldTricks&&localMove->worldAirInput(),pad.dx,pad.dy,raceTrick);
                localMove->jump()->setWorldPitchInput(worldTricks?mkw::airTrickPitch(pad.dx,pad.dy):0);
                if(selectedMirror){
                    if(raceTrick==K::System::Trick::Left)raceTrick=K::System::Trick::Right;
                    else if(raceTrick==K::System::Trick::Right)raceTrick=K::System::Trick::Left;
                }
                controller->setInputsRawStick(buttons,(selectedMirror?-stick:stick)+7,
                        localMove->wallRiding()?7+mkw::circlePadSteering(pad.dy):7,raceTrick);
                if(fullRace){
                    // After the goal retail hands the player to its AI
                    // (AIEngine PostRaceDriving, USA 0x80728C28): the CPU
                    // route driver steers and the item AI stays idle.
                    const bool afterGoal=battleMode?results.active():raceGrid.finished();
                    if(battleMode){std::array<uint16_t,12> scores{};
                        for(unsigned i=0;i<raceGrid.count();++i)scores[i]=uint16_t(battleScore(i));
                        raceItems->setBattleScores(scores);
                    }
                    raceGrid.driveLocal=afterGoal||menu.autoRace||(autoplay&&autopilot->routeDrive());
                    std::array<mkw::ItemInput,12> inputs{};inputs[0]={itemShoulders.step(),mkw::circlePadThrowBack(pad.dy),pad.dy > 40};
                    if(!afterGoal&&!menu.autoRace&&!raceGrid.driveLocal&&cameraDirector->manualViewActive()){
                        const auto view=cameraDirector->view();
                        const auto& pose=K::Kart::KartObjectManager::Instance()->object(0)->pose();
                        const mkw::Vec3 up{pose[0,1],pose[1,1],pose[2,1]};
                        inputs[0].aim=mkw::normalized(mkw::tangent(view.target-view.eye,up),{pose[0,2],pose[1,2],pose[2,2]});
                    }
                    if(afterGoal)inputs[0]={};
                    else if(menu.autoRace){
                        const auto& c=raceGrid.ai().itemCommand(0);
                        inputs[0]={c.use,c.backwards,c.forwards};
                    }
                    else if(raceGrid.driveLocal){
                        inputs[0]=raceItems->autoItemInput(0);
                        // The CPU route threads between boxes: QA rolls the item roulette instead.
                        if(physicsSteps%600==300&&qaGives.empty())raceItems->startRoulette(0);
                    }
                    // CPU items: retail AIItemRace commands from the previous AI tick.
                    for(unsigned i=1;i<raceGrid.count();++i){
                        if(!raceGrid.ai().ready()){inputs[i]=raceItems->autoItemInput(i);continue;}
                        const auto& c=raceGrid.ai().itemCommand(i);inputs[i]={c.use,c.backwards,c.forwards};
                    }
                    const auto itemRacers=raceItems->racers();
                    for(unsigned i=0;i<raceGrid.count();++i){
                        const auto& h=raceItems->hud(i);
                        if((!i&&(!raceGrid.driveLocal||afterGoal))||h.roulette||h.deployed||
                                h.item!=mkw::ItemKind::Feather){
                            cpuFeathers[i]={};
                            continue;
                        }
                        inputs[i]={};
                        if(i<itemRacers.size()&&K::System::RaceManager::Instance()->stage()==RaceStage::Race)
                            inputs[i].use=cpuFeathers[i].step(i,itemRacers[i],raceItems->actors());
                    }
                        if(kQa&&autoplay&&!afterGoal&&raceGrid.driveLocal)for(auto& g:qaGives){
                            if(g.player>=raceGrid.count())continue;
                            // Opponent POW must actually target player zero; do not alter ranks.
                            if(!g.granted&&g.item==13&&(raceItems->hud(0).pow||(g.player&&raceGrid.rank(g.player)<=raceGrid.rank(0))))continue;
                            if(!g.granted&&physicsSteps>=g.step&&raceItems->give(g.player,mkw::ItemKind(g.item))){g.granted=physicsSteps;LOGF("QA give player=%u item=%u step=%u local_rank=%u caster_rank=%u",g.player,g.item,physicsSteps,raceGrid.rank(0),raceGrid.rank(g.player));}
                            if(g.granted&&g.to>g.from&&physicsSteps<g.granted+(g.to-g.step))inputs[g.player].use=physicsSteps>=g.granted+(g.from-g.step);
                            if(g.granted&&physicsSteps<=g.granted+(g.to-g.step)+60&&physicsSteps%10==0){
                                const auto& h=raceItems->hud(g.player);unsigned bombs=0,blasts=0;
                                for(const auto& a:raceItems->actors())if(a.active&&a.kind==mkw::ItemKind::Bobomb){++bombs;blasts+=a.explosion;}
                                LOGF("QA held player=%u step=%u item=%d pow=%u local_pow=%u bombs=%u blasts=%u",g.player,physicsSteps,int(h.item),unsigned(h.pow),unsigned(raceItems->hud(0).pow),bombs,blasts);
                            }
                        }
                    raceItems->setTacticalCpu(!battleMode&&selectedCpu>=mkw::RetailCpuHard+mkw::VsCpuExpert);
                    raceItems->setLocalAutoRace(menu.autoRace&&!afterGoal);
                    raceItems->beforeStepNative(inputs.data(),raceGrid.count(),K::System::RaceManager::Instance()->isStageReached(K::System::RaceManager::Stage::Race),raceGrid.bulletNoEndPlayers());
                    for(unsigned i=0;i<raceGrid.count();++i){
                        const auto& h=raceItems->hud(i);const bool held=h.deployed&&h.heldCharges>0;
                        // Feather is owned by the defensive controller above. Do not
                        // enqueue a delayed generic throw for the following inventory.
                        const auto aiKind=h.item==mkw::ItemKind::Feather?mkw::ItemKind::None:h.item;
                        raceGrid.ai().setItemView(i,{uint8_t(aiKind),uint8_t(held?h.heldCharges:0),h.roulette!=0,held,
                            held&&(h.heldKind==mkw::ItemKind::RedShell||h.heldKind==mkw::ItemKind::TripleRedShell),h.ink&&!h.inkDelay,uint8_t(h.heldKind)});
                    }
                    {
                        // Landed traps for the CPU obstacle avoider.
                        std::array<mkw::Vec3,mkw::CpuAi::MaxHazards> hazards{};std::array<float,mkw::CpuAi::MaxHazards> radii{};unsigned n=0;
                        for(const auto& a:raceItems->actors()){
                            if(n>=hazards.size())break;
                            if(!a.active||a.explosion||a.fade||!a.settled)continue;
                            if(a.kind!=mkw::ItemKind::Banana&&a.kind!=mkw::ItemKind::FakeBox&&a.kind!=mkw::ItemKind::Bobomb)continue;
                            hazards[n]=a.position;radii[n]=a.radius;++n;
                        }
                        raceGrid.ai().setHazards(hazards.data(),radii.data(),n);
                    }
                    // Resolve item activation/expiry before choosing this tick's
                    // controller, including CPU Bullet Bills and the handoff back.
                    raceGrid.beforeStep(raceItems->bulletPlayers(),raceItems.get());
                }
                if(autoplay&&cpuLogEvery&&fullRace&&physicsSteps%cpuLogEvery==0){
                    auto* manager=K::System::RaceManager::Instance();
                    for(unsigned i=0;i<raceGrid.count();++i){auto* kart=K::Kart::KartObjectManager::Instance()->object(i);auto p=vec(kart->pos());
                        using St=K::Kart::eStatus;const auto& st=kart->status();const auto* move=kart->move();
                        char flags[12]{};unsigned n=0;
                        for(auto [bit,c]:{std::pair{St::Shocked,'S'},{St::Crushed,'C'},{St::Mega,'M'},{St::Star,'*'},{St::ThunderCloud,'T'},
                                          {St::CollidingOffroad,'O'},{St::InAction,'A'},{St::MushroomBoost,'K'},{St::TouchingGround,'G'}})if(st.onBit(bit)&&n<10)flags[n++]=c;
                        const auto& hud=raceItems->hud(i);
                        snprintf(line,sizeof line,"QA cpu step=%u racer=%u rank=%u lap=%u completion=%.3f point=%u target=%d base=%.1f speed=%.1f pos=%.0f,%.0f,%.0f soft=%.1f kcl=%.2f ss=%d item=%d held=%d st=%s ai=%d%d%d",
                                 physicsSteps,i,raceGrid.rank(i),raceGrid.lap(i),manager->player(i).raceCompletion(),raceGrid.ai().routePoint(i),raceGrid.ai().targetRank(i),
                                 raceGrid.ai().baseSpeed(i),move->speed(),p.x,p.y,p.z,move->softSpeedLimit(),move->kclSpeedFactor(),
                                 move->slipstreamBoost()?2:move->slipstreamCharging()?1:0,int(hud.item),hud.deployed?int(hud.heldKind):-1,flags,
                                 raceGrid.ai().stuckState(i),raceGrid.ai().avoidState(i),raceGrid.ai().itemState(i));report(line);}
                }
                // QA: a fall boundary (variant 0) activation, so the retail SetCamera hold applies.
                if(autoplay&&lakituRespawnStep&&physicsSteps==lakituRespawnStep){auto* qaCollide=K::Kart::KartObjectManager::Instance()->object(0)->collide();qaCollide->setOobCameraPending(uint16_t(lakituRequest));qaCollide->activateOob(false,nullptr,false,false);}
                const float beforeImpactHeight=fullRace?K::Kart::KartObjectManager::Instance()->object(0)->pos().y:0.f;
                scenes.calc();
                {
                    // The player's driver model after the kart step: its trick animation,
                    // sparkle and sound start together (trick_presentation.hpp).
                    if(auto* local=K::Kart::KartObjectManager::Instance()->object(0)){using St=K::Kart::eStatus;const auto& st=local->status();
                        worldPress=local->jump()->worldTrickStarted();
                        jumpAction=trickModel.step(st.onBit(St::TouchingGround),st.onBit(St::InATrick),st.onBit(St::OverZipper),st.onBit(St::ZipperTrick),
                                                   unsigned(local->move()->jump()->variant()),local->isBike(),worldPress);}
                }
                if(intro.active()&&!raceWarmupFrames){intro.step();++introTick;if(!intro.active())endIntro();}
                if(fullRace){
                    raceGrid.afterStep();raceItems->afterStepNative(raceGrid.count());
                    if(coinRunnersMode){
                        const auto* race=K::System::RaceManager::Instance();
                        coinBattle.step(race->isStageReached(K::System::RaceManager::Stage::Race)&&
                            !results.active()&&battleTicks<balloonBattle.durationTicks(),physicsSteps,cameraDirector->view().eye,raceEffects);
                    }
                    if(battleMode&&!coinRunnersMode)balloonRuntime.step(raceEffects);
                    if(battleMode){
                        if(!coinRunnersMode)balloonBattle.updateRanks();
                        std::array<unsigned,12> ranks{};
                        for(unsigned i=0;i<raceGrid.count();++i)ranks[i]=battleRank(i);
                        raceGrid.setBattleRanks(ranks);
                    }
                    // Snapshot before fillRaceAudioFrame consumes the sound cues.
                    // Particle triggers must also work when audio is unavailable.
                    kartContacts={};
                    for(unsigned i=0;i<std::min<unsigned>(raceGrid.count(),kartContacts.size());++i)
                        kartContacts[i]=K::Kart::KartObjectManager::Instance()->object(i)->move()->peekSoundCues();
                    std::array<mkw::Vec3,12> collisionPositions{};
                    const unsigned collisionRacers=std::min<unsigned>(raceGrid.count(),collisionPositions.size());
                    for(unsigned i=0;i<collisionRacers;++i)collisionPositions[i]=vec(K::Kart::KartObjectManager::Instance()->object(i)->pos());
                    for(unsigned i=0;i<collisionRacers;++i){
                        const auto* racer=K::Kart::KartObjectManager::Instance()->object(i);
                        driverCollisionLooks[i].step(kartContacts[i].bumpTarget,vec(kartContacts[i].bumpImpulse),
                            collisionPositions[i],std::span(collisionPositions.data(),collisionRacers),racer->move()->spinBoostTarget());
                    }
                    auto* kart=K::Kart::KartObjectManager::Instance()->object(0);auto* race=K::System::RaceManager::Instance();
                    using ShadowStatus=K::Kart::eStatus;
                    const auto& shadowStatus=kart->status();
                    const auto* shadowAction=kart->action();
                    const bool shadowRacing=!intro.active()&&!results.active()&&!raceWarmupFrames&&
                        race->stage()==K::System::RaceManager::Stage::Race&&
                        shadowStatus.offBit(ShadowStatus::BeforeRespawn,ShadowStatus::InRespawn,ShadowStatus::InCannon);
                    if(shadowRoutes->enabled()){
                        routeEligible=shadowRacing&&!race->player().drivingWrongWay();
                        // Check every simulation tick, including effects that end
                        // between two presented frames. Keep a tail for particles.
                        if(itemCooldown)--itemCooldown;
                        if(!raceItems->events().empty()||int(shadowAction->currentAction())>=0)
                            itemCooldown=90;
                    }
                    adaptiveShadow.impact(shadowAction->startCount(),int(shadowAction->currentAction()),
                        beforeImpactHeight,kart->pos().y,kart->dynamics()->velocity().y,
                        shadowStatus.onBit(ShadowStatus::TouchingGround),shadowRacing);
                    // Item blasts shake the camera of a nearby racer (OnKill -> RMCU 0x8059e034).
                    const bool cameraCut=spectator.commit(std::min(raceGrid.count(),opponents.count()+1),
                        selectedAutoRace&&!raceGrid.finished()&&!results.active()&&!intro.active());
                    auto* subject=K::Kart::KartObjectManager::Instance()->object(spectator.viewed);
                    if(cameraCut){
                        chaseCamera={};cameraShake.reset();shakeActionStarts=~0u;
                        boostFov=0;platformControls.resetCockpitImpact();mapDrawn=false;
                    }
                    bool cockpitHit=false;
                    for(const auto& e:raceItems->events()){
                        if(e.player==spectator.viewed&&e.effect!=mkw::ItemEffect::Ink&&
                                ((e.action>=0&&e.effect!=mkw::ItemEffect::PowStomp)||e.effect==mkw::ItemEffect::ElectricHit)){
                            cockpitHit=true;
                        }
                        if(e.effect==mkw::ItemEffect::Explosion&&e.action<0)cameraShake.blast(e.direction,vec(subject->pos()));
                        // POW stomps shake the user's and the targets' cameras (0x807d9b10 -> 0x8058a778).
                        if(e.effect==mkw::ItemEffect::PowStomp&&e.player==spectator.viewed&&e.frames>=1&&e.frames<=3)cameraShake.trigger(mkw::CameraShakePow1+e.frames-1,1.f);
                        if(e.effect==mkw::ItemEffect::LightningFlash)lightningFlash.start();
                    }
                    platformControls.stepCockpitImpact(cockpitHit);
                    lightningFlash.step();
                    // The POW hit itself (action 11 start, 0x80563ce4) shakes the struck racer's camera.
                    {const auto* action=subject->action();
                     if(shakeActionStarts!=~0u&&action->startCount()!=shakeActionStarts&&action->lastStarted()==K::Kart::Action::UNK_11)cameraShake.trigger(mkw::CameraShakePow1+2,1.f);
                     shakeActionStarts=action->startCount();}
                    cameraShake.step();
                    // Kinoko's camera runs last in the scene step; the presentation
                    // copy follows it. On the respawn frame retail re-seats the camera
                    // (RaceCamera::OnRespawn) before that frame's update.
                    const bool respawnStart=kart->status().onBit(K::Kart::eStatus::InRespawn)&&!flow.respawn;
                    if(respawnStart)K::Render::KartCamera::Instance()->onRespawn();
                    if(cameraCut||(subject->status().onBit(K::Kart::eStatus::InRespawn)&&!cameraInput.inRespawn))
                        chaseCamera.init(*subject);
                    chaseCamera.calc(*subject);
                    const bool superFlight=mkw::driverSuperFlight(subject->status().onBit(K::Kart::eStatus::InCannon),
                        subject->isBike(),unsigned(K::System::RaceConfig::Instance()->raceScenario().players[spectator.viewed].vehicle));
                    const bool cockpitSpinSuppressed=cameraDirector->firstPersonActive()||
                        (cockpitRequested(race->stage())&&
                         !platformControls.cockpitInterrupted(subject->status().onBit(K::Kart::eStatus::InAction)));
                    const bool seated=cameraDirector->firstPersonHideHead()&&!superFlight;
                    vehicleAnimation.step(*kart,!spectator.viewed&&seated,!spectator.viewed&&cockpitSpinSuppressed);
                    opponents.stageViewer(spectator.viewed,seated,cockpitSpinSuppressed);
                    if(standardGliders.ready()){
                        using St=K::Kart::eStatus;
                        for(unsigned i=0;i<raceGrid.count()&&i<12;++i){
                            const auto* racer=K::Kart::KartObjectManager::Instance()->object(i);
                            const bool flying=racer->status().onBit(St::InCannon)&&
                                !racer->move()->antiGravity()&&!raceItems->hud(i).bullet;
                            standardGliders.step(i,flying,racer->state()->stickX(),std::fabs(racer->move()->speedRatio()));
                        }
                    }
                    const auto loopFrame=fillCameraInput(cameraInput);
                    adaptiveShadow.setStaticFallback(shadowRacing&&loopFrame.weight>0.f);
                    if(battleMode)cameraInput.finished=battleTicks>=balloonBattle.durationTicks();
                    if(cameraInput.finished&&cinema.shot){cinema.reset();mapDrawn=false;}
                    if(cameraCut)cameraDirector->retarget(cameraInput);
                    cameraDirector->step(cameraInput,cinema.consume());
                    opponents.setCockpitViewer(cameraDirector->firstPersonHideHead()?spectator.viewed:0);
                    // Race-flow events for presentation subscribers (audio).
                    const unsigned stage=unsigned(race->stage());
                    if(battleMode&&stage>=2&&!results.active()&&battleTicks<balloonBattle.durationTicks())++battleTicks;
                    const bool roundFinished=battleMode?battleTicks>=balloonBattle.durationTicks():cameraInput.finished;
                    if(selectedRaceMode==0){
                        const auto& body=kart->collisionData();
                        const bool wall=(body.bWall||body.bWall3)&&!body.bInvisibleWallOnly;
                        gpTelemetry.wallStep(stage>=2,kart->status().onBit(K::Kart::eStatus::BeforeRespawn),
                            mkw::countedWallContact(wall,uint8_t(body.closestWallFlags),uint8_t(body.closestWallSettings)),
                            mkw::length(vec(kart->dynamics()->velocity())),kart->move()->gpWallPenaltyAllowed());
                        gpTelemetry.step(stage>=2,cameraInput.finished,raceGrid.rank()==1,respawnStart,
                            kart->move()->startEffectDuration()>0,raceItems->successfulHits(0),kart->move()->miniTurboSerial(),
                            kart->move()->offroadFrameSerial(),kart->move()->objectDamageSerial(),raceGrid.ai().gpRankBonus(0));
                        if(cameraInput.finished&&!flow.finished&&vsSet.race>=1&&vsSet.race<=4){
                            vsSet.performance[vsSet.race-1]=gpTelemetry.data();
                            vsSet.performanceCaptured[vsSet.race-1]=true;
                            vsSet.performanceCourses[vsSet.race-1]=unsigned(Courses[courseChoice].id);
                        }
                    }
                    if(flow.preview&&!intro.active())raceEvents.emit(mkw::RaceEvent::PreviewEnd,physicsSteps);
                    if(flow.stage==0&&stage>=1)raceEvents.emit(mkw::RaceEvent::Countdown,physicsSteps);
                    if(flow.stage<=1&&stage>=2)raceEvents.emit(mkw::RaceEvent::Start,physicsSteps);
                    const bool localFall=kart->status().onBit(K::Kart::eStatus::BeforeRespawn);
                    if(localFall&&!flow.fall)raceEvents.emit(mkw::RaceEvent::Fall,physicsSteps,kart->collide()->oobCameraRequest());
                    if(respawnStart)raceEvents.emit(mkw::RaceEvent::Respawn,physicsSteps);
                    if(roundFinished&&!flow.finished){
                        if(battleMode){
                            std::array<K::u8,12> order{};for(unsigned i=0;i<raceGrid.count();++i)order[i]=K::u8(i);
                            std::stable_sort(order.begin(),order.begin()+raceGrid.count(),[](unsigned a,unsigned b){return battleRank(a)<battleRank(b);});
                            race->endBattle(order);
                        }
                        raceEvents.emit(mkw::RaceEvent::Finish,physicsSteps,int(battleMode?battleRank(0):raceGrid.rank()));results.finish(timeTrial);
                        if(!qaMode&&!replay&&selectedRaceMode<=2){
                            // Catalog choice -> original vehicle ID (type * 3 + weight).
                            constexpr unsigned vehicleTypes[]={0,1,2,6,7,8,3,4,5,9,10,11};
                            const unsigned vehicle=vehicleChoice<12?selectedVehicle().vehicle:36;
                            if(activeRecords.finish(selectedRaceMode,driverChoice,vehicle,courseChoice,raceGrid.rank())){
                                licenseSaves[activeLicense].records=activeRecords;
                                raceSavePending=true;
                            }
                        }
                        if(timeTrial&&courseChoice<bestTimes.size()){
                            const auto& t=race->player(0).raceTimer();const uint32_t ms=uint32_t(t.min)*60000u+uint32_t(t.sec)*1000u+uint32_t(t.mil);
                            if(ms&&(!bestTimes[courseChoice]||ms<bestTimes[courseChoice])){bestTimes[courseChoice]=ms;licenseSaves[activeLicense].times=bestTimes;menu.licenseBestTimes[activeLicense]=bestTimes;raceSavePending=true;}
                        }
                    }
                    {
                        using Flow=mkw::RaceResultsFlow;
                        const auto phase=results.phase();
                        const bool autoWaiting=phase==mkw::RaceFlowPhase::Update||phase==mkw::RaceFlowPhase::Total||phase==mkw::RaceFlowPhase::Menu;
                        if(menu.autoRace&&!autoResultsManual&&autoAdvance.step(unsigned(phase),autoWaiting)){
                            if(phase==mkw::RaceFlowPhase::Menu){menu.cursor=0;results.setCursor(0);resultsInput.accept=true;}
                            else resultsInput.advance=true;
                        }
                        const uint32_t events=results.step(resultsInput);resultsInput={};
                        if(events&Flow::EventFill)fillResults();
                        if(events&Flow::EventResultsShown)raceEvents.emit(mkw::RaceEvent::ResultsShown,physicsSteps,int(vsSet.race));
                        if(events&Flow::EventTotalsShown){
                            raceEvents.emit(mkw::RaceEvent::TotalsShown,physicsSteps,int(vsSet.race));
                            // Commit the completed cup when final standings become
                            // available, without waiting for entry into the ceremony.
                            if(results.finalRace()&&selectedRaceMode==0&&!qaMode&&!replay){
                                for(unsigned place=0;place<results.rowCount();++place){
                                    const auto& row=results.row(place);if(!row.human)continue;
                                    const auto grade=mkw::gpCupGrade(vsSet.performance,vsSet.performanceCaptured,vsSet.performanceCourses,selectedEngineClass,unsigned(row.previous)+row.gain);
                                    auto& save=licenseSaves[activeLicense];
                                    save.cupResult((selectedMirror||selected200cc)?3u:selectedEngineClass,menu.selection.course/4,place+1,grade?int(*grade):-1);
                                    menu.licenseCups[activeLicense]=save.cups;
                                    raceSavePending=true;break;
                                }
                            }
                        }
                        if(events&Flow::EventMenuShown){menu.finish(results.finalRace());raceEvents.emit(mkw::RaceEvent::MenuShown,physicsSteps,int(results.buttonCount()));}
                        if(events&Flow::EventOptionChosen){
                            mkw::SoundSystem::instance().play(mkw::snd::id::SE_RC_PAUSE_EXIT_GAME,0);
                            raceEvents.emit(mkw::RaceEvent::OptionChosen,physicsSteps,results.chosen());
                            LOGF("race end option %s (race %u/%u)",results.chosen()==0?(results.finalRace()?"Next":"Next Race"):"Quit Game",vsSet.race,raceCount());
                        }
                        if(events&Flow::EventLeave){
                            // The race has faded to black (RaceResultsFlow::Leaving).
                            // Keep full-file CRC/read/backup writes off the finish
                            // and score-count frames; commit before leaving the race.
                            raceSound.carryResultMusic();
                            if(results.finalRace()&&results.chosen()==0){
                                std::array<uint8_t,12> vehicles{};
                                const auto& scenario=K::System::RaceConfig::Instance()->raceScenario();
                                for(unsigned i=0;i<vehicles.size();++i)vehicles[i]=uint8_t(scenario.players[i].vehicle);
                                awardResults.capture(results,selectedRaceMode,menu.selection.course/4,selectedEngineClass,selectedMirror,vehicles,selected200cc);
                                awardResults.gameCubePrefix=menu.selection.gameCubePrefix;
                                awardResults.switchPrefixNS=menu.selection.switchPrefixNS;
                                awardResults.arcadePrefixARC=menu.selection.arcadePrefixARC;
                                if(driverChoice>=24)awardResults.raceMii=selectedRaceMii;
                                awardResults.coinRunners=coinRunnersMode;
                                awardResults.performance=vsSet.performance;awardResults.performanceCaptured=vsSet.performanceCaptured;
                                awardResults.calculateGrade(vsSet.performanceCourses);
                                awardPending=mkw::hasAwardScene(awardResults);
                            }
                            sectionFadeIn=true;
                            vsSet.next=results.chosen()==0&&!results.finalRace();
                            if(menu.page==mkw::UiPage::Results){menu.cursor=unsigned(std::max(0,results.chosen()));nextRaceQueued=menu.input({false,false,false,false,true})==mkw::UiAction::StartRace;}
                            flushRaceSave(nextRaceQueued?mkw::LoadingWheel::CourseHandoff:mkw::LoadingWheel::Normal);
                        }
                        flowUi.step(results);
                        if(nextRaceQueued)break;
                    }
                    flow.stage=stage;flow.preview=intro.active();flow.fall=localFall;flow.respawn=kart->status().onBit(K::Kart::eStatus::InRespawn);flow.finished=roundFinished;
                    const auto view=cameraDirector->view();
                    mkw::BattleRoundResult battleOutcome;
                    if(battleMode){
                        const auto& scenario=K::System::RaceConfig::Instance()->raceScenario();
                        std::array<uint16_t,12> scores{};std::array<mkw::RaceTeam,12> teams{};
                        for(unsigned i=0;i<raceGrid.count();++i){scores[i]=uint16_t(battleScore(i));teams[i]=mkw::RaceTeam(scenario.players[i].team);}
                        battleOutcome=mkw::battleRoundResult(scores,teams,raceGrid.count());
                        raceHud.setBattleView({true,unsigned(teams[0]),scores[0],battleOutcome.points[0],battleOutcome.points[1]},physicsSteps);
                    }
                    raceHud.stepWorld(*raceItems,mkw::normalized(view.eye-view.target,{0,0,1}),stage>=1,
                                      &standardGliders.flight(0),std::fabs(kart->move()->speedRatio()));

                    {
                        // Read-only presentation: reuse existing item events, native timers,
                        // and the HUD's own cloud / chase animation. No extra world queries.
                        using St=K::Kart::eStatus;using BT=K::Kart::KartBoost::Type;
                        const auto& st=kart->status();const auto& h=raceItems->hud(0);
                        mkw::led::Input led;led.level=menu.selection.ledMode;led.brightness=menu.selection.ledBrightness;
                        led.active=stage>=1&&!roundFinished&&!intro.active();
                        led.startSignal=stage==1&&race->timer()>=60?std::min<unsigned>((race->timer()-60)/60+1,3u):stage>=2&&race->timer()<300?4u:0u;
                        led.burnout=st.onBit(St::Burnout);
                        led.star=st.onBit(St::Star);led.mega=st.onBit(St::Mega);led.bullet=bool(h.bullet);
                        led.golden=bool(h.golden);led.mushroom=st.onBit(St::MushroomBoost);
                        // NotificationLed waits for the matching committed boost sound.
                        led.boostVisible=true;
                        led.boost=unsigned(std::max(0,int(kart->move()->boostRemaining(BT::MushroomAndBoostPanel))));
                        led.ramp=st.onBit(St::RampBoost)?kart->move()->rampBoostRemaining():0;
                        led.miniTurboSerial=kart->move()->miniTurboSerial();led.drift=unsigned(kart->move()->driftState());
                        led.cloud=bool(h.cloud);led.cloudLit=raceHud.notificationCloudLit();
                        led.warning=raceHud.notificationWarning(led.warningLit);
                        led.warningLit=mkw::SoundSystem::instance().warningLedPulse();
                        led.warning=led.warning||led.warningLit;
                        led.rainbow=stage>=2&&!battleMode&&Courses[courseChoice].id==K::Course::Rainbow_Road&&raceGrid.lap()>=unsigned(race->lapCount());
                        const auto* action=kart->action();
                        notificationLed.step(led,*raceItems,action->startCount(),int(action->lastStarted()),action->lastAttacker());
                    }
                    // QA heartbeat: a freeze shows as the last line written.
                    if(kQa&&physicsSteps%300==0){const auto& hi=raceItems->hud(0);LOGF("hb step=%u stage=%u lap=%u rank=%u finished=%d item=%d",physicsSteps,stage,raceGrid.lap(),raceGrid.rank(),int(raceGrid.finished()),int(hi.item));}
                    mkw::LakituInput jugem;
                    jugem.kart=kart;jugem.stage=stage;jugem.timer=race->timer();jugem.lap=raceGrid.lap();jugem.lapCount=race->lapCount();
                    jugem.introHeld=intro.active();jugem.finished=raceGrid.finished();jugem.cameraForward=view.target-view.eye;
                    lakitu.step(jugem);
                    // A single per-tick sample drives both the existing kart effect
                    // and the audio cue. Original Psea/pocha logic remains intact.
                    const char* waterContent=Courses[courseChoice].content;
                    const bool originalWaterCourse=mkw::feedback14OriginalCourse(waterContent);
                    // The accepted DX8.1 Alt keeps its native water behavior.
                    const bool lagoonWater=!std::strcmp(waterContent,"rd_dx_106_0");
                    const bool rearWheelWater = !std::strcmp(waterContent, "rd_dx_10_1");
                    const float waterDepth=mkw::feedback14WaterDepth(waterContent);
                    const auto* waterDirector=K::Field::ObjectDirector::Instance();
                    const bool hasNativeSea=waterDirector&&waterDirector->psea();
                    feedbackPochaHeights.clear();
                    if(!originalWaterCourse&&!lagoonWater)if(const auto* map=K::System::CourseMap::Instance())
                        for(uint16_t j=0;j<map->getGeoObjCount();++j){const auto* obj=map->getGeoObj(j);if(obj->id()==7&&(obj->presenceFlag()&1))feedbackPochaHeights.push_back(obj->pos().y);}
                    for(unsigned i=0;i<std::min<unsigned>(raceGrid.count(),feedbackWater.size());++i){
                        const auto* racer=K::Kart::KartObjectManager::Instance()->object(i);
                        const auto p=racer->pos();float h=0;
                        bool nativeWet=!originalWaterCourse&&!lagoonWater&&hasNativeSea&&racer->status().onBit(K::Kart::eStatus::Diving);
                        if(nativeWet)h=-waterDirector->distAboveRisingWater(0);
                        bool visual = false;
                        if(rearWheelWater){
                            if(!nativeWet){
                                const unsigned tireCount = racer->tireCount();
                                const unsigned rearCount = racer->isBike() ? 1 : 2;
                                for(unsigned wheel = tireCount - rearCount; wheel < tireCount; ++wheel){
                                    const auto& edge = racer->wheelEdgePos(wheel);
                                    float surface = 0.f;
                                    if(!waterSurface.below(edge.x, edge.y, edge.z, surface, waterDepth))continue;

                                    // Reuse this result for the pocha test and the visual fallback.
                                    const bool matchesPocha = std::any_of(feedbackPochaHeights.begin(),
                                        feedbackPochaHeights.end(), [&](float height){
                                            return edge.y < height && std::fabs(surface - height) <= 256.f;
                                        });
                                    if(matchesPocha){
                                        nativeWet = true;
                                        visual = false;
                                        h = surface;
                                        break;
                                    }
                                    if(!visual){
                                        visual = true;
                                        h = surface;
                                    }
                                }
                            }
                        }else{
                            if(!nativeWet&&!feedbackPochaHeights.empty()){
                                const unsigned count=racer->tireCount();
                                const auto left=racer->wheelEdgePos(racer->isBike()?1:count-2),right=racer->wheelEdgePos(count-1);
                                for(float height:feedbackPochaHeights)
                                    if(waterSurface.belowPocha(left.x,left.y,left.z,height,h,waterDepth)||waterSurface.belowPocha(right.x,right.y,right.z,height,h,waterDepth)){
                                        nativeWet=true;break;
                                    }
                            }
                            visual=!originalWaterCourse&&!nativeWet&&(std::strcmp(waterContent,"rd_dx_84_0")?waterSurface.below(p.x,p.y,p.z,h,waterDepth):mkw::feedback14VisualWater(waterContent,p.x,p.y,p.z,h));
                            // Shallow authored surfaces can cover the wheels while
                            // the kart origin stays above the water top.
                            if(!visual&&!nativeWet&&!originalWaterCourse&&!lagoonWater){
                                const unsigned count=racer->tireCount();
                                const auto left=racer->wheelEdgePos(racer->isBike()?1:count-2),right=racer->wheelEdgePos(count-1);
                                visual=waterSurface.below(left.x,left.y,left.z,h,waterDepth)||waterSurface.below(right.x,right.y,right.z,h,waterDepth);
                            }
                        }
                        // Sample immersion at the current pose, including the
                        // start grid and the target of a Lakitu rescue.
                        using WaterStatus=K::Kart::eStatus;
                        const auto& racerStatus=racer->status();
                        const bool displaced=racerStatus.onBit(WaterStatus::BeforeRespawn,
                            WaterStatus::TriggerRespawn,WaterStatus::InCannon);
                        if(waterPropellers.ready()&&!displaced&&!raceItems->hud(i).bullet){
                            float top=p.y;
                            for(unsigned tire=0;tire<racer->tireCount();++tire)
                                top=std::max(top,2.f*racer->wheelPos(tire).y-racer->wheelEdgePos(tire).y);
                            const bool nativeDeep=hasNativeSea&&-waterDirector->distAboveRisingWater(0)>top;
                            float surface=0.f;
                            // A thin lower layer used for tire FX must not mask
                            // the real WaterDive surface above the whole kart.
                            const bool authoredDeep=!nativeDeep&&
                                waterSurface.below(p.x,p.y,p.z,surface,waterDepth,false,top);
                            waterPropellers.step(i,nativeDeep||authoredDeep,false);
                        }else waterPropellers.step(i,false,true);
                        const bool wet=nativeWet||visual;
                        feedbackWater[i]=visual;feedbackNativeWater[i]=nativeWet;feedbackWaterHeight[i]=h;
                        feedbackWaterEntry[i]=feedbackWaterEdges[i].update(wet)&&!racer->status().onBit(K::Kart::eStatus::BeforeRespawn);
                        if(feedbackWaterEntry[i])mkw::feedback14WaterEntryBurst(raceEffects,i,vec(p),vec(racer->velocity()),h,racer->scale().y);
                    }
                    {
                        // Race audio state (RaceRSARPlayer::Calc order: after the race step).
                        const auto& me=race->player(0);using St=K::Kart::eStatus;
                        const auto& st=subject->status();
                        mkw::RaceSound::Frame audio;audio.stage=stage;audio.timer=race->timer();audio.currentLap=me.currentLap();
                        audio.battlePointCues=raceHud.takeBattleCues();
                        if(battleMode)audio.battleResultKind=uint8_t(battleOutcome.kind(mkw::RaceTeam(K::System::RaceConfig::Instance()->raceScenario().players[0].team),battleScore(0)));
                        audio.resultPointsChanged=results.pointsChanged();
                        audio.resultSlideSound=results.slideSound();
                        audio.finished=roundFinished;audio.rank=battleMode?battleRank(0):me.finishOrder()?me.finishOrder():raceGrid.rank();
                        audio.viewed=spectator.viewed;
                        audio.star=st.onBit(St::Star);audio.mega=st.onBit(St::Mega);audio.shocked=st.onBit(St::Shocked);
                        audio.introShot=intro.active()?intro.shot():-1;audio.hudRank=fullRace&&!battleMode&&!intro.active()?raceGrid.rank():0;
                        const uint16_t coinCues=coinBattle.takeCues(),coinArrivalCues=coinBattle.takeArrivalCues();
                        if(raceSound.active()){
                            const mkw::Vec3 eye=intro.active()?introMotion.at(intro.frame()).eye:view.eye,look=intro.active()?introMotion.at(intro.frame()).target:view.target;
                            actors.traceObjects=menuProfile->enabled();
                            mkw::fillRaceAudioFrame(actors,{eye.x,eye.y,eye.z},{look.x,look.y,look.z});
                            const auto up=intro.active()?mkw::Vec3{0,1,0}:view.up;actors.up={up.x,up.y,up.z};
                            for(unsigned i=0;i<std::min<unsigned>(raceGrid.count(),feedbackWaterEntry.size());++i)if(feedbackWaterEntry[i])actors.kart[i].cues|=mkw::cue::WaterSplash;
                            actors.chaseWarning=raceHud.chaseWarningAudio(actors.chasePan,actors.chaseRate);
                            if(driverChoice>=24)actors.kart[0].miiVoice=selectedMiiVoice;
                            mkw::fillRaceAudioItems(actors,*raceItems);mkw::fillRaceAudioObjects(actors);balloonRuntime.fillAudio(actors);
                            if(jumpAction)actors.kart[0].cues|=mkw::cue::JumpAction;
                            for(unsigned i=0;i<raceGrid.count();++i)if(coinCues&(1u<<i))actors.kart[i].cues|=mkw::cue::CoinGet;
                            for(unsigned i=0;i<raceGrid.count();++i)actors.kart[i].coinArrival|=bool(coinArrivalCues&(1u<<i));
                            actors.lakituSound=lakitu.soundLoop();const mkw::Vec3 jp=lakitu.position();actors.lakituPosition={jp.x,jp.y,jp.z};
                        }else{
                            for(unsigned i=0;i<std::min<unsigned>(raceGrid.count(),kartContacts.size());++i)
                                K::Kart::KartObjectManager::Instance()->object(i)->move()->takeSoundCues();
                        }
                        raceSound.step(audio,&actors);
                        // The audio thread only writes a bounded SPSC queue. Disk logging stays here.
                        mkw::RaceAudioLayer::ObjectTrace ot;
                        while(raceSound.layer().takeObjectTrace(ot)) {
                            if(!menuProfile->enabled()) continue;
                            char objectLine[512];
                            snprintf(objectLine,sizeof objectLine,"object sound tick=%lu course=%u object=%x index=%u mode=%u sound=%lu initial=%u started=%u muted=%u param=%lx pos=%.1f,%.1f,%.1f listener=%.1f,%.1f,%.1f distance=%.1f ambient=%.6f pan=%.3f dropped=%lu",
                                (unsigned long)ot.tick,ot.course,ot.object,ot.index,ot.mode,(unsigned long)ot.sound,
                                ot.initial,ot.started,ot.muted,(unsigned long)ot.userParam,
                                ot.position.x,ot.position.y,ot.position.z,ot.listener.x,ot.listener.y,ot.listener.z,
                                ot.distance,ot.volume,ot.pan,(unsigned long)raceSound.layer().objectTraceDropped.load());
                            menuProfile->event(objectLine);
                        }

                        // QA: race audio counters every 600 ticks (in memory; written with the profile).
                        if(menuProfile->enabled()&&raceSound.active()&&physicsSteps%600==0){
                            const auto st=mkw::SoundSystem::instance().stats();
                            snprintf(line,sizeof line,"race sound step=%u voices=%lu sounds=%lu dropped=%lu underruns=%lu missing=%lu failed=%lu audio_ms=%.3f peak_ms=%.3f cache=%lu/%lu loads=%lu evictions=%lu waves=%lu linear_free=%lu",
                                     physicsSteps,(unsigned long)st.voices,(unsigned long)st.sounds,(unsigned long)st.dropped,(unsigned long)st.underruns,(unsigned long)st.missing,(unsigned long)st.failed,st.audioMs,st.audioPeakMs,
                                     (unsigned long)st.cacheUsed,(unsigned long)st.cacheBytes,(unsigned long)st.cacheLoads,(unsigned long)st.cacheEvictions,(unsigned long)mkw::SoundSystem::instance().residentWaveBytes(),(unsigned long)linearSpaceFree());
                            menuProfile->event(line);
                            snprintf(line,sizeof line,"race sound actors frames=%lu playing=%lu last_missing=%ld/%ld/%ld",(unsigned long)raceSound.layer().framesUsed.load(),(unsigned long)raceSound.layer().actorSounds.load(),long(st.lastMissingSound),long(st.lastMissingFile),long(st.lastMissingWave));menuProfile->event(line);
                            {const auto& n=raceSound.layer().started;auto g=[&](int f){return (unsigned long)n[f].load();};using L=mkw::RaceAudioLayer;
                             snprintf(line,sizeof line,"race sound karts voices=%lu result=%lu items=%lu drift_frames=%lu road=%lu slip=%lu spark=%lu brake=%lu landing=%lu wall=%lu car=%lu hop=%lu dash=%lu dashj=%lu jumppad=%lu horn=%lu cannon=%lu effect=%lu trick=%lu other=%lu",
                                      (unsigned long)raceSound.layer().voiceStarts.load(),(unsigned long)raceSound.layer().resultVoice.load(),(unsigned long)raceSound.layer().itemSounds.load(),(unsigned long)raceSound.layer().driftFrames.load(),g(L::Road),g(L::Slip),g(L::Spark),g(L::Brake),g(L::Landing),g(L::Wall),g(L::Car),g(L::Hop),g(L::Dash),g(L::DashJ),g(L::JumpPad),g(L::Horn),g(L::Cannon),g(L::Effect),g(L::Trick),g(L::Other));menuProfile->event(line);
                             const auto& m=raceSound.layer().itemStarted;auto h=[&](int k){return (unsigned long)m[k].load();};
                             snprintf(line,sizeof line,"race sound items shot=%lu loop=%lu decide=%lu global=%lu screen=%lu cloud=%lu ambience=%lu object=%lu",h(L::QaShot),h(L::QaLoop),h(L::QaDecide),h(L::QaGlobal),h(L::QaScreen),h(L::QaCloud),h(L::QaAmbience),h(L::QaObject));menuProfile->event(line);}
                        }
                    }

                }
                double us=(svcGetSystemTick()-tick)*1000000.0/SYSCLOCK_ARM11;stepTotal+=us;stepMax=std::max(stepMax,us);physicsSteps++;accumulator-=1;
                if(autoplay&&cpuLogEvery&&fullRace){
                    // QA: full simulation tick cost (items, AI, physics) per log window.
                    static double windowTotal=0,windowMax=0;static unsigned windowSteps=0;
                    // Skip the tick that wrote the CPU log lines to the SD card.
                    if((physicsSteps-1)%cpuLogEvery!=0){windowTotal+=us;windowMax=std::max(windowMax,us);++windowSteps;}
                    if(physicsSteps%cpuLogEvery==0&&windowSteps){LOGF("QA perf step=%u mean_us=%.0f max_us=%.0f",physicsSteps,windowTotal/windowSteps,windowMax);windowTotal=windowMax=0;windowSteps=0;}
                }
                auto* kart=K::Kart::KartObjectManager::Instance()->object(0);const auto& pose=kart->pose();
                unsigned tires=kart->param()->tireCount();bool bike=kart->param()->isBike();
                // Kinoko creates front pair first, then rear pair; bikes are front/rear.
                unsigned rearLeft=bike?1:tires-2,rearRight=tires-1;
                auto left=vec(kart->tirePhysics(rearLeft)->pos()),right=vec(kart->tirePhysics(rearRight)->pos());
                // Source emitters attach to wheel centres; their authored offsets
                // position the sparks. Subtracting the tyre radius clips flares into the road.
                // Presentation observes the original boost types without altering physics.
                using BT=K::Kart::KartBoost::Type;
                const auto* boostKart=K::Kart::KartObjectManager::Instance()->object(spectator.viewed);
                float boost=boostKart->move()->boostActive(BT::MushroomAndBoostPanel)?1.f:boostKart->move()->boostActive(BT::TrickAndZipper)?.85f:(boostKart->move()->boostActive(BT::AllMt)||boostKart->status().onBit(K::Kart::eStatus::RampBoost))?.5f:0.f;
                if(effectsTest)boost=(frames>=30&&frames<60)||(frames>=280&&frames<340)?1.f:0.f;
                boostFov+=(boost*10.f-boostFov)*(boost*10.f>boostFov?.25f:.1f);maxFov=std::max(maxFov,boostFov);
                bool inTrick=kart->status().onBit(K::Kart::eStatus::InATrick,K::Kart::eStatus::ZipperTrick);
                const bool trickStarted=worldPress||(inTrick&&!wasTricking);
                if(trickStarted)++trickCount;
                // Driver presentation reads simulation state at exactly 60 Hz.
                mkw::DriverSignals signals;
                if(!fullRace)vehicleAnimation.step(*kart);
                if(garageTest){
                    animationPass&=vehicleAnimation.finite();
                    for(unsigned i=0;i<vehicleAnimation.wheelCount();++i)fixtureRolling|=std::fabs(vehicleAnimation.roll(i))>0.02f;
                }
                signals.bike=bike;signals.handleRelativeBike=kart->param()->stats().body==K::Kart::KartParam::Stats::Body::Handle_Relative_Bike;signals.wheelie=kart->status().onBit(K::Kart::eStatus::Wheelie);
                signals.airborne=kart->status().offBit(K::Kart::eStatus::TouchingGround);
                signals.hopping=kart->status().onBit(K::Kart::eStatus::Hop);
                signals.steering=kart->inputs()->currentState().stick.x;
                signals.burnout=kart->status().onBit(K::Kart::eStatus::Burnout);
                signals.burnoutPitch=kart->move()->burnout().pitch();
                signals.inCannon=kart->status().onBit(K::Kart::eStatus::InCannon);
                signals.vehicleId=unsigned(K::System::RaceConfig::Instance()->raceScenario().players[0].vehicle);
                signals.frozenInIce=K::System::RaceConfig::Instance()->raceScenario().course==K::Course::N64_Sherbet_Land&&kart->status().onBit(K::Kart::eStatus::InRespawn,K::Kart::eStatus::AfterRespawn);
                signals.speed=kart->move()->speed();
                signals.drift=kart->status().onBit(K::Kart::eStatus::DriftManual,K::Kart::eStatus::DriftAuto)||
                    kart->move()->visualDriftState()!=K::Kart::KartMove::DriftState::NotDrifting;
                signals.driftDirection=kart->move()->visualDriftDirection();signals.boost=boost>0;signals.trick=inTrick;
                signals.hit=kart->status().onBit(K::Kart::eStatus::InAction,K::Kart::eStatus::Burnout);
                signals.finished=fullRace?raceGrid.finished():K::System::RaceManager::Instance()->stage()==K::System::RaceManager::Stage::FinishGlobal;
                if(fullRace)signals.finishType=mkw::driverFinishType(raceGrid.rank(),K::System::RaceConfig::Instance()->raceScenario().playerCount);
                signals.accelerating=kart->status().onBit(K::Kart::eStatus::Accelerate);signals.braking=kart->status().onBit(K::Kart::eStatus::Brake);
                signals.countdown=unsigned(K::System::RaceManager::Instance()->stage())<=1;
                if(worldPress||kart->status().onBit(K::Kart::eStatus::InATrick)){
                    signals.trickDirection=unsigned(kart->jump()->direction());
                    signals.trickSurface=unsigned(kart->jump()->variant());
                }else if(signals.trick)signals.trickDirection=unsigned(kart->inputs()->currentState().trick);
                const bool suspendDriverLook=fullRace&&!spectator.viewed&&cameraDirector->firstPersonActive();
                signals.cockpit=suspendDriverLook;
                if(fullRace){
                    mkw::driverItemSignals(signals,*raceItems,0,!suspendDriverLook);
                    if(suspendDriverLook){
                        mkw::driverObjectLookState().looks[0].reset();
                        driverCollisionLooks[0]={};
                    }else{
                        mkw::driverObjectSignals(signals,0,vec(kart->pos()),raceItems.get(),&raceHud);
                        driverCollisionLooks[0].apply(signals,driverChoice);
                    }
                }

                driverPose=driverController.step(signals,worldPress);
                if(fullRace){
                    opponents.step(physicsSteps,*raceItems,driverCollisionLooks,&raceHud);
                    for(unsigned i=0;waterPropellers.ready()&&i<raceGrid.count()&&i<12;++i){
                        const auto* pose=i?opponents.vehicleAnimation(i-1):&vehicleAnimation;
                        if(!pose)continue;
                        waterPropellers.syncWheel(i,pose->rearWheelRoll(),pose->rearWheelStep());
                        const auto* mount=i?opponents.waterPropellerMount(i-1):&playerPropellerMount;
                        if(!mount||!waterPropellers.emitting(i))continue;
                        const auto* racer=K::Kart::KartObjectManager::Instance()->object(i);
                        const float speedRatio=std::fabs(racer->move()->speed())/
                            std::max(1.f,racer->param()->stats().speed);
                        waterPropellers.emit(raceEffects,fx.speedLines,fx.propellerBubble,physicsSteps,i,pose->body(),
                            *mount,vec(racer->velocity()),speedRatio,cameraDirector->view().eye);
                    }
                }
                mkw::Vec3 stuntEye;
                float stuntPitch=0.f;
                bool followStunt=false,headEyeReady=false;
                if(driver){
                    mkw::DriverLookParameters parameters;const auto& choice=selectedVehicle();
                    const bool available=mkw::driverLookParameters(choice.character,choice.vehicle,parameters);
                    C3D_Mtx seated=vehicleAnimation.body();Mtx_Translate(&seated,0,choice.seatY,choice.seatZ,true);
                    const bool looking=!suspendDriverLook&&available&&signals.hasLookTarget&&mkw::driverLookAllowed(driverPose.clipName,
                        kart->status().onBit(K::Kart::eStatus::InATrick),kart->status().onBit(K::Kart::eStatus::OverZipper));
                    mkw::driverObjectLookAcknowledge(0,looking);
                    // USA807b84ac: source hit-state modifier for foot impulses.
                    const bool reducedFootNoise=kart->status().onBit(K::Kart::eStatus::LargeFlipHit)&&
                        kart->status().onBit(static_cast<K::Kart::eStatus>(56),K::Kart::eStatus::ZipperBoost);
                    const bool stuntClip=!std::strncmp(driverPose.clipName,"sjump_",6);
                    // Original driver states for sjump_ed and the other sjump clips.
                    const auto previous=driverPose.previousState;
                    const bool stuntBlend=driverPose.transitioning&&(previous==28||(previous>=30&&previous<=39));
                    const int driverClip=driverAnimation.find(mkw::driverVehicleClipName(driverPose.clipName,bike));
                    const bool cockpitStunt=driverClip>=0&&suspendDriverLook&&cameraInput.firstPerson&&(inTrick||stuntClip||stuntBlend);
                    driverAnimation.setCockpitStunt(cockpitStunt);
                    driverAnimation.stepLook(driverClip,driverPose.frame,physicsSteps,
                        looking,
                        signals.lookTarget,seated,true,parameters,driverPose,signals.handleRelativeBike,kart->physics()->pose()[1,0],kart->physics()->pose()[1,2],signals.lookResponse,reducedFootNoise,
                        !kart->status().onBit(K::Kart::eStatus::DisableBackwardsAccel),suspendDriverLook);
                    followStunt=cockpitStunt;
                    headEyeReady=suspendDriverLook&&(followStunt||cameraDirector->cockpitStuntWeight()>0.f)&&
                        driverAnimation.cockpitStuntEye(stuntEye,stuntPitch);
                    if(headEyeReady){
                        const auto at=Mtx_MultiplyFVec4(&seated,FVec4_New(stuntEye.x,stuntEye.y,stuntEye.z,1));
                        stuntEye={at.x,at.y,at.z};
                    }
                }
                if(fullRace)cameraDirector->followCockpitStunt(followStunt,headEyeReady?&stuntEye:nullptr,stuntPitch,cameraInput.lookBack);
                // Clip clocks observe every source tick, including the iterations
                // where no graphics are submitted.
                auto clockPart=[&](mkw::DriverAnimation* bank,PartClock& clock,bool handle){
                    int clip=partClip(bank,*kart,handle);
                    if(clip>=0&&clock.clip!=clip){clock.clip=clip;clock.start=physicsSteps;}
                };
                clockPart(bodyAnimation.get(),bodyClock,false);
                for(unsigned i=0;i<accessoryAnimations.size();++i)clockPart(accessoryAnimations[i].get(),accessoryClocks[i],i==0);
                wasTricking=inTrick;
                const unsigned driftState=effectsTest?(frames<60?0:frames<120?2:3):std::max(unsigned(kart->move()->visualDriftState()),kart->move()->chargeJumpStage());
                driftEffects.step(driftState,left,right,{pose[0,2],pose[1,2],pose[2,2]},bike?1:2,{pose[0,1],pose[1,1],pose[2,1]},kart->scale().y);
                if(fullRace){
                    const auto* viewedMove=boostKart->move();
                    raceHud.stepCockpitDrift(cameraDirector->firstPersonHideHead(),spectator.viewed?
                        std::max(unsigned(viewedMove->visualDriftState()),viewedMove->chargeJumpStage()):driftState);
                    raceHud.stepComicDrift(!intro.active()&&
                        K::System::RaceManager::Instance()->stage()==K::System::RaceManager::Stage::Race);
                }
                if(raceEffects.ready){
                    // Player 0's KartEffect emitters, attached in kart space.
                    const mkw::Vec3 kx{pose[0,0],pose[1,0],pose[2,0]},ky{pose[0,1],pose[1,1],pose[2,1]},kz{pose[0,2],pose[1,2],pose[2,2]},kp{pose[0,3],pose[1,3],pose[2,3]};
                    auto kartFrame=[&](mkw::Vec3 origin){mkw::EffectFrame f;f.origin=origin;f.x=kx;f.y=ky;f.z=kz;f.scale=kart->scale().y;return f;};
                    // Exhaust flames (rk_miniTurbo) while any boost runs, with the
                    // rk_miniTurbo1T burst on onset; pipes from kart/bikePartsDispParam.
                    const bool boosting=boost>0&&!intro.active();
                    // Each Mushroom press, including every Golden Mushroom use
                    // during an ongoing boost, replays the onset burst.
                    const uint16_t mushroomUses=fullRace?raceItems->mushroomUses(0):0;
                    const bool burst=boosting&&(!wasBoosting||mushroomUses!=lastMushroomUses||
                        kart->move()->chargeJumpLandingBoosted());lastMushroomUses=mushroomUses;
                    const unsigned vehicleId=std::min(35u,unsigned(K::System::RaceConfig::Instance()->raceScenario().players[0].vehicle));
                    const auto& exhaust=mkw::VehicleExhausts[vehicleId];
                    for(unsigned i=0;i<4;++i){
                        const bool pipe=i<exhaust.count;
                        mkw::EffectFrame f=kartFrame(kp);
                        if(pipe){
                            const float* e=exhaust.pipes[i];
                            const auto& [sp,cp,sy,cy]=mkw::exhaustTrig<true>(vehicleId,i);
                            // Pipe axes: Ry(yaw)*Rx(pitch) in kart space.
                            auto axis=[&](float x,float y,float z){const float y1=y*cp-z*sp,z1=y*sp+z*cp;return kx*(x*cy+z1*sy)+ky*y1+kz*(-x*sy+z1*cy);};
                            f.origin=mkw::pipeOrigin(kp,kx,ky,kz,vec(kart->scale()),e);f.x=axis(1,0,0);f.y=axis(0,1,0);f.z=axis(0,0,1);f.scale=kart->scale().y*exhaust.flameScale;
                            // The onset burst rides its pipe like the continuous flame.
                            raceEffects.move(8+i,f);
                            if(burst)raceEffects.restart(8+i,fx.flameBurst,f);
                        }
                        raceEffects.attach(i,fx.flame,f,pipe&&boosting);
                    }
                    wasBoosting=boosting;
                    // Bike wheelie wind trail from the rear wheel.
                    raceEffects.attach(4,fx.wheelie,kartFrame(left),(bike&&signals.wheelie)||(effectsTest&&frames>=120&&frames<180));
                    const auto chargeJumpSmoke=[](const K::Kart::KartObject& racer){
                        using St=K::Kart::eStatus;
                        return racer.move()->chargeJumping()&&racer.inputs()->currentState().drift()&&
                            racer.status().offBit(St::BeforeRespawn,St::InRespawn,St::Bullet,St::InAction,St::InCannon);
                    };
                    // Smoke and dust (KartEffect's rk_start*, rk_driftSmoke, rk_dirtSmokeA and
                    // rk_jumpSmoke* emitters), player 0 only. Startup follows the
                    // retail callback/input path; drift/off-road/landing thresholds
                    // below still need their separate original comparisons.
                    {
                        const int startSpec[3]={raceEffects.find("rk_start0"),raceEffects.find("rk_start1"),raceEffects.find("rk_start2")};
                        const int startMiss=raceEffects.find("rk_startMiss"),driftSmoke=raceEffects.find("rk_driftSmoke");
                        const auto stageNow=K::System::RaceManager::Instance()->stage();
                        const bool grounded=kart->status().onBit(K::Kart::eStatus::TouchingGround);
                        // Original simultaneous rear-wheel layers and input/duration
                        // callback. A residual charge after releasing A is not input.
                        const int startWheels=playerSmoke.start.step(K::System::RaceManager::Instance()->timer(),intro.active(),
                            stageNow==K::System::RaceManager::Stage::Countdown,kart->inputs()->currentState().accelerate(),
                            kart->collisionData(rearLeft).bFloor,kart->collisionData(rearRight).bFloor,bike,
                            kart->move()->startEffectSerial(),kart->move()->startEffectDuration(),chargeJumpSmoke(*kart));
                        static_assert(mkw::KartFxSlots::FirstFreeSlot+8<=mkw::RaceEffects::SlotCount);
                        if(startWheels!=mkw::KartStartEffects::Hold)for(unsigned wheel=0;wheel<2;++wheel)for(unsigned layer=0;layer<3;++layer)
                            raceEffects.attach(mkw::KartFxSlots::FirstFreeSlot+2+wheel*3+layer,startSpec[layer],kartFrame(vec(kart->wheelEdgePos(wheel?rearRight:rearLeft))),(startWheels&(1<<wheel))!=0);
                        // Drift tyre smoke once the drift is held on the ground.
                        const bool drifting=stageNow>=K::System::RaceManager::Stage::Race&&signals.drift&&grounded&&!bike;
                        raceEffects.attach(14,driftSmoke,kartFrame(left),drifting);
                        raceEffects.attach(15,driftSmoke,kartFrame(right),drifting);
                        // Original per-wheel floor variants select the surface category.
                        // Sand shares a previous-rear-midpoint emitter; grass/mud use
                        // independent current wheel-edge emitters, not tire centers.
                        mkw::KartSurfaceEffects::Wheel surfaceWheels[2];
                        for(unsigned w=0;w<2;++w){
                            const unsigned tire=w?rearRight:rearLeft;const auto& col=kart->collisionData(tire);
                            surfaceWheels[w]={vec(kart->wheelEdgePos(tire)),uint32_t(col.closestFloorFlags),col.closestFloorSettings,col.bFloor};
                        }
                        const unsigned surfaceCourse=unsigned(Courses[courseChoice].id);
                        const bool sandArea=surfaceCourse==14&&K::System::CourseMap::Instance()->getCurrentAreaID(-1,kart->pos(),K::System::MapdataAreaBase::Type(1))!=-1;
                        surfaceEffects[0].step(raceEffects,kartFrame(kp),surfaceWheels,surfaceCourse,bike,
                            !intro.active()&&!kart->status().onBit(K::Kart::eStatus::BeforeRespawn,K::Kart::eStatus::Bullet)&&
                            stageNow>=K::System::RaceManager::Stage::Race,driftState>=2,
                            mkw::length(vec(kart->velocity())),kart->move()->softSpeedLimit(),
                            kart->status().onBit(K::Kart::eStatus::ChargingSSMT),startWheels>0,sandArea);
                        const bool burnout=kart->status().onBit(K::Kart::eStatus::Burnout);
                        if(burnout&&!playerSmoke.burnout&&startMiss>=0)raceEffects.burst(startMiss,kartFrame(kp));
                        playerSmoke.burnout=burnout;
                        // Landing smoke uses the original floor/velocity
                        // signals in the shared racer presentation below.
                    }
                    // Retail bike +0x818: rear-wheel centre with floor-normal up
                    // and projected chassis forward, not the banked/leaning body.
                    const auto& bikeContact=kart->collisionData(rearRight);
                    auto bikeChassis=kartFrame(vec(kart->wheelPos(rearRight)));
                    bikeChassis.y=mkw::normalized(bikeContact.bFloor?vec(bikeContact.floorNrm):mkw::Vec3{0,1,0},{0,1,0});
                    bikeChassis.z=mkw::normalized(mkw::tangent(kz,bikeChassis.y),{0,0,1});
                    bikeChassis.x=mkw::normalized(mkw::cross(bikeChassis.y,bikeChassis.z),{1,0,0});
                    bikeDriftEffects.step(raceEffects,bikeChassis,driftState,kart->move()->hopStickX(),
                        kart->param()->stats().driftType==K::Kart::KartParam::Stats::DriftType::Inside_Drift_Bike,
                        kart->collisionData(rearRight).bFloor,bike&&!intro.active()&&!signals.hit);
                    auto scrapeBody=bikeChassis;scrapeBody.origin={kp.x,bikeChassis.origin.y,kp.z};
                    bikeScrapeEffects.step(raceEffects,scrapeBody,bikeChassis,driftState,kart->move()->hopStickX(),
                        kart->status().onBit(K::Kart::eStatus::DriftAuto),bikeContact.bFloor,
                        bike&&!intro.active()&&!signals.hit&&kart->param()->stats().driftType==K::Kart::KartParam::Stats::DriftType::Inside_Drift_Bike);
                    // Small light sparks: rk_driftSpark*_Chip00 parents at each rear wheel.
                    const unsigned drift=driftState;
                    if(bike&&mkw::useBikeUpperSparks(drift)){
                        // Both chip parents share the bike's single rear contact.
                        raceEffects.attach(5,fx.chip[2],kartFrame(left),true);
                        raceEffects.attach(6,fx.chip[3],kartFrame(left),true);
                    }else if(bike){
                        raceEffects.attach(5,fx.chip[4],kartFrame(left),drift>=2);
                        raceEffects.attach(6,fx.chip[5],kartFrame(left),drift>=2);
                    }else{
                        raceEffects.attach(5,fx.chip[drift>=3?2:0],kartFrame(left),drift>=2);
                        raceEffects.attach(6,fx.chip[drift>=3?3:1],kartFrame(right),drift>=2);
                    }
                    if(drift>=2){
                        raceEffects.setPurpleSpark(5,drift==4);
                        raceEffects.setPurpleSpark(6,drift==4);
                    }
                    // Trick sparkle when the driver model starts its trick animation
                    // (fn_1_18BE08 0x80697D34, with SE_VCL_JUMP_ACTION; trick_presentation.hpp).
                    // KartEffect kills and restarts rk_jumpSeikou on each trick, then sets
                    // only its translation to the kart every frame (world-aligned).
                    {
                        mkw::EffectFrame trickFrame;trickFrame.origin=vec(kart->pos());trickFrame.scale=kart->scale().y; // KartObjectProxy::getPos (0x8068fa0c)
                        raceEffects.move(12,trickFrame);
                        if((jumpAction&&!signals.hit)||(effectsTest&&frames==180))raceEffects.restart(12,fx.trick,trickFrame);
                    }
                    if(effectsTest&&frames==240){mkw::EffectFrame f;f.origin=kp+kz*300.f+ky*120.f;raceEffects.burst(fx.itemBox,f);}
                    // On-screen speed lines: ring emitter facing the camera, at the kart.
                    {
                        auto* cam=K::Render::KartCamera::Instance();
                        const mkw::Vec3 eye=fullRace?cameraDirector->view().eye:vec(cam->position()),target=fullRace?cameraDirector->view().target:vec(cam->target());
                        mkw::EffectFrame f;f.origin=target;f.z=mkw::normalized(target-eye,kz);
                        f.x=mkw::normalized(mkw::cross({0,1,0},f.z),kx);f.y=mkw::cross(f.z,f.x);
                        // KartEffect +0x5c copies InCannon (USA80690688/8c);
                        // the native camera streak path 806a11d8 also runs in flight.
                        raceEffects.attach(7,fx.speedLines,f,boosting||signals.inCannon);
                    }
                    // Shell tails (rk_kouraTailG/R/B): a world-space ribbon from each
                    // thrown shell near the camera, one point per frame.
                    if(fullRace){
                        const auto& actors=raceItems->actors();
                        // Keep ribbons attached to their actor across frames. A rain
                        // item loses its ribbon as soon as it hits the road.
                        std::array<int,16> next;next.fill(-1);
                        const auto ribbon=[&](unsigned n){
                            const auto& a=actors[n];
                            if(!a.active||a.fade||a.explosion)return -1;
                            const auto d=a.position-kp;
                            if(mkw::dot(d,d)>9000.f*9000.f)return -1;
                            using Kind=mkw::ItemKind;
                            if(a.rainPickup){
                                if(a.settled||a.velocity.y>=0)return -1;
                                if(a.kind==Kind::Star||a.kind==Kind::Bobomb)return 2;
                                if(a.kind==Kind::Banana||a.kind==Kind::GreenShell)return 0;
                                return 1;
                            }
                            return a.kind==Kind::GreenShell?0:a.kind==Kind::RedShell?1:a.kind==Kind::BlueShell?2:-1;
                        };
                        for(unsigned n=0;n<actors.size();++n){
                            if(ribbon(n)<0)continue;
                            auto prev=std::find(tailActor.begin(),tailActor.end(),int(n));
                            if(prev!=tailActor.end())next[prev-tailActor.begin()]=int(n);
                        }
                        for(unsigned n=0;n<actors.size();++n){
                            if(ribbon(n)<0||std::find(next.begin(),next.end(),int(n))!=next.end())continue;
                            auto slot=std::find(next.begin(),next.end(),-1);
                            if(slot==next.end())break;
                            *slot=int(n);
                        }
                        for(unsigned a=0;a<next.size();++a){
                            const int n=next[a];mkw::EffectFrame f;
                            int tail=-1;
                            if(n>=0){tail=fx.shellTail[ribbon(n)];f.origin=actors[n].visualPosition();}
                            if(n!=tailActor[a]||(n>=0&&!actors[n].age))raceEffects.attach(16+a,-1,f,false);
                            raceEffects.attach(16+a,tail,f,tail>=0);
                        }
                        tailActor=next;
                    }
                    // Item object effects: shell breaks at the shell's scale (RMCU 0x80689070 /
                    // 0x806890e8), the Bob-omb blast at scale 1.2 (0x80689180) and the Blue's
                    // wing burst (0x806892c0), each where the object died.
                    if(fullRace)for(const auto& e:raceItems->events()){
                        if(e.effect!=mkw::ItemEffect::Break&&!(e.effect==mkw::ItemEffect::Explosion&&e.action<0))continue;
                        if(mkw::length(e.direction-kp)>9000.f)continue;
                        const auto kind=mkw::ItemKind(e.frames);int spec=-1;float scale=e.scale;
                        if(e.effect==mkw::ItemEffect::Explosion){spec=kind==mkw::ItemKind::BlueShell?fx.blueBlast:fx.bombBlast;scale=kind==mkw::ItemKind::BlueShell?1.f:1.2f;}
                        else if(kind==mkw::ItemKind::GreenShell||kind==mkw::ItemKind::TripleGreenShell)spec=fx.shellBreak[0];
                        else if(kind==mkw::ItemKind::RedShell||kind==mkw::ItemKind::TripleRedShell)spec=fx.shellBreak[1];
                        else if((kind==mkw::ItemKind::Banana||kind==mkw::ItemKind::TripleBanana)&&scale>=.1f)spec=fx.bananaBreak;
                        if(spec>=0){mkw::EffectFrame f;f.origin=e.direction;f.scale=scale;raceEffects.burst(spec,f);}
                        // Blue OnKill (807a376c) creates its wing burst, then
                        // a blue blast object (type 23). That object's OnKill
                        // selects rk_bombBlue at the original 1.2 scale
                        // (8079d078..b4). The model core alone lacks its smoke.
                        if(e.effect==mkw::ItemEffect::Explosion&&kind==mkw::ItemKind::BlueShell){
                            mkw::EffectFrame f;f.origin=e.direction;f.scale=1.2f;raceEffects.burstBlueSmoke(fx.blueBlastSmoke,f);
                        }
                    }
                    // KartEffect power-ups for every racer: Star, Bullet, Mega, Lightning and Thunder
                    // Cloud bolts, the shocked crackle and the POW (KartItemEffects). Presentation
                    // reads of this step's kart state and item events only.
                    if(fullRace){
                        std::array<mkw::KartFxInput,mkw::KartFxSlots::MaxRacers> fxIn{};
                        const unsigned racers=std::min<unsigned>(raceGrid.count(),fxIn.size());
                        for(const auto& e:raceItems->events())if(e.player<racers){
                            if(e.effect==mkw::ItemEffect::Bolt)(e.frames?fxIn[e.player].cloudBolt:fxIn[e.player].lightningBolt)=true;
                            if(e.effect==mkw::ItemEffect::PowStomp&&e.action==1&&e.frames<=2)fxIn[e.player].powWave=true;
                        }
                        for(const auto& e:raceItems->sounds())if(e.player<racers){
                            if(e.cue==mkw::ItemSoundCue::FakeBox)(e.flag?fxIn[e.player].fakeBoxVanish:fxIn[e.player].fakeBoxHit)=true;
                            if(e.cue==mkw::ItemSoundCue::BoxBreak)fxIn[e.player].itemBoxHit=true;
                        }
                        using St=K::Kart::eStatus;
                        // The LOD runs first (0x806789bc), on the clip of the step before.
                        // Player 0 is the only local racer and the camera's kart.
                        std::array<bool,mkw::KartEffectLod::MaxKarts> local{};local[0]=true;
                        if(!kartFxLod.ready){kartFxLod.lod.reset(racers,local,mkw::KartEffectLod::VsMode,mkw::renderQuality().kartEffectScreens);kartFxLod.ready=true;}
                        kartFxLod.lod.update(0,0,local,kartFxLod.clip);
                        uint32_t calcGroups=~0u,drawGroups=~0u;
                        for(unsigned i=0;i<racers;++i){
                            const auto* racer=K::Kart::KartObjectManager::Instance()->object(i);
                            const auto& m=racer->pose();const auto& status=racer->status();const auto* action=racer->action();
                            auto& in=fxIn[i];
                            in.position=vec(racer->pos());in.right={m[0,0],m[1,0],m[2,0]};in.up={m[0,1],m[1,1],m[2,1]};in.forward={m[0,2],m[1,2],m[2,2]};
                            in.scale=racer->scale().y;in.initialY=racer->bsp().initialYPos;in.bulletOffset=mkw::BulletModelHeight-in.initialY;
                            in.star=status.onBit(St::Star);in.mega=status.onBit(St::Mega);in.bullet=status.onBit(St::Bullet);
                            in.shocked=status.onBit(St::Shocked);in.beforeRespawn=status.onBit(St::BeforeRespawn);
                            in.hasRainbowEntry=raceEffects.find("rk_entry")>=0;
                            in.action=int(action->currentAction());in.actionFrame=action->frame();in.powDodged=action->powDodged();in.powPending=action->powPending();
                            in.spinSerial=action->spinStartCount();in.spinRotations=action->spinRotations();in.spinLeft=action->spinLeft();
                            in.crashSerial=action->crashStartCount();
                            // Slipstream: the draft and boost bits, the effect matrix and scale
                            // inputs, and this step's wall and bush contacts (Effects::Player).
                            const auto* move=racer->move();
                            in.spinBoost=move->spinBoostSpinning();
                            in.drafting=move->slipstreamCharging();in.slipBoost=move->slipstreamBoost();in.inAction=status.onBit(St::InAction);
                            in.velocity=vec(racer->velocity());in.kartScale=vec(racer->scale());
                            in.baseSpeed=racer->param()->stats().speed;
                            // Original CPU drivers have no node callback; keep
                            // their pose fallback. The local callback's cached
                            // world root follows current physics + prediction.
                            if(i==0)in.hasFakeBoxDriverOrigin=driverEffectAnchor.predict(in.position,in.velocity,in.fakeBoxDriverOrigin);
                            const auto* objectDirector=K::Field::ObjectDirector::Instance();
                            in.hasSea=objectDirector&&objectDirector->psea();in.diving=status.onBit(St::Diving);
                            // Static water uses the original pocha GOBJ height table,
                            // not Psea's moving surface (e.g. Toad's Factory).
                            const int pochaSlot=racer->collide()->oobWaterHeightSlot();
                            if(in.beforeRespawn&&pochaSlot>=0){
                                const auto* map=K::System::CourseMap::Instance();
                                for(uint16_t j=0;j<map->getGeoObjCount();++j){
                                    const auto* object=map->getGeoObj(j);
                                    if(object->id()!=7||!(object->presenceFlag()&1))continue;
                                    in.hasPocha=true;
                                    if(object->setting(0)==pochaSlot)in.pochaHeight=object->pos().y;
                                }
                            }
                            const int lavaSlot=racer->collide()->oobLavaHeightSlot();
                            if(in.beforeRespawn&&!lavaBeforeRespawn[i]&&lavaSlot>=0){
                                const auto* map=K::System::CourseMap::Instance();
                                bool hasLava=false;float height=-60000.f;
                                for(uint16_t j=0;j<map->getGeoObjCount();++j){
                                    const auto* object=map->getGeoObj(j);
                                    if(!(object->presenceFlag()&1))continue;
                                    if(object->id()==17)hasLava=true;
                                    // Retail shares the pocha height table across water/lava/forest.
                                    if((object->id()==7||object->id()==17||object->id()==19)&&object->setting(0)==lavaSlot)height=object->pos().y;
                                }
                                if(hasLava){
                                    mkw::EffectFrame f;f.origin=in.position+in.velocity;f.origin.y=height;f.scale=in.scale;
                                    raceEffects.burst(raceEffects.find(i==0?"rk_pochaYogan":"rk_pochaYoganS"),f);
                                    courseObjects.triggerLavaSplash(i,f.origin,f.scale,physicsSteps);
                                }
                            }
                            lavaBeforeRespawn[i]=in.beforeRespawn;
                            in.bike=racer->isBike();in.groundStart=status.onBit(St::GroundStart);in.hardLanding=status.onBit(St::HardLanding);in.jumpPad=status.onBit(St::JumpPad);
                            in.chargingSSMT=status.onBit(St::ChargingSSMT);
                            in.countdownAccelerate=K::System::RaceManager::Instance()->stage()==K::System::RaceManager::Stage::Countdown&&racer->inputs()->currentState().accelerate();
                            const unsigned wheelCount=racer->tireCount(),rearL=in.bike?1:wheelCount-2,rearR=wheelCount-1;
                            in.waterRear[0]=vec(racer->wheelEdgePos(rearL));in.waterRear[1]=vec(racer->wheelEdgePos(rearR));
                            in.cockpitWater=i==spectator.viewed&&cameraDirector->firstPersonHideHead();
                            in.frontWaterSpray=in.cockpitWater&&!K::Render::KartCamera::Instance()->lookingBack();
                            in.singleFrontWheel=in.bike||wheelCount==3;
                            if(in.cockpitWater){
                                const auto& view=cameraDirector->view();
                                const auto forward=mkw::normalized(view.target-view.eye,in.forward);
                                in.cameraBubbleOrigin=view.eye+forward*160.f;
                            }
                            in.waterBaseSpeed=racer->param()->stats().speed;
                            for(unsigned w=0;w<2;++w){
                                const auto& c=racer->collisionData(w?rearR:rearL);
                                const bool rearWet=mkw::movingWaterParticles(c.bFloor,uint32_t(c.closestFloorFlags),unsigned(c.closestFloorSettings));
                                in.waterKcl|=rearWet;
                                in.waterWheelKcl[w]=rearWet;
                                if(in.frontWaterSpray){
                                    const unsigned front=in.singleFrontWheel?0:w;
                                    const auto& f=racer->collisionData(front);
                                    in.waterFront[w]=vec(racer->wheelEdgePos(front));
                                    in.waterWheelKcl[w]=mkw::movingWaterParticles(f.bFloor,uint32_t(f.closestFloorFlags),unsigned(f.closestFloorSettings));
                                }
                            }
                            if(in.hasSea){
                                in.seaHeight=-objectDirector->distAboveRisingWater(0);
                                // 8058ab84: position.y + pose(1,1) * 100 * stats+0x168.
                                // Stats+0x168 is kclRot[30], not the BSP ride height.
                                in.waterBodyHeight=in.position.y+in.up.y*100.f*racer->param()->stats().kclRot[30];
                                in.waterRearHeight=std::min(in.waterRear[0].y,in.waterRear[1].y);
                                // UpdateValues +0x2f: bottom probe is initialY
                                // below the kart, plus the original 50-unit offset.
                                in.waterDeep=in.position.y-in.initialY+50.f<in.seaHeight;
                            }
                            // RD's submerged roads retain Wii physics. The authored pocha
                            // plane also drives wheel presentation without setting Diving
                            // or enabling Psea's drowning/drag behavior.
                            in.underwaterWheels=(in.hasSea&&in.diving)||feedbackNativeWater[i];
                            // Pocha is a local respawn/splash object, not an unbounded sea.
                            // Native Psea/Diving and wheel KCL own original-course water;
                            // custom drivable water uses the bounded mesh sample above.
                            if(feedbackWater[i]){
                                in.visualWater=true;in.underwaterWheels=true;in.seaHeight=feedbackWaterHeight[i];
                                in.waterBodyHeight=in.position.y+in.up.y*100.f*racer->param()->stats().kclRot[30];
                                in.waterRearHeight=std::min(in.waterRear[0].y,in.waterRear[1].y);
                                in.waterDeep=in.position.y-in.initialY+50.f<in.seaHeight;
                            }
                            in.waterEntry=feedbackWaterEntry[i];
                            in.waterDeep|=in.waterKcl;
                            in.pressed=in.action==14||status.onBit(St::Crushed);
                            const auto& body=racer->collisionData();
                            const bool wall=(body.bWall||body.bWall3)&&!body.bInvisibleWallOnly;
                            in.wallHit=mkw::countedWallContact(wall,uint8_t(body.closestWallFlags),uint8_t(body.closestWallSettings));
                            in.bushHit=mkw::bushContact(wall,uint8_t(body.closestWallFlags),uint8_t(body.closestWallSettings));
                            in.speedRatio=move->speedRatioCapped();
                            in.kartContact=kartContacts[i].bumpedBy!=0;in.contact=vec(kartContacts[i].contact);
                            in.objectHit=kartContacts[i].objectHit;in.objectContact=vec(kartContacts[i].objectContact);
                            in.poihanaThrow=kartContacts[i].poihanaThrow;
                            for(unsigned j=0;j<racers;++j)if(kartContacts[i].bumpedBy&(1u<<j))
                                in.otherContactFast|=K::Kart::KartObjectManager::Instance()->object(j)->velocity().length()>30.f;
                            kartFxSlots.select(i,i==0);kartFx[i].step(in,kartFxSlots,kartFxLod.lod.lod(i));
                            mkw::EffectFrame landingFrame;landingFrame.origin=in.position;landingFrame.x=in.right;landingFrame.y=in.up;landingFrame.z=in.forward;landingFrame.scale=in.scale;
                            landingEffects.step(raceEffects,i,i==0,landingFrame,(in.waterRear[0]+in.waterRear[1])*.5f,intro.active(),
                                in.beforeRespawn||in.bullet,kartFxLod.lod.lod(i),in.bike,in.groundStart,in.hardLanding,
                                status.onBit(St::DriftManual),in.jumpPad,in.waterKcl||in.diving,status.onBit(St::Wheelie),status.onBit(St::AllWheelsCollision));
                            wheelSpinEffects.step(raceEffects,i,landingFrame,vec(racer->wheelPos(rearL)),vec(racer->wheelPos(rearR)),
                                in.bike,status.onBit(St::ChargingSSMT),move->ssmtCharged(),status.onBit(St::StickLeft)?-1:status.onBit(St::StickRight)?1:0,
                                racer->collisionData(rearL).bFloor,racer->collisionData(rearR).bFloor,
                                intro.active(),in.beforeRespawn||in.bullet,
                                K::System::RaceConfig::Instance()->raceScenario().players[i].type==K::System::RaceConfig::Player::Type::Ghost,
                                kartFxLod.lod.lod(i));
                            brakeEffects.step(raceEffects,i,landingFrame,vec(racer->wheelPos(rearR)),
                                in.bike,i==0,K::System::RaceConfig::Instance()->raceScenario().players[i].type==K::System::RaceConfig::Player::Type::Ghost,
                                status.onBit(St::Brake),status.onBit(St::Accelerate),unsigned(move->driftState()),status.onBit(St::DriftAuto),
                                racer->speed(),racer->collisionData(rearR).bFloor,intro.active(),in.beforeRespawn||in.bullet,kartFxLod.lod.lod(i));
                            if(i){
                                const bool bike=racer->isBike();const unsigned wheels=racer->tireCount();
                                const unsigned l=bike?1:wheels-2,r=wheels-1;
                                mkw::EffectFrame frame;frame.origin=in.position;frame.x=in.right;frame.y=in.up;frame.z=in.forward;frame.scale=in.scale;
                                remoteSmoke.step(raceEffects,i,frame,vec(racer->wheelEdgePos(l)),vec(racer->wheelEdgePos(r)),
                                    K::System::RaceManager::Instance()->timer(),intro.active(),
                                    K::System::RaceManager::Instance()->stage()==K::System::RaceManager::Stage::Countdown,
                                    racer->inputs()->currentState().accelerate(),racer->collisionData(l).bFloor,racer->collisionData(r).bFloor,
                                    bike,status.onBit(St::Burnout),in.beforeRespawn||in.bullet,
                                    move->startEffectSerial(),move->startEffectDuration(),kartFxLod.lod.lod(i),
                                    chargeJumpSmoke(*racer)&&
                                    K::System::RaceConfig::Instance()->raceScenario().players[i].type!=K::System::RaceConfig::Player::Type::Ghost);
                                mkw::KartSurfaceEffects::Wheel surfaceWheels[2];
                                for(unsigned w=0;w<2;++w){const unsigned tire=w?r:l;const auto& c=racer->collisionData(tire);
                                    surfaceWheels[w]={vec(racer->wheelEdgePos(tire)),uint32_t(c.closestFloorFlags),c.closestFloorSettings,c.bFloor};}
                                const unsigned surfaceCourse=unsigned(Courses[courseChoice].id);
                                const bool sandArea=surfaceCourse==14&&K::System::CourseMap::Instance()->getCurrentAreaID(-1,racer->pos(),K::System::MapdataAreaBase::Type(1))!=-1;
                                surfaceEffects[i].step(raceEffects,frame,surfaceWheels,surfaceCourse,bike,
                                    !intro.active()&&!in.beforeRespawn&&!in.bullet&&!kartFxLod.lod.lod(i)&&
                                    K::System::RaceManager::Instance()->stage()>=K::System::RaceManager::Stage::Race,
                                    unsigned(move->driftState())>=2,mkw::length(vec(racer->velocity())),move->softSpeedLimit(),
                                    status.onBit(St::ChargingSSMT),remoteSmoke.startActive(i),sandArea,i);
                                mkw::OpponentDrivingInput driving;
                                driving.pose=frame;driving.bodyScale=vec(racer->scale());driving.rearLeft=vec(racer->wheelPos(l));driving.rearRight=vec(racer->wheelPos(r));
                                driving.vehicle=unsigned(K::System::RaceConfig::Instance()->raceScenario().players[i].vehicle);
                                driving.bike=bike;driving.driftState=std::max(unsigned(move->visualDriftState()),move->chargeJumpStage());driving.driftDirection=move->visualDriftDirection();
                                driving.insideDrift=racer->param()->stats().driftType==K::Kart::KartParam::Stats::DriftType::Inside_Drift_Bike;
                                driving.boost=status.onBit(St::Boost,St::RampBoost);
                                driving.wheelie=status.onBit(St::Wheelie);driving.canWheelie=move->canWheelie();
                                driving.leftFloor=racer->collisionData(l).bFloor;driving.rightFloor=racer->collisionData(r).bFloor;
                                driving.preview=intro.active();driving.hidden=in.beforeRespawn||in.bullet;
                                opponentDrivingEffects.step(raceEffects,i,driving,kartFxLod.lod.lod(i));
                            }
                            // A racer's group calculates (0x80678818) and draws (0x80678aec)
                            // without +7 or with +9.
                            const bool keep=kartFx[i].keepAlive();
                            if(!kartFxLod.lod.calcs(i,keep))calcGroups&=~mkw::KartFxSlots::groupBit(i);
                            if(!kartFxLod.lod.draws(i,0,keep))drawGroups&=~mkw::KartFxSlots::groupBit(i);
                        }
                        raceEffects.setGroups(calcGroups,drawGroups);
                    }
                    if(fullRace){creatureEffects.step(raceEffects);blooperScreenEffects.step(raceEffects,raceItems->hud(0).ink,raceGrid.rank(),raceGrid.count());}
                    raceEffects.step();
                    if(fullRace)raceHud.syncComicSpins(kartFxSlots,raceGrid.count());
                    {mkw::Vec3 eye,target;presentationCamera(eye,target);raceEffects.setCamera(eye,target,presentationUp());
                     // The clip manager (0x80783344) after the camera: each racer's sphere on
                     // the presented camera, full vertical fovy, the top screen's aspect.
                     if(fullRace){
                         const auto clipCamera=mkw::EffectClipCamera::lookAt(eye,target,intro.active()?introMotion.at(intro.frame()).fov:cameraDirector->view().fov,mkw::display::Aspect,presentationUp());
                         const unsigned racers=std::min<unsigned>(raceGrid.count(),mkw::KartFxSlots::MaxRacers);
                         for(unsigned i=0;i<racers;++i)kartFxLod.clip[i]=clipCamera.clip(vec(K::Kart::KartObjectManager::Instance()->object(i)->pos()));
                         const bool forwards=!K::Render::KartCamera::Instance()->lookingBack();
                         creatureEffects.updateClip(&clipCamera,&forwards,1);
                     }}
                }
                // QA captures: present exactly on each capture tick (the remaining
                // accumulator runs next iteration), so builds compare frame for frame.
                if(autoplay&&intro.active()&&introTick%90==0)break;
                if(raceCapture&&menu.simulates()&&!intro.active()&&physicsSteps%raceCaptureEvery==0)break;
            }
            physicsMs=(svcGetSystemTick()-start)*1000.0/SYSCLOCK_ARM11;maxPhysics=std::max(maxPhysics,physicsMs);
            profiler->mark(Profile::Simulation);
            if(nextRaceQueued){profiler->end(physicsSteps,renderer,false);continue;}
            if(fullRace){
                // The 3D slider can move mid-race: the rate follows it.
                if(const unsigned ticks=raceTicksPerFrame();ticks!=presentation.ticksPerSlot())presentation.setTicksPerSlot(ticks);
                // Never stall the 60 Hz input/physics loop for a busy render
                // list. Coalesce only the presentation; next frame snapshots
                // the newest pose, inputs and original animation clocks.
                if(!renderer.canRecordFrame()||!presentation.due(physicsSteps)){profiler->end(physicsSteps,renderer,false);continue;}
            }
            animationBudget.present(physicsSteps,fullRace&&!intro.active()&&!results.active()&&!raceGrid.finished()&&!raceWarmupFrames);
            renderer.loadingFrame=raceWarmupFrames!=0;
            renderer.frameSync=!fullRace;
            auto* camera=K::Render::KartCamera::Instance();auto* cameraKart=K::Kart::KartObjectManager::Instance()->object(0);
            renderer.animationFrame=physicsSteps;
            const auto raceView=cameraDirector->view();
            const auto* viewedKart=K::Kart::KartObjectManager::Instance()->object(spectator.viewed);
            // Cockpit controls sit inside the chase camera's near plane.
            // Use the smaller plane only while looking out from the seat.
            const float nearPlane=100.f-80.f*cameraDirector->firstPersonWeight();
            renderer.setFov(intro.active()?introMotion.at(intro.frame()).fov:fullRace?raceView.fov:cameraKart->param()->camera().fov+boostFov,nearPlane,courseFarPlane);
            if(fullRace){
                auto* race=K::System::RaceManager::Instance();auto& timer=race->timerManager().currentTimer();
                uiRace.count=raceGrid.count();uiRace.milliseconds=timer.min*60000+timer.sec*1000+timer.mil;
                for(unsigned i=0;i<uiRace.count;++i){auto p=K::Kart::KartObjectManager::Instance()->object(i)->pos();uiRace.racers[i]={raceGrid.garageChoice(i)/mkw::VehiclesPerDriver,raceGrid.rank(i),raceGrid.lap(i),raceGrid.finished(i),p.x,p.z};}
                // Only pages drawn over the race compose here; a page the race is
                // leaving for (e.g. the course choice after Next Race) is loaded
                // by runMenu once the race is released.
                if(menu.retainsRaceAssets()&&!menu.simulates())mkw::composeMenu(menu,uiRace,raceQuads);
                else raceQuads.clear();
                if(results.active()||!raceQuads.empty())pauseResident.clear();
                if(pauseResident.empty()&&menuRenderer.needsPrepare(raceQuads)){renderer.waitForGpu();
                    if(!menuRenderer.prepare(raceQuads))report("FAIL race map UI asset load");}
                // Board and menu textures arrive one per frame after the finish,
                // well before the board slides in.
                if(results.active()&&!resultsReported){
                    if(flowUi.loadResultsStep(battleMode)){
                        resultsReported=true;
                        LOGF("race flow results resident bytes=%u linear_free=%lu",flowUi.resultsBytes(),(unsigned long)linearSpaceFree());
                    }else if(flowUi.resultsFailed()){resultsReported=true;report("FAIL race flow results load");}
                }
            }
            profiler->mark(Profile::UiPrepare);
            if(fullRace&&!effectsTest&&mkw::stadium::courseEnabled(unsigned(Courses[courseChoice].id),Courses[courseChoice].content)){
                if(!courseScreenBounds.empty())renderer.requestStadiumScreen(courseScreenBounds.data(),unsigned(courseScreenBounds.size()));
                else courseObjects.requestStadiumScreen(renderer);
            }
            {
                // Fog follows the camera through KMP fog areas, one retail step per simulation step.
                const unsigned steps=physicsSteps>retailFogSteps?physicsSteps-retailFogSteps:0;retailFogSteps=physicsSteps;
                const auto eye=effectsTest&&frames<60?mkw::Vec3{-15800,2700,49500}:intro.active()?introMotion.at(intro.frame()).eye:fullRace?raceView.eye:vec(camera->position());
                stepRetailFog(eye,steps);
                if(fullRace&&!effectsTest&&menu.graphics.bloom){
                    // USA805a6cc0: Bloom uses the same camera position as
                    // fog, but a fresh AREA6 query and its own .05 transition.
                    if(retailBloom.numbered){
                        mkw::Vec3 bloomEye,bloomTarget;presentationCamera(bloomEye,bloomTarget);
                        const auto* map=K::System::CourseMap::Instance();
                        const auto areaId=map?map->getCurrentAreaID(-1,K::EGG::Vector3f(bloomEye.x,bloomEye.y,bloomEye.z),K::System::MapdataAreaBase::Type(6)):-1;
                        const auto* area=areaId>=0?map->getArea(u16(areaId)):nullptr;
                        for(unsigned i=0;i<steps;++i)retailBloom.step(area?area->param(0):0);
                    }
                    if(const auto* bloom=retailBloom.value())renderer.requestBloom(*bloom);
                }
            }
            {mkw::Vec3 eye,target;presentationCamera(eye,target);
             // Stereo (docs/STEREO_3D.md): Mario Kart 7's race camera on every race
             // shot, intro and replays included. Its reference plane keeps a fixed
             // view depth, a set fraction of the kart's depth along the chase
             // camera, so the kart sits 2 to 3.5 px behind the screen in the chase view.
             if(renderer.stereoCapable()&&fullRace&&cameraInput.gliderWeight==0.f&&
                !(cameraInput.inCannon&&cameraDirector->manualViewActive())){
                 const auto& params=viewedKart->param()->camera();
                 const mkw::Vec3 chase=chaseCamera.eye(),look=chaseCamera.pivot()+mkw::Vec3{0,params.targetPosY-viewedKart->cameraDistY(),0};
                 renderer.setStereoSubject(mkw::stereo::Race,dot(vec(viewedKart->pos())-chase,mkw::normalized(look-chase)));
             }else if(renderer.stereoCapable())renderer.setStereoSubject(mkw::stereo::Race,dot(vec(viewedKart->pos())-eye,mkw::normalized(target-eye)));
             renderer.setDualScreenIntro(fullRace&&intro.active());
             renderer.begin(eye,target,presentationUp(),selectedMirror);}
            profiler->mark(Profile::Wait);
            unsigned castleScene=mkw::castleRegion::Both;
            if(fullRace&&int(Courses[courseChoice].id)==12&&!intro.active()&&!results.active()&&
               !track.empty()&&track.front()->regionIndices[0]&&track.front()->regionIndices[1]&&
               viewedKart->status().offBit(K::Kart::eStatus::BeforeRespawn,K::Kart::eStatus::InRespawn,K::Kart::eStatus::InCannon)&&
               (!fullRace||!raceItems->hud(spectator.viewed).bullet)&&
               mkw::length(renderer.cameraPosition()-vec(viewedKart->pos()))<3000.f){
                const unsigned ck=K::System::RaceManager::Instance()->player(spectator.viewed).checkpointId();
                const unsigned playerRegion=mkw::castleRegion::checkpoint(ck);
                // Original sector search uses scratch searched flags only;
                // it does not advance RaceManager or any race progress.
                // Run before presentation jobs, after all physics steps.
                float ratio=0;const auto e=renderer.cameraPosition();
                const int cameraCk=ck<58?K::System::CourseMap::Instance()->findSector({e.x,e.y,e.z},ck,ratio):-1;
                const unsigned cameraRegion=cameraCk<0?mkw::castleRegion::Both:mkw::castleRegion::checkpoint(unsigned(cameraCk));
                if(playerRegion==cameraRegion)castleScene=playerRegion;
            }
            renderer.setSceneRegion(castleScene);
            // Opponent poses build on the job worker while the course draws.
            // Player pose: clips, the driver's face and skeleton, the body and
            // accessory clips. Their banks are independent of the draws below.
            const char* playerClip="";
            auto posePlayer=[&](){
                auto presentation=driverPose;
                const char* clipName=presentation.clipName;
                clipName=mkw::driverVehicleClipName(clipName,cameraKart->param()->isBike());
                float clipFrame=presentation.frame;
                if(!std::strcmp(clipName,"jump")&&driverAnimation.find(clipName)<0){clipName="jump_st";int clip=driverAnimation.find(clipName);clipFrame=clip>=0?driverAnimation.duration(clip)-1:0;}
                if(driverAnimation.face(clipName)>=0&&(!presentation.faceName||std::strcmp(presentation.faceName,"wink"))){presentation.faceName=clipName;presentation.faceFrame=clipFrame;}
                if(effectsTest&&frames>=180){static const char* fixture[]={"sjump_a","sjump_b","sjump_c"};clipName=fixture[(frames-180)/60];clipFrame=(frames-180)%60;}
                if(animationTest){
                    unsigned local=frames%fixtureFrames,interval=garageTest?2:12;
                    unsigned index=driverAnimation.count()?std::min(local/interval,driverAnimation.count()-1):0;
                    clipName=driverAnimation.name(index);clipFrame=float(local%interval)*(driverAnimation.duration(index)-1)/float(interval-1);
                    if(garageTest&&local>=60){clipName="drive";clipFrame=15;}
                    presentation.faceName=clipName;presentation.faceFrame=clipFrame;
                    if(local==0)++checkedDrivers;
                    if(local%interval==0&&local/interval<driverAnimation.count())++checkedClips;
                }
                playerClip=clipName;
                if(driver){
                    C3D_Mtx hairWorld=vehicleAnimation.body();
                    if(!replay)Mtx_Translate(&hairWorld,0,selectedVehicle().seatY,selectedVehicle().seatZ,true);
                    driverAnimation.setBraidWorld(hairWorld);
                    driverAnimation.apply(*driver,driverAnimation.find(clipName),clipFrame,
                        animationTest?physicsSteps*6:physicsSteps,driverAnimation.face(presentation.faceName),
                        presentation.faceFrame);
                    if(animationTest){for(unsigned i=0;i<driver->vertexCount;++i){auto v=driver->vertices[i].position;animationPass&=std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}++checkedFrames;}
                }
                auto animatePart=[&](mkw::DriverAnimation* bank,mkw::Model& model,bool handle,PartClock& clock){
                    if(!bank)return;
                    int clip=partClip(bank,*cameraKart,handle);if(clip<0)return;
                    if(clock.clip!=clip){clock.clip=clip;clock.start=physicsSteps;}
                    float frame=handle&&bank->handleDriveClip()==clip?vehicleAnimation.driveFrame()*(bank->duration(clip)-1)/30.f:float(physicsSteps-clock.start);
                    bank->apply(model,clip,frame,physicsSteps);
                };
                if(vehicle&&(!fullRace||!raceItems->hud(0).bullet)){
                    vehicleAnimation.body();animatePart(bodyAnimation.get(),*vehicle,false,bodyClock);
                    for(unsigned i=0;i<accessories.size();++i)if(accessories[i])animatePart(accessoryAnimations[i].get(),*accessories[i],i==0,accessoryClocks[i]);
                }
            };
            // Course objects record first: they are drawn first.
            courseObjects.prepare(renderer,physicsSteps,renderer.cameraPosition(),raceShadowMode()==2||eventShadowFallback(),vec(cameraKart->pos()),cameraKart->scale().y);
            if(fullRace)opponents.prepare(renderer,*raceItems,vec(viewedKart->pos()),physicsSteps,
                intro.active()||results.active()||raceGrid.finished(),standardGliders.detailedOpponentBodies());
            // Snapshot the original chassis transform before the player pose
            // worker reads VehicleAnimation's lazy matrices.
            const C3D_Mtx playerShadowTransform=vehicleAnimation.body();
            const bool playerBattleVisible=cameraKart->move()->battleVisible();
            // Native soft-wall contact distinguishes an entered snow shell
            // from the supporting ground underneath; ordinary offroad wheel
            // depth is not a soft wall. Keep casting on the lower support.
            bool softTerrainContact=cameraKart->collisionData().bSoftWall;
            for(unsigned w=0;w<vehicleAnimation.wheelCount();++w)
                softTerrainContact|=cameraKart->collisionData(w).bSoftWall;
            const bool insideSoftTerrain=softTerrainContact&&
                cameraKart->status().onBit(K::Kart::eStatus::SoftWallSuspension);
            const bool playerCastsShadow=vehicleShadow&&(!fullRace||!raceItems->hud(0).bullet)&&playerBattleVisible;
            // Retail collision already distinguishes drivable-object support.
            // Choose one whole shadow, never fill silhouette gaps with a blob.
            bool objectSupport=cameraKart->collisionData().bHasRoadVel;
            for(unsigned w=0;w<vehicleAnimation.wheelCount();++w)
                objectSupport|=cameraKart->collisionData(w).bHasRoadVel;
            const bool playerDynamicShadow=raceShadowMode()&&renderer.playerShadowReady();
            // Test fixtures count clips while posing: they pose on this thread.
            playerJobQueued=fullRace&&!animationTest&&!effectsTest&&mkw::jobWorker().running();
            if(playerJobQueued){playerJob.reset(&runJob<decltype(posePlayer)>,&posePlayer);mkw::jobWorker().submit(playerJob);}
            C3D_Mtx transform;Mtx_Identity(&transform);
            renderer.setCourseLighting(true);
            const bool showSky=castleScene!=mkw::castleRegion::Inside;
            const bool skyBehind=fullRace&&lateCourseSky;
            auto drawSky=[&](){
                for(auto& model:sky)drawSkyLayer(renderer,*model,transform,false);
                courseObjects.drawSky(renderer,physicsSteps,renderer.cameraPosition());
            };
            if(showSky&&!skyBehind)drawSky();
            for(std::size_t i=0;i<track.size();++i)
                drawCourseLayer(renderer,*track[i],transform,Courses[courseChoice].content,false,false,0,
                                skyBehind?courseOpaquePrefix[i]:SIZE_MAX);
            if(skyBehind){
                // Draw the background against opaque depth, before materials
                // that rely on the existing color or do not fill depth.
                if(showSky){
                    renderer.setSkyBehind(true);
                    drawSky();
                    for(auto& model:sky)drawSkyLayer(renderer,*model,transform,true);
                    renderer.setSkyBehind(false);
                }
                for(std::size_t i=0;i<track.size();++i)if(courseOpaquePrefix[i]!=SIZE_MAX)
                    drawCourseLayer(renderer,*track[i],transform,Courses[courseChoice].content,false,false,
                                    courseOpaquePrefix[i]);
            }
            // Authored road decals belong below every racer shadow. Drawing
            // them in the late glass/light pass painted over both shadow types.
            // Coconut's coplanar glass is also the whitening layer above the
            // submerged PalmTree trunks. It must follow those opaque objects,
            // while still preceding racers and their native/static shadows.
            const bool glassOverObjects=Courses[courseChoice].id==K::Course::Coconut_Mall;
            if(!glassOverObjects)for(auto& model:track)drawCourseLayer(renderer,*model,transform,Courses[courseChoice].content,true,true);
            profiler->mark(Profile::Course);
            courseObjects.draw(renderer,physicsSteps,renderer.cameraPosition());
            if(glassOverObjects)for(auto& model:track)drawCourseLayer(renderer,*model,transform,Courses[courseChoice].content,true,true);
            profiler->mark(Profile::Scenery);
            if(coinRunnersMode)coinBattle.drawShadows(renderer,physicsSteps);
            renderer.setCourseLighting(false);
            if(playerJobQueued)mkw::jobWorker().finish(playerJob);else posePlayer();
            playerJobQueued=false;
            if(fullRace)opponents.draw(renderer,*raceItems,vec(viewedKart->pos()),physicsSteps,
                playerCastsShadow&&!playerDynamicShadow&&!adaptiveShadow.transitioning()?vehicleShadow.get():nullptr,
                &playerShadowTransform,&waterPropellers,&standardGliders);
            if(playerCastsShadow&&!fullRace&&!playerDynamicShadow){
                mkw::Renderer::ShadowVolume shadow{vehicleShadow.get(),playerShadowTransform};
                renderer.drawShadowVolumes(&shadow,1,.5f);
            }
            profiler->mark(Profile::Opponents);
            if(fullRace)raceHud.drawWorld(renderer,*raceItems,vec(viewedKart->pos()),physicsSteps,
                playerDynamicShadow||adaptiveShadow.transitioning(),cameraDirector->firstPersonHideHead()?&raceView:nullptr,
                cameraDirector->cockpitOverheadView(),spectator.viewed);
            if(fullRace){
                auto judgeView=raceView;
                judgeView.eye=renderer.cameraPosition();
                lakitu.draw(renderer,judgeView,camera->lookingBack()?0.f:cameraDirector->firstPersonWeight(),selectedMirror);
            }
            profiler->mark(Profile::Items);
            auto drawSkinned=[&](const mkw::DriverAnimation* bank,const mkw::Model& model,const C3D_Mtx& matrix,mkw::ModelIndexView indices={}){
                if(bank&&bank->gpuSkinned())renderer.setSkinPalette(bank->palette(),bank->matrixCount(),21);
                renderer.draw(model,matrix,indices);
                renderer.setSkinPalette(nullptr,0,12);
            };
            driverEffectAnchor.reset();
            const bool drawVehicle=vehicle&&(!fullRace||!raceItems->hud(0).bullet)&&playerBattleVisible;
            const bool stereoCockpit=drawVehicle&&!spectator.viewed&&cameraDirector->firstPersonHideHead()&&renderer.stereoFrame().active();
            const auto drawPlayerVehicle=[&](){
                renderer.additiveColor=fullRace?(mkw::starMaterialColor(raceItems->hud(0).star)|
                    uint32_t(raceItems->hud(0).inkShade)):0;
                transform=vehicleAnimation.body();drawSkinned(bodyAnimation.get(),*vehicle,transform);
                waterPropellers.draw(renderer,0,transform,playerPropellerMount);
                standardGliders.draw(renderer,0,transform);
                const bool cockpit=!spectator.viewed&&cameraDirector->firstPersonHideHead();
                if(playerLuma){playerLuma->prepare(renderer.viewFrustum(),vehicleAnimation,physicsSteps);playerLuma->draw(renderer);}
                if(driver){C3D_Mtx seated=transform;const auto& choice=selectedVehicle();
                    if(!replay)Mtx_Translate(&seated,0,choice.seatY,choice.seatZ,true);
                    if(cockpit){
                        const auto indices=driverAnimation.cockpitView();
                        if(indices.indices)drawSkinned(&driverAnimation,*driver,seated,indices);
                    }else{
                        drawSkinned(&driverAnimation,*driver,seated);
                        C3D_Mtx head;if(miiHeadTransform(seated,head))playerMiiHead->draw(renderer,head,mkw::NativeMiiHead::expression(driverPose));
                    }
                    mkw::Vec3 root;
                    if(driverAnimation.effectRoot(root)){
                        const mkw::Vec3 world{
                            seated.r[0].x*root.x+seated.r[0].y*root.y+seated.r[0].z*root.z+seated.r[0].w,
                            seated.r[1].x*root.x+seated.r[1].y*root.y+seated.r[1].z*root.z+seated.r[1].w,
                            seated.r[2].x*root.x+seated.r[2].y*root.y+seated.r[2].z*root.z+seated.r[2].w};
                        driverEffectAnchor.store(world,vec(cameraKart->pos()));
                    }
                }
                for(unsigned i=0;i<vehicleAnimation.wheelCount();++i){
                    auto& model=wheels[vehicleAnimation.modelIndex(i)];if(!model)continue;
                    renderer.draw(*model,vehicleAnimation.wheel(i));
                }
                for(unsigned i=0;i<accessories.size();++i)if(accessories[i]){
                    const char* name=mkw::GarageExtraNames[i];
                    for(unsigned instance=0;instance<vehicleAnimation.accessoryCount(name);++instance)
                        drawSkinned(accessoryAnimations[i].get(),*accessories[i],vehicleAnimation.accessory(name,accessoryAnimations[i]&&accessoryAnimations[i]->handleDriveClip()>=0,instance));
                }
                renderer.additiveColor=0;
            };
            if(drawVehicle&&!stereoCockpit)drawPlayerVehicle();
            if(coinRunnersMode){renderer.setCourseLighting(true);coinBattle.draw(renderer,physicsSteps);renderer.setCourseLighting(false);}
            if(battleMode&&!coinRunnersMode)balloonRuntime.draw(renderer);
            renderer.additiveColor=0;
            profiler->mark(Profile::Player);
            renderer.setCourseLighting(true);
            Mtx_Identity(&transform);
            if(showSky&&!skyBehind)
                for(auto& model:sky)drawSkyLayer(renderer,*model,transform,true);
            for(auto& model:track)drawCourseLayer(renderer,*model,transform,Courses[courseChoice].content,true);
            courseObjects.drawWater(renderer);
            renderer.setCourseLighting(false);
            // Resolve local projected shadows after all scene layers. Keep scene
            // depth intact so opaque actors and entered snow still occlude them.
            std::array<const mkw::Model*,256> shadowScene{};unsigned shadowSceneCount=0;
            for(const auto& model:track)if(shadowSceneCount<shadowScene.size())shadowScene[shadowSceneCount++]=model.get();
            const bool shroomRidge=!std::strcmp(Courses[courseChoice].content,"rd_dx_56_1");
            for(const auto& model:sky)
                if((shroomRidge||model->firstShadowReceiver)&&shadowSceneCount<shadowScene.size())
                    shadowScene[shadowSceneCount++]=model.get();
            // A radius query overwrites the same scratch vector. Reuse only within this frame.
            const std::vector<mkw::Renderer::ShadowReceiver>* allReceivers=nullptr;
            const auto allShadowReceivers=[&]() -> const auto& {
                if(!allReceivers)allReceivers=&courseObjects.shadowReceivers(vec(cameraKart->pos()),-1.f);
                return *allReceivers;
            };
            if((raceShadowMode()==2||eventShadowFallback())&&sceneShadowSlots){
                sceneShadowLights.clear();
                sceneShadowLights=courseObjects.shadowLights(vec(cameraKart->pos()),cameraKart->scale().y);
                if(fullRace){
                    const auto* karts=K::Kart::KartObjectManager::Instance();
                    for(unsigned i=1;i<raceGrid.count();++i){
                        const auto* racer=karts->object(i);
                        const auto remaining=raceItems->hud(i).star;
                        if(!remaining||!racer->move()->battleVisible())continue;
                        const auto color=mkw::starMaterialColor(remaining);
                        const float strength=float(std::max({(color>>24)&255u,(color>>16)&255u,(color>>8)&255u}))/255.f;
                        auto position=vec(racer->pos());position.y+=150.f*racer->scale().y;
                        mkw::SceneShadowLight starLight{position,2400.f,0x40000000u+i,strength,{},-1,2};
                        if(mkw::SceneShadowState::influence(starLight,vec(cameraKart->pos()),cameraKart->scale().y)>.01f)sceneShadowLights.push_back(starLight);
                    }
                }
                if(fullRace){
                    const auto* karts=K::Kart::KartObjectManager::Instance();
                    for(unsigned i=0;i<raceGrid.count();++i){
                        mkw::Vec3 position{};float strength=0.f;
                        if(!karts->object(i)->move()->battleVisible()||!raceHud.cloudLight(i,position,strength))continue;
                        mkw::SceneShadowLight cloudLight{position,2400.f,0x50000000u+i,strength,{},-1,2};
                        if(mkw::SceneShadowState::influence(cloudLight,vec(cameraKart->pos()),cameraKart->scale().y)>.01f)
                            sceneShadowLights.push_back(cloudLight);
                    }
                }
                if(fullRace){
                    const auto& actors=raceItems->actors();
                    for(unsigned i=0;i<actors.size();++i){
                        const auto& actor=actors[i];
                        if(mkw::redTrap::visible(actor)){
                            const auto trap=mkw::redTrap::light(actor,i,physicsSteps);
                            if(mkw::SceneShadowState::influence(trap,vec(cameraKart->pos()),cameraKart->scale().y)>.01f)
                                sceneShadowLights.push_back(trap);
                        }
                        if(!actor.active||!actor.explosion)continue;
                        auto light=mkw::sceneShadow::explosionLight(actor.position,float(actor.age),actor.scale,
                            0x60000000u+i,actor.kind==mkw::ItemKind::BlueShell);
                        if(mkw::SceneShadowState::influence(light,vec(cameraKart->pos()),cameraKart->scale().y)>.01f)sceneShadowLights.push_back(light);
                    }
                }
                if(fullRace)for(unsigned i=1;i<raceGrid.count();++i){
                    mkw::Vec3 position{},direction{};
                    if(!raceHud.bulletEyeLight(i,position,direction))continue;
                    mkw::SceneShadowLight light{position,4000.f,0x70000000u+i,1.f,direction,.5f,2};
                    if(mkw::SceneShadowState::influence(light,vec(cameraKart->pos()),cameraKart->scale().y)>.01f)
                        sceneShadowLights.push_back(light);
                }
                renderer.appendSceneEffectLights(raceEffects,Courses[courseChoice].content,vec(cameraKart->pos()),sceneShadowLights);
                if(sceneDaylight&&std::any_of(sceneShadowLights.begin(),sceneShadowLights.end(),[](const auto& light){return light.kind==0;})){
                    const auto target=vec(cameraKart->pos());
                    // Share the cached sun and roof tests across nearby lamps. Probe
                    // only while lamps are in range, sharing the stereo result.
                    if(sceneLampProbeTick==~0u||physicsSteps-sceneLampProbeTick>=8||mkw::length(target-sceneLampProbePosition)>300.f){
                        sceneLampProbeTick=physicsSteps;sceneLampProbePosition=target;
                        const auto sun=target-mkw::normalized(playerShadowLight)*100000.f;
                        sceneLampSheltered=mkw::sceneShadow::lampShelter(target,sun,[&](mkw::Vec3 from,mkw::Vec3 to){
                            return mkw::sceneShadow::blocked(shadowScene.data(),shadowSceneCount,from,to);
                        });
                    }
                    if(!sceneLampSheltered)
                        std::erase_if(sceneShadowLights,[](const auto& light){return light.kind==0;});
                }
                sceneShadows.update(sceneShadowLights.data(),unsigned(sceneShadowLights.size()),vec(cameraKart->pos()),
                    cameraKart->scale().y,physicsSteps,[&](mkw::Vec3 light,mkw::Vec3 target){
                        if(mkw::sceneShadow::blocked(shadowScene.data(),shadowSceneCount,light,target))return false;
                        const auto& lightBlockers=allShadowReceivers();
                        return !mkw::sceneShadow::blockedObjects(lightBlockers.data(),unsigned(lightBlockers.size()),light,target);
                    },sceneShadowSlots);
            }
            const bool localEventShadow=eventShadowFallback()&&sceneShadowSlots&&sceneShadows.active();
            const bool lakituShadowVisible=fullRace&&lakitu.shadowVisible();
            // The dedicated actor capture follows the setting, independently
            // of the temporary adaptive fallback for the player's shadow.
            const bool lakituDynamicShadow=lakituShadowVisible&&menu.selection.dynamicShadows!=0&&renderer.playerShadowReady();
            const bool mergeShadows=adaptiveShadow.transitioning()||localEventShadow||(playerDynamicShadow&&(lakituDynamicShadow||
                (sceneShadowSlots&&sceneShadows.active()&&playerBattleVisible)));
            if(mergeShadows)renderer.setShadowUnion(true);
            if((playerDynamicShadow||localEventShadow)&&vehicle&&playerBattleVisible){
                std::array<mkw::Renderer::ShadowCaster,32> casters{};unsigned casterCount=0;
                auto caster=[&](const mkw::Model* model,const C3D_Mtx& matrix,const mkw::DriverAnimation* bank=nullptr){
                    if(!model||casterCount==casters.size())return;
                    auto& c=casters[casterCount++];c.model=model;c.transform=matrix;c.softTerrain=insideSoftTerrain;c.movingSupport=objectSupport;
                    c.bounds=bank&&bank->ready?bank->posedBounds():mkw::Bounds{model->minimum,model->maximum};c.hasBounds=true;
                    if(bank&&bank->gpuSkinned()){c.palette=bank->palette();c.bones=bank->matrixCount();}
                };
                if(fullRace&&raceItems->hud(0).bullet){
                    if(raceHud.bulletCaster(0,casters[0]))casterCount=1;
                }else{
                    const C3D_Mtx chassis=vehicleAnimation.body();caster(vehicle.get(),chassis,bodyAnimation.get());
                    C3D_Mtx screw;
                    if(const auto* model=waterPropellers.pose(0,chassis,playerPropellerMount,screw))
                        caster(model,screw);
                    if(driver){C3D_Mtx seated=chassis;const auto& choice=selectedVehicle();
                        if(!replay)Mtx_Translate(&seated,0,choice.seatY,choice.seatZ,true);
                        caster(driver.get(),seated,&driverAnimation);
                        C3D_Mtx head;if(miiHeadTransform(seated,head))caster(playerMiiHead->shadowModel(),head);}
                    const auto contactPose=vehicleAnimation.snapshot();
                    const bool rescueContact=cameraKart->status().onBit(K::Kart::eStatus::BeforeRespawn,K::Kart::eStatus::InRespawn);
                    const auto hoverPose=vehicleAnimation.hoverPose();
                    const bool hoverContact=cameraKart->move()->antiGravity()||hoverPose.tilt>0.f||hoverPose.flash>0.f;
                    const bool tiltedContact=mkw::playerShadow::hideContactForRoll(
                        {chassis.r[0].x,chassis.r[1].x,chassis.r[2].x},
                        {chassis.r[0].y,chassis.r[1].y,chassis.r[2].y});
                    for(unsigned w=0;w<vehicleAnimation.wheelCount();++w){
                        const auto before=casterCount;
                        caster(wheels[vehicleAnimation.modelIndex(w)].get(),vehicleAnimation.wheel(w));
                        if(casterCount>before){
                            auto& part=casters[casterCount-1];part.wheelContact=cameraKart->collisionData(w).bFloor;
                            part.contactCenter=contactPose.tirePositions[w];
                            part.contactNormal=mkw::normalized(vec(cameraKart->collisionData(w).floorNrm));
                            // Wheelie is intentionally exempt from the small-hop allowance.
                            // Bike wheel 0 is the front; keep only the rear decal.
                            const bool liftedFront=selectedVehicle().bike&&w==0&&cameraKart->status().onBit(K::Kart::eStatus::Wheelie);
                            part.contactRadius=liftedFront?0.f:contactPose.radius[w]*contactPose.scale.y;
                            if(adaptiveShadow.extendedOnly()){part.hideContact=true;continue;}
                            part.hideContact=rescueContact||hoverContact||tiltedContact||courseObjects.suppressWheelContact(part.contactCenter,part.contactRadius);
                            part.contactSpread=1.53f*.8f*1.2f;
                            // Wheel roll is around local X, so its width/axle are
                            // stable through wheel spin. Retain authored rear scale.
                            const auto& wheelMesh=*part.model;
                            const mkw::Vec3 axle{part.transform.r[0].x,part.transform.r[1].x,part.transform.r[2].x};
                            const float halfWidth=.5f*(wheelMesh.maximum.x-wheelMesh.minimum.x)*mkw::length(axle);
                            part.contactHalfWidth=(halfWidth*1.15f+1.f)*1.1f*1.15f*1.2f;
                        }
                    }
                    for(unsigned j=0;j<accessories.size();++j)if(accessories[j])
                        for(unsigned n=0;n<vehicleAnimation.accessoryCount(mkw::GarageExtraNames[j]);++n)
                            caster(accessories[j].get(),vehicleAnimation.accessory(mkw::GarageExtraNames[j],accessoryAnimations[j]&&accessoryAnimations[j]->handleDriveClip()>=0,n),accessoryAnimations[j].get());
                }
                const auto origin=vec(cameraKart->pos());
                const mkw::Renderer::ShadowVolume fallback{vehicleShadow.get(),playerShadowTransform};
                if(playerDynamicShadow){
                    allReceivers=nullptr;
                    const auto& objectReceivers=courseObjects.shadowReceivers(origin,std::max(320.f,320.f*cameraKart->scale().y)*4.f);
                    const auto transitionLight=mkw::normalized(mkw::lerp(mkw::Vec3{0,-1,0},playerShadowLight,adaptiveShadow.primaryLightWeight()),{0,-1,0});
                    renderer.drawPlayerShadow(casters.data(),casterCount,shadowScene.data(),shadowSceneCount,origin,transitionLight,cameraKart->scale().y,playerCastsShadow&&!insideSoftTerrain?&fallback:nullptr,objectReceivers.data(),unsigned(objectReceivers.size()));
                }
                if(fullRace&&adaptiveShadow.transitioning()&&playerBattleVisible){
                    mkw::Renderer::ShadowVolume native{playerCastsShadow?vehicleShadow.get():nullptr,playerShadowTransform};
                    if(raceItems->hud(0).bullet){
                        mkw::Renderer::ShadowCaster bill;
                        if(raceHud.bulletCaster(0,bill,true))native={bill.model,bill.transform};
                    }
                    if(native.model)renderer.blendStaticShadow(&native,1,adaptiveShadow.opacity(),casters.data(),casterCount);
                }
                if(sceneShadowSlots&&sceneShadows.active()){
                    const auto& localReceivers=allShadowReceivers();
                    bool updateLocalSupport=eventShadowFallback()&&!playerDynamicShadow;
                    for(unsigned i=0;i<sceneShadowSlots;++i){
                        const auto& source=sceneShadows.sources[i];
                        if(source.opacity<=0.f)continue;
                        renderer.drawPlayerShadow(casters.data(),casterCount,shadowScene.data(),shadowSceneCount,origin,{},
                            cameraKart->scale().y,nullptr,localReceivers.data(),unsigned(localReceivers.size()),false,
                            &source.light,source.opacity,i,updateLocalSupport);
                        updateLocalSupport=false;
                    }
                }
            }
            if(lakituShadowVisible){
                const auto& objects=courseObjects.shadowReceivers(lakitu.shadowPosition(),2400.f);
                lakitu.drawShadow(renderer,shadowScene.data(),shadowSceneCount,playerShadowLight,lakituDynamicShadow,
                                  objects.data(),unsigned(objects.size()));
            }
            if(mergeShadows)renderer.setShadowUnion(false);
            renderer.drawSparks(driftEffects,sparkTexture);
            renderer.drawEffects(raceEffects,effectTextures->data());
            const bool showRaceEffects=fullRace&&!intro.active()&&menu.page==mkw::UiPage::Race&&!results.active();
            if(showRaceEffects){
                if(mkw::racePlatformFeature(mkw::PlatformFeature::ComicWords)&&mkw::n64EffectEnabled(mkw::N64Effect::Spin)){
                    std::optional<mkw::Vec3> headTop;
                    if(driver&&kartFxSlots.spinMask(0)){
                        C3D_Mtx seated=vehicleAnimation.body();
                        Mtx_Translate(&seated,0,selectedVehicle().seatY,selectedVehicle().seatZ,true);
                        mkw::Vec3 world;
                        if(driverAnimation.headTop(seated,world))headTop=world;
                    }
                    raceHud.comicHead(0,headTop);
                }
            }
            const bool showResultsHover=fullRace&&results.active()&&
                mkw::ActiveHoverCoursePolicy==mkw::HoverCoursePolicy::EntireCourse;
            if((showRaceEffects||showResultsHover)&&mkw::racePlatformFeature(mkw::PlatformFeature::AntiGravity)){
                const bool localVisible=(spectator.viewed||!cameraDirector->firstPersonActive())&&playerBattleVisible&&!raceItems->hud(0).bullet;
                const std::array<const mkw::Model*,4> hoverWheels{
                    wheels[0].get(),wheels[1].get(),wheels[2].get(),wheels[3].get()};
                raceHud.drawHoverGlows(renderer,localVisible?&vehicleAnimation:nullptr,hoverWheels,opponents);
            }
            const bool cleanShot=cinema.clean&&menu.page==mkw::UiPage::Race&&!results.active();
            if(showRaceEffects&&!cleanShot)raceHud.drawComicEffects(renderer,*raceItems,opponents);
            renderer.markIntroWorldEnd();
            mkw::jobWorker().finishAll();
            renderer.applyBloom();
            if(stereoCockpit){
                renderer.setCockpitLayer(true);
                drawPlayerVehicle();
                renderer.setCockpitLayer(false);
            }
            if(fullRace)renderer.drawScreenFade(lightningFlash.opacity(),lightningFlash.white);
            if(fullRace&&!cleanShot&&cameraDirector->firstPersonHideHead()&&menu.page==mkw::UiPage::Race&&!results.active())
                raceHud.drawCockpitDrift(renderer,physicsSteps);
            if(fullRace)renderer.drawScreenFade(cameraDirector->firstPersonFade(),false);
            profiler->mark(Profile::Effects);
            // Stereo layers (Mario Kart 7's): the HUD and result boards 4 px
            // behind the screen; the full-screen wipe and the pause menu on the
            // screen plane.
            if(fullRace&&intro.active()){renderer.setScreenDepth(renderer.stereoLayer(mkw::stereo::HudLayer));flowUi.drawIntro(renderer,introInfo(),introTick);}
            if(fullRace&&!intro.active()){auto* race=K::System::RaceManager::Instance();

                raceHud.drawOverlay(renderer,*raceItems,unsigned(race->stage()),race->timer(),battleMode?battleRank(0):raceGrid.rank(),raceGrid.lap(),battleMode?battleTicks>=balloonBattle.durationTicks():raceGrid.finished(),physicsSteps,results.finishFrame(),results.hudSlide(),camera->lookingBack(),cleanShot);
                if(!cleanShot&&menu.page==mkw::UiPage::Race&&!results.active())raceHud.drawHitFeed(renderer,bottomScreen.racerPortraitAtlas());
}
            renderer.setScreenDepth(renderer.stereoLayer(mkw::stereo::HudLayer));
            if(fullRace)flowUi.drawResults(renderer,results,bottomScreen.miiPortrait());
            renderer.setScreenDepth(0);
            if(fullRace)flowUi.drawWipe(renderer,cameraDirector->wipeProgress());
            profiler->mark(Profile::Hud);
            if(fullRace&&menu.page!=mkw::UiPage::Race)menuRenderer.draw(renderer,raceQuads,false);
            // Leaving after the end-of-race menu: the scene fader covers everything.
            if(fullRace)renderer.drawScreenFade(results.leaveFade(),false);
            if(fullRace&&intro.active()){
                const unsigned platform=mkw::raceCoursePlatform(courseChoice);
                const unsigned badges=mkw::introPlatformBadges(mkw::ActivePlatformFeatures,platform,menu.selection.hideSoloWiiBadge);
                flowUi.drawIntroPlatforms(renderer,introTick,badges,menu.selection.gameCubePrefix,menu.selection.switchPrefixNS,menu.selection.arcadePrefixARC);
            }else if(fullRace&&bottomScreen.active()){
                // The lower LCD: the race read, never written (src/race_bottom_screen.cpp).
                mkw::fillBottomView(bottomView,raceGrid,*raceItems,intro.active(),physicsSteps,results.leaveFade());
                float warningPan=0,warningRate=1;bottomView.rearWarning=raceHud.chaseWarningAudio(warningPan,warningRate);
                int dangerousRacer=-1;float dangerAlpha=0,dangerAngle=0;
                if(raceHud.mapRacerWarning(dangerousRacer,dangerAlpha,dangerAngle)){
                    bottomView.dangerousRacer=dangerousRacer;bottomView.dangerAlpha=dangerAlpha;bottomView.dangerAngle=dangerAngle;
                }
                if(battleMode){
                    bottomView.battle=true;
                    bottomView.milliseconds=uint32_t(uint64_t(balloonBattle.durationTicks()-std::min(battleTicks,balloonBattle.durationTicks()))*1000/60);
                    for(unsigned i=0;i<bottomView.racers;++i){bottomView.racer[i].rank=uint8_t(battleRank(i));bottomView.racer[i].score=uint16_t(battleScore(i));}
                }
                bottomView.autoRace=menu.autoRace;
                bottomView.firstPerson=drivingStage(K::System::RaceManager::Instance()->stage())&&firstPersonEnabled();
                bottomView.automaticThrottle=cinema.shot||(tourThrottle&&platformControls.automaticThrottle);
                if(menu.graphics.fastMap||!mapDrawn||physicsSteps-lastMapDraw>=2||
                   results.active()||raceWarmupFrames){
                    renderer.beginBottom();
                    bottomScreen.draw(renderer,bottomView);
                    mapDrawn=true;lastMapDraw=physicsSteps;
                }
            }
            profiler->mark(Profile::Bottom);
            if(qaMode&&frames%15==0){
                printf("\x1b[18;1H%-39s",trackLoadFailed?"ASSET LOAD FAILED: check build/package":"");
                auto* race=K::System::RaceManager::Instance();auto& timer=race->timerManager().currentTimer();
                printf("\x1b[9;1H%-18s %-18s\n%-18s\n%02u:%02u.%03u  stage %d       \nCP %u  progress %.2f    \nPhysics %.2f ms peak %.2f   \nTrack parts %u  resets %u\nHW-r2 draws %u tris %u        \n",replay?"Funky Kong (replay)":mkw::UiCharacters[std::min(driverChoice,25u)].name,replay?"Spear":selectedVehicle().name,playerClip,timer.min,timer.sec,timer.mil,int(race->stage()),race->player().checkpointId(),race->player().raceCompletion(),physicsMs,maxPhysics,unsigned(track.size()),restarts,renderer.drawCalls,renderer.triangles);
                if(fullRace)printf("\x1b[19;1HPosition %2u/12  Lap %u/3              \nItem: %-25s\nHold Circle Pad down + L: throw back\n",raceGrid.rank(),raceGrid.lap(),mkw::itemName(raceItems->hud(0).item));
            }
        }else renderer.begin({0,100,500},{0,0,0},{0,1,0});
        if(frames==0)report("graphics first frame submitting");
        renderer.end();profiler->mark(Profile::Submit);profiler->end(physicsSteps,renderer);frames++;
        if(fullRace){
            const auto* race=K::System::RaceManager::Instance();
            const bool measuring=!intro.active()&&!results.active()&&!raceWarmupFrames&&
                menu.page==mkw::UiPage::Race&&race&&race->stage()==K::System::RaceManager::Stage::Race;
            // The native countdown is zero at GO and decreases once per
            // gameplay tick, including in Free Roam with its timer hidden.
            const bool startupProtected=measuring&&mkw::shadowStartupProtected(
                race->getCountdownTimer(),Courses[courseChoice].content);
            const double now=double(svcGetSystemTick())/SYSCLOCK_ARM11;
            const bool learning=shadowRoutes->enabled();
            if(learning&&race&&race->player().finished()){
                if(!shadowRoutes->finish())report("Shadow route save failed");
            }else if(learning&&measuring&&routeEligible&&!cinema.shot&&adaptiveShadow.canLearn()){
                const auto& me=race->player();
                const auto pos=vec(K::Kart::KartObjectManager::Instance()->object(0)->pos());
                const auto nearby=[&](mkw::Vec3 v){auto d=v-pos;return mkw::dot(d,d)<12000.f*12000.f;};
                if(!itemCooldown){
                    for(const auto& a:raceItems->actors())if(a.active&&(a.explosion||nearby(a.position))){
                        itemCooldown=45;break;
                    }
                    unsigned i=0;
                    for(const auto& r:raceItems->racers()){
                        const auto& h=raceItems->hud(i++);
                        if(h.pow||h.ink||h.inkDelay||((h.bullet||h.star||h.mega||h.cloud||h.deployed)&&nearby(r.position))){
                            itemCooldown=60;break;
                        }
                    }
                }
                const double dt=now-routeLastFrame;
                const float completion=me.raceCompletion();
                const bool busy=mkw::coursePressure::previous.load(std::memory_order_relaxed)!=0;
                const bool clean=!itemCooldown&&dt>0&&dt<.12&&!K::Render::KartCamera::Instance()->lookingBack();
                if(shadowRoutes->step({pos,completion-std::floor(completion),me.checkpointId()},
                        raceGrid.lap(),clean,busy,dt>.04&&dt<.12))
                    adaptiveShadow.preempt();
            }else if(learning)shadowRoutes->interrupt();
            routeLastFrame=now;
            const bool dynamic=adaptiveShadow.performanceDynamic();
            // Replace the old coarse lap predictor for learned races. Live
            // protection stays enabled even during item bursts.
            adaptiveShadow.present(now,measuring,!learning&&race?double(race->player().raceCompletion()):-1.0,
                                   renderer.previousGpuMs,startupProtected);
            if(learning&&dynamic&&!adaptiveShadow.performanceDynamic())shadowRoutes->record();
        }
        if(raceWarmupFrames){
            renderer.waitForGpu();
            if(!--raceWarmupFrames){
                const bool faded=mkw::finishCourseLoadingBeforeIntro([](std::uint8_t opacity){
                    mkw::SoundSystem::instance().fadeCarriedMusic(opacity);
                });
                mkw::SoundSystem::instance().finishCarriedMusic(faded?1:10);
                courseLoading.reset();
                svcSleepThread(mkw::CourseIntroDelayMs*1000000LL);
                renderer.setBottomOutput(true);
                raceSound.start();
                K::System::RaceManager::Instance()->setIntroHeld(intro.active());
            }
            renderer.loadingFrame=false;
            accumulator=0;previous=svcGetSystemTick();lastRefresh=C3D_FrameCounter(0);presentation.reset();
        }
        if(raceLoadStart){
            const double ms=double(svcGetSystemTick()-raceLoadStart)*1000.0/SYSCLOCK_ARM11;raceLoadStart=0;lastRaceFrame=0;
            LOGF("race_load_ms=%.1f course=%s driver=%u vehicle=%u failed=%d",ms,Courses[courseChoice].name,driverChoice,vehicleChoice,int(trackLoadFailed));menuProfile->event(line);
        }
        if(menuProfile->enabled()){const auto now=svcGetSystemTick();menuProfile->raceFrame(lastRaceFrame?float(double(now-lastRaceFrame)*1000.0/SYSCLOCK_ARM11):0.f);lastRaceFrame=now;}
        if(frames==1)report("graphics first frame submitted");
        if(frames==2)report("graphics second frame submitted");
        if(garageTest&&frames%fixtureFrames==0){rollingChoices+=fixtureRolling;animationPass&=fixtureRolling;}
        // QA (menu autoplay): sample the course preview for review.
        if(autoplay&&intro.active()&&introTick/90!=introCaptured){introCaptured=introTick/90;
            std::vector<uint8_t> pixels(400*240*3);char path[64];snprintf(path,sizeof path,"sdmc:/3ds/rd-3ds/intro-%02u-%04u.ppm",unsigned(Courses[courseChoice].id),introTick);
            if(renderer.captureTop(pixels.data()))if(FILE* f=fopen(path,"wb")){fprintf(f,"P6\n400 240\n255\n");fwrite(pixels.data(),1,pixels.size(),f);fclose(f);}
            saveRightEye(renderer,path);
            std::vector<uint8_t> lower(320*240*3);std::string lowerPath(path);lowerPath.insert(lowerPath.size()-4,"-bottom");
            if(renderer.captureBottom(lower.data()))if(FILE* f=fopen(lowerPath.c_str(),"wb")){fprintf(f,"P6\n320 240\n255\n");fwrite(lower.data(),1,lower.size(),f);fclose(f);}
        }
        // QA (autoplay + race-capture.txt): sample race frames for review.
        if(raceCapture&&menu.simulates()&&!intro.active()&&(physicsSteps/raceCaptureEvery!=raceCaptured||(raceCaptureLeave&&results.phase()>=mkw::RaceFlowPhase::Chosen))){raceCaptured=physicsSteps/raceCaptureEvery;
            std::vector<uint8_t> pixels(400*240*3);char path[64];snprintf(path,sizeof path,"sdmc:/3ds/rd-3ds/race-%05u.ppm",physicsSteps);
            if(renderer.captureTop(pixels.data()))if(FILE* f=fopen(path,"wb")){fprintf(f,"P6\n400 240\n255\n");fwrite(pixels.data(),1,pixels.size(),f);fclose(f);}
            saveRightEye(renderer,path);
            // The lower LCD's frame beside it (name-bottom.ppm, 320x240).
            if(bottomScreen.active()&&renderer.captureBottom(pixels.data())){snprintf(path,sizeof path,"sdmc:/3ds/rd-3ds/race-%05u-bottom.ppm",physicsSteps);
                if(FILE* f=fopen(path,"wb")){fprintf(f,"P6\n320 240\n255\n");fwrite(pixels.data(),1,320*240*3,f);fclose(f);}}
        }
        if(replay&&!capturedBlue&&driftEffects.blueFrames>=25){
            std::vector<uint8_t> pixels(400*240*3);if(renderer.captureTop(pixels.data()))if(FILE* f=fopen("sdmc:/3ds/rd-3ds/capture-live-drift.ppm","wb")){fprintf(f,"P6\n400 240\n255\n");fwrite(pixels.data(),1,pixels.size(),f);fclose(f);}capturedBlue=true;
        }
        if(animationTest&&frames%fixtureFrames==fixtureFrames-1){
            std::vector<uint8_t> pixels(400*240*3);char path[96];snprintf(path,sizeof path,"sdmc:/3ds/rd-3ds/capture-choice-%u.ppm",driverChoice*mkw::VehiclesPerDriver+vehicleChoice);
            if(renderer.captureTop(pixels.data()))if(FILE* f=fopen(path,"wb")){fprintf(f,"P6\n400 240\n255\n");fwrite(pixels.data(),1,pixels.size(),f);fclose(f);}
        }
        if(animationTest&&frames==fixtureFrames*fixtureChoices){
            if(FILE* f=fopen(garageTest?"garage-result.json":"animation-result.json","w")){fprintf(f,"{\"pass\":%s,\"visual_fixture\":true,\"choices\":%u,\"clips\":%u,\"finite_pose_frames\":%u,\"rolling_choices\":%u,\"linear_free\":%lu}\n",animationPass&&checkedDrivers==fixtureChoices?"true":"false",checkedDrivers,checkedClips,checkedFrames,rollingChoices,(unsigned long)linearSpaceFree());fclose(f);}break;
        }
        if(effectsTest&&frames==360){
            if(FILE* f=fopen("sdmc:/3ds/rd-3ds/effects-result.json","w")){fprintf(f,"{\"pass\":%s,\"visual_fixture\":true,\"source_sky_loaded\":%s,\"source_spark_loaded\":%s,\"blue_frames\":%u,\"orange_frames\":%u,\"particles_emitted\":%u}\n",!sky.empty()&&(sparkTexture[0].ready&&sparkTexture[1].ready&&driftEffects.ready)&&driftEffects.blueFrames&&driftEffects.orangeFrames?"true":"false",!sky.empty()?"true":"false",(sparkTexture[0].ready&&sparkTexture[1].ready&&driftEffects.ready)?"true":"false",driftEffects.blueFrames,driftEffects.orangeFrames,driftEffects.emitted);fclose(f);}break;
        }
        // QA (shots.txt): capture the top screen once the race reaches each
        // listed physics step, as shot-<step>.ppm. Works alongside autoplay.
        if(kQa){
            static std::vector<unsigned> shots;static bool shotsRead=false;
            if(!shotsRead){shotsRead=true;if(FILE* f=fopen("sdmc:/3ds/rd-3ds/shots.txt","r")){unsigned v;while(fscanf(f,"%u",&v)==1)shots.push_back(v);fclose(f);std::sort(shots.begin(),shots.end(),std::greater<unsigned>());}}
            if(!shots.empty()&&physicsSteps>=shots.back()){
                std::vector<uint8_t> pixels(400*240*3);
                if(renderer.captureTop(pixels.data())){char path[64];snprintf(path,sizeof path,"sdmc:/3ds/rd-3ds/shot-%u.ppm",shots.back());if(FILE* f=fopen(path,"wb")){fprintf(f,"P6\n400 240\n255\n");fwrite(pixels.data(),1,pixels.size(),f);fclose(f);}}
                shots.pop_back();
            }
        }
        if(dataReady&&((effectsTest&&(frames==5||frames==35||frames==95||frames==140||frames==155||frames==170||frames==186||frames==194||frames==210||frames==244||frames==250||frames==262||frames==270||frames==292||frames==310||frames==330))||(smoke&&frames==120)||(replay&&(frames==600||frames==1600)))){
            std::vector<uint8_t> pixels(400*240*3);if(renderer.captureTop(pixels.data())){
                char path[64];snprintf(path,sizeof path,"sdmc:/3ds/rd-3ds/capture-%u.ppm",frames);if(FILE* f=fopen(path,"wb")){fprintf(f,"P6\n400 240\n255\n");fwrite(pixels.data(),1,pixels.size(),f);fclose(f);}
            }
        }
        if(replay&&K::System::RaceManager::Instance()->stage()==K::System::RaceManager::Stage::FinishGlobal){
            K::System::RawGhostFile raw(replayData);K::System::GhostFile ghost(raw);
            const auto& player=K::System::RaceManager::Instance()->player();replayPass&=player.raceTimer()==ghost.raceTimer();
            for(int i=0;i<3;i++)replayPass&=player.getLapSplit(i+1)==ghost.lapTimer(i);
            replayHeap[finishes]=scenes.currentScene()->heap()->getAllocatableSize();finishes++;
            LOGF("rendered replay finished; drift blue_frames=%u orange_frames=%u particles=%u boost_fov_peak=%.3f trick_events=%u",driftEffects.blueFrames,driftEffects.orangeFrames,driftEffects.emitted,maxFov,trickCount);
            if(finishes==2){replayPass&=replayHeap[0]==replayHeap[1];if(FILE* f=fopen("sdmc:/3ds/rd-3ds/replay-result.json","w")){fprintf(f,"{\"pass\":%s,\"finishes\":%u,\"heap_free\":[%u,%u],\"physics_steps\":%u,\"mean_step_us\":%.3f,\"max_step_us\":%.3f,\"track_parts\":%u,\"vehicle_loaded\":%s}\n",replayPass?"true":"false",finishes,replayHeap[0],replayHeap[1],physicsSteps,stepTotal/physicsSteps,stepMax,unsigned(track.size()),vehicle?"true":"false");fclose(f);}break;}
            renderer.waitForGpu();scenes.currentScene()->heap()->enableAllocation();scenes.changeSiblingScene(2);courseObjects.invalidate();accumulator=0;driftEffects.reset();raceEffects.reset();resetKartFx();cameraShake.reset();shakeActionStarts=~0u;lightningFlash={};boostFov=0;driverController.reset();driverAnimation.resetLook();driverPose={};vehicleAnimation.reset();wasTricking=false;wasBoosting=false;trickModel.reset();restarts++;
        }
        if(smoke&&frames==120){
            report("SMOKE COMPLETE 120 rendered frames");
            if(FILE* f=fopen("sdmc:/3ds/rd-3ds/smoke-result.json","w")){fprintf(f,"{\"frames\":%u,\"data_ready\":%s,\"linear_free\":%lu,\"physics_peak_ms\":%.3f}\n",frames,dataReady?"true":"false",(unsigned long)linearSpaceFree(),maxPhysics);fclose(f);}break;
        }
    }
    finishAutoplay();
    mkw::jobWorker().stop();
    flushRaceSave();
    renderer.waitForGpu();standardGliders.release();raceGrid.ai().clearBattleSearch();coinBattle.clear();balloonRuntime.clear();bottomScreen.unload(renderer);opponents.reset();raceHud.reset();lakitu.unload();flowUi.unload();driverAnimation.reset();sparkTexture[0].reset();sparkTexture[1].reset();sparkTexture[2].reset();for(auto& texture:*effectTextures)texture.reset();bodyAnimation.reset();for(auto& a:accessoryAnimations)a.reset();for(auto& a:accessories)a.reset();for(auto& w:wheels)w.reset();vehicle.reset();driver.reset();playerMiiHead.reset();playerLuma.reset();vehicleShadow.reset();sky.clear();track.clear();courseObjects.reset();menuModels.reset(renderer);menuIcons.reset(renderer);menuRenderer.release();mkw::SoundSystem::instance().stop();mkw::MenuMovieAudio::shutdown();mkw::shutdownLoadingScreen();renderer.shutdown();gfxExit();return 0;
}
