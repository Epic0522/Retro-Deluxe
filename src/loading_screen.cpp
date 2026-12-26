#include <mkw/loading_screen.hpp>
#include <mkw/loading_wheel_pixels.hpp>
#include <mkw/course_loading.hpp>
#include <mkw/course_catalog.hpp>
#include <mkw/renderer.hpp>
#include <mkw/asset_pack.hpp>
#include <mkw/rd_loading_review.hpp>
#include <mkw/movie_codec.hpp>
#include <mkw/rd_constants.hpp>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>

namespace mkw {
namespace {
constexpr unsigned Size=32,Visible=24;
constexpr unsigned LcdWidth=320,LcdHeight=240,ScreenBytes=LcdWidth*LcdHeight*3;
constexpr int64_t RefreshDelay=17*1000000;
constexpr auto WheelDelay=SYSCLOCK_ARM11/6;
constexpr unsigned WheelScope=~0u;
Renderer* renderer_=nullptr;
std::unique_ptr<Texture> wheel;
std::array<uint8_t,Size*Size*4> pixels{};
std::array<uint8_t,ScreenBytes> background{};
std::array<uint8_t*,2> displayFrames{};
unsigned nextFrame=0;
std::array<const uint8_t*,2> loadingTop{};
u32 loadingTopMode=0;
Thread spinner=nullptr;
std::atomic<bool> stop{false};
unsigned depth=0;
bool shown=false;
bool keepWheel=false,wheelHandoff=false;
unsigned coursePlatform=WheelScope;
uint64_t started=0;
struct DetailedScreen {
    detailed_loading::Card card;
    detailed_loading::Subtitle subtitle;
    detailed_loading::ReviewArt decorations;
    detailed_loading::Cup cup;
    detailed_loading::Bitmap labels[2];
    DetailedRaceInfo info;
    std::vector<uint8_t> art,course,subtitleBytes,reviewArt,cupBytes,labelBytes,prefixBytes;
    std::vector<uint8_t> preview;
    std::array<uint8_t*,2> top{};
    unsigned width=400,entrance=0,displayedMs=0;
    std::size_t bytes()const{return std::size_t(width)*LcdHeight*3;}
    ~DetailedScreen(){for(auto* p:top)if(p)linearFree(p);}
};
std::unique_ptr<DetailedScreen> details;

void prepareDetailed(unsigned platform,const DetailedRaceInfo* info){
    if(!info||!info->content||info->cup>=RaceCupCount+BattleCupCount||info->slot>=4)return;
    auto screen=std::unique_ptr<DetailedScreen>(new(std::nothrow) DetailedScreen);
    if(!screen)return;
    char path[48];
    screen->info=*info;
    std::snprintf(path,sizeof path,"loading/rd/%s.bin",info->content);
    if(!pack::read("loading/rd/art.bin",screen->art)||!pack::read(path,screen->course)||
       !detailed_loading::readArt(screen->art,screen->card)||
       !detailed_loading::readCourse(screen->course,screen->card))return;
    std::snprintf(path,sizeof path,"loading/rd/subtitle-%02u.bin",platform);
    {
        std::vector<uint8_t> encoded;
        if(!pack::read(path,encoded)||encoded.size()<=8||std::memcmp(encoded.data(),"RDSZ",4))return;
        const unsigned bytes=detailed_loading::dword(encoded.data()+4);
        constexpr unsigned MaxSubtitleBytes=10u<<20;
        if(!bytes||bytes>MaxSubtitleBytes||encoded.size()>MaxSubtitleBytes+8)return;
        screen->subtitleBytes.resize(bytes);
        if(LZ4_decompress_safe(reinterpret_cast<const char*>(encoded.data()+8),
           reinterpret_cast<char*>(screen->subtitleBytes.data()),int(encoded.size()-8),int(bytes))!=int(bytes)||
           !detailed_loading::readSubtitle(screen->subtitleBytes,platform,screen->subtitle))return;
    }
    std::snprintf(path,sizeof path,"loading/rd/rr-cup-%02u.bin",info->cup);
    if(!pack::read("loading/rd/layout-art.bin",screen->reviewArt)||
       !pack::read(path,screen->cupBytes)||!pack::read("loading/rd/layout-labels.bin",screen->labelBytes)||
       !detailed_loading::readReviewArt(screen->reviewArt,screen->decorations)||
       !detailed_loading::readCup(screen->cupBytes,screen->cup)||
       !detailed_loading::readLabels(screen->labelBytes,*info,screen->labels))return;
    if(info->gameCubePrefix!=1||info->switchPrefixNS||info->arcadePrefixARC){
        const auto* rows=Courses+info->cup*4;
        const char* names[]={rows[0].cup,rows[0].name,rows[1].name,rows[2].name,rows[3].name};
        const unsigned variant=detailed_loading::prefixVariant(*info,names);
        if(variant!=1){
            std::snprintf(path,sizeof path,"loading/rd/prefix-%02u-%u.bin",info->cup,variant);
            if(pack::read(path,screen->prefixBytes))
                detailed_loading::readPrefix(screen->prefixBytes,screen->card.cup,screen->cup);
        }
    }
    if(info->preview){
        std::snprintf(path,sizeof path,"loading/rd/film/%s.bin",info->preview);
        std::vector<uint8_t> encoded;
        if(pack::read(path,encoded)&&encoded.size()>4&&
           encoded.size()<=loading_preview::FilmBytes+4&&!std::memcmp(encoded.data(),"RDP1",4)){
            screen->preview.resize(loading_preview::FilmBytes);
            if(LZ4_decompress_safe(reinterpret_cast<const char*>(encoded.data()+4),
               reinterpret_cast<char*>(screen->preview.data()),int(encoded.size()-4),
               int(screen->preview.size()))!=int(screen->preview.size()))screen->preview.clear();
        }
    }
    screen->width=gfxIsWide()?800:400;
    for(auto*& frame:screen->top){
        frame=static_cast<uint8_t*>(linearMemAlign(screen->bytes(),0x80));
        if(!frame)return;
    }
    details=std::move(screen);
}

float angle(uint64_t start){return float(double(svcGetSystemTick()-start)/SYSCLOCK_ARM11*6.283185307);}
uint64_t elapsedMs(uint64_t from){return (svcGetSystemTick()-from)*1000/SYSCLOCK_ARM11;}

template<class Paint>
bool presentBottom(Paint paint){
    if(gspIsPresentPending(GSP_SCREEN_BOTTOM)||
       (details&&gspIsPresentPending(GSP_SCREEN_TOP)))return false;
    auto* target=displayFrames[nextFrame];
    paint(target,nextFrame);
    GSPGPU_FlushDataCache(target,ScreenBytes);
    // Complete both flushes before queuing either swap. GSP activates each
    // LCD address at its own vblank. Until both swaps retire, keep their old
    // buffers read-only even if only one screen has reached vblank.
    auto* top=details?details->top[nextFrame]:nullptr;
    if(top)GSPGPU_FlushDataCache(top,details->bytes());
    gspPresentBuffer(GSP_SCREEN_BOTTOM,nextFrame,target,target,LcdHeight*3,GSP_BGR8_OES|(1u<<8));
    if(top)gspPresentBuffer(GSP_SCREEN_TOP,nextFrame,top,top,LcdHeight*3,loadingTopMode);
    else if(loadingTop[0]&&!gspIsPresentPending(GSP_SCREEN_TOP))
        gspPresentBuffer(GSP_SCREEN_TOP,nextFrame,loadingTop[0],loadingTop[1],LcdHeight*3,loadingTopMode);
    nextFrame^=1;
    return true;
}

void raster(){
    for(unsigned y=0;y<Size;++y)for(unsigned x=0;x<Size;++x)
        loadingWheelPixel(float(x),float(y),float(Size),0,&pixels[(y*Size+x)*4]);
}

void paintWheel(uint8_t* frame,float a){
    constexpr unsigned x0=LcdWidth-Visible-8,y0=LcdHeight-Visible-8;
    for(unsigned x=0;x<Visible;++x)for(unsigned y=0;y<Visible;++y){
        uint8_t p[4];
        loadingWheelPixel(float(x),float(y),float(Visible),a,p);
        const unsigned at=3*((x0+x)*LcdHeight+(LcdHeight-1-y0-y));
        for(unsigned k=0;k<3;++k)frame[at+k]=loadingWheelBlend(p[2-k],p[3],background[at+k]);
    }
}

void wheelTimer(void*){
    float presentedAngle=0.f;
    while(!stop.load(std::memory_order_acquire)){
        if(svcGetSystemTick()-started>WheelDelay){
            const float a=angle(started);
            if(presentBottom([&](uint8_t* frame,unsigned){
                std::memcpy(frame,background.data(),ScreenBytes);
                paintWheel(frame,a);
            })){shown=true;presentedAngle=a;}
        }
        svcSleepThread(RefreshDelay);
    }
    if(shown&&keepWheel){
        // Preserve the exact wheel image last given to the LCD, including
        // its backdrop, for the next scope to blend.
        paintWheel(background.data(),presentedAngle);
        wheelHandoff=true;
    }else if(shown){
        if(gspIsPresentPending(GSP_SCREEN_BOTTOM))svcSleepThread(RefreshDelay);
        presentBottom([](uint8_t* frame,unsigned){std::memcpy(frame,background.data(),ScreenBytes);});
    }
}

void dim(uint8_t* pixels,std::size_t size,unsigned opacity){
    if(opacity<255)for(std::size_t i=0;i<size;++i)
        pixels[i]=uint8_t((unsigned(pixels[i])*opacity+127)/255);
}

void paintDetailedChoices(uint8_t* frame,unsigned elapsed){
    const auto* film=details->preview.empty()?nullptr:details->preview.data();
    detailed_loading::paintReviewChoices({frame,LcdWidth},details->card,details->decorations,details->cup,
                                         details->info,elapsed,film);
}

void paintDetailed(uint8_t* frame,unsigned index,unsigned elapsed){
    using namespace detailed_loading;
    const Surface top{details->top[index],details->width,details->width/400};
    paintReviewTop(top,details->card,details->subtitle,details->decorations,details->cup,
                   details->info,coursePlatform,elapsed);
    paintDetailedChoices(frame,elapsed);
    const unsigned opacity=course_loading::easeOpacity(details->entrance+1,6);
    dim(top.bgr,details->bytes(),opacity);
    dim(frame,ScreenBytes,opacity);
    const unsigned hidden=255-course_loading::easeOpacity(details->entrance,ChromeScanouts);
    paintReviewChrome({frame,LcdWidth},details->decorations,details->labels,hidden);
}

bool presentDetailed(unsigned elapsed){
    if(!presentBottom([&](uint8_t* frame,unsigned index){paintDetailed(frame,index,elapsed);}))return false;
    details->entrance=std::min(details->entrance+1,detailed_loading::ChromeScanouts+1);
    details->displayedMs=elapsed;
    shown=true;
    return true;
}

void detailedTimer(void*){
    std::uint64_t first=0;
    while(!stop.load(std::memory_order_acquire)){
        const unsigned elapsed=first?unsigned(elapsedMs(first)):0;
        if(presentDetailed(elapsed)&&!first)first=svcGetSystemTick();
        // Avoid a drifting timer stepping across an LCD swap. The GSP gate
        // in presentBottom independently checks both pending flags.
        gspWaitForVBlank1();
    }
}

void courseTimer(void*){
    using namespace course_loading;
    const unsigned columns=frameWidth(coursePlatform),first=frameOffset(coursePlatform,0,false);
    std::array<uint8_t,MaxMaskPixels> mask{};
    std::array<bool,2> cleared{};
    unsigned lastPainted=~0u,lastPresented=~0u;
    uint8_t presentedOpacity=0,presentedWheel=0;
    const bool handoff=wheelHandoff;
    wheelHandoff=false;

    auto present=[&](unsigned offset,uint8_t opacity,uint8_t wheelOpacity=0){
        if(offset==lastPresented&&opacity==presentedOpacity&&wheelOpacity==presentedWheel)return false;
        if(offset!=lastPainted){decodeFrame(offset,columns,mask.data());lastPainted=offset;}
        if(presentBottom([&](uint8_t* frame,unsigned index){
            if(wheelOpacity){
                for(unsigned i=0;i<ScreenBytes;++i)
                    frame[i]=uint8_t((unsigned(background[i])*wheelOpacity+127)/255);
                cleared[index]=false;
                // The departing wheel and backdrop have already been weighted.
                // Add the complementary white logo coverage over that image.
                const unsigned left=(LcdWidth-columns)/2,bottom=LcdHeight-(Top+Height);
                for(unsigned x=0;x<columns;++x){
                    auto* pixel=frame+3*((left+x)*LcdHeight+bottom);
                    for(unsigned y=0;y<Height;++y){
                        const unsigned shade=(unsigned(mask[x*Height+y])*opacity+127)/255;
                        for(unsigned k=0;k<3;++k){*pixel=uint8_t(std::min(255u,unsigned(*pixel)+shade));++pixel;}
                    }
                }
            }else{
                if(!cleared[index]){
                    std::memset(frame,0,ScreenBytes);
                    cleared[index]=true;
                }
                paintFrame(mask.data(),opacity,frame,LcdWidth,LcdHeight,columns);
            }
        })){
            lastPresented=offset;presentedOpacity=opacity;presentedWheel=wheelOpacity;shown=true;
            return true;
        }
        return false;
    };

    const auto ending=[](){return stop.load(std::memory_order_acquire);};
    // Skip the first flash if the load has already reached its last stage.
    constexpr unsigned FirstVisibleMs=50;
    if(handoff)present(first,0,255);
    for(unsigned attempt=0;!handoff&&attempt<3&&lastPresented==~0u&&!ending();++attempt){
        present(first,easeOpacity(FirstVisibleMs,FadeMs));
        if(lastPresented==~0u)svcSleepThread(RefreshDelay);
    }
    while(!ending()){
        const auto ms=elapsedMs(started);
        const auto pose=poseAt(ms+(handoff?0:FirstVisibleMs),coursePlatform);
        const uint8_t wheelOpacity=handoff&&ms<FadeMs?uint8_t(255-pose.opacity):0;
        present(frameOffset(coursePlatform,pose.frame,pose.returning),pose.opacity,wheelOpacity);
        svcSleepThread(RefreshDelay);
    }

}

void joinSpinner(){
    stop.store(true,std::memory_order_release);
    if(spinner){
        threadJoin(spinner,U64_MAX);
        threadFree(spinner);
        spinner=nullptr;
    }
}

void restoreDetailedOutput(){
    if(!details)return;
    // Return scanout to libctru before freeing either software buffer.
    for(unsigned i=0;i<4&&gspIsPresentPending(GSP_SCREEN_TOP);++i)gspWaitForVBlank1();
    if(loadingTop[0]){
        gspPresentBuffer(GSP_SCREEN_TOP,nextFrame,loadingTop[0],loadingTop[1],LcdHeight*3,loadingTopMode);
        gspWaitForVBlank1();
        for(unsigned i=0;i<4&&gspIsPresentPending(GSP_SCREEN_TOP);++i)gspWaitForVBlank1();
    }
    renderer_->setTopOutput(true);
    renderer_->setBottomOutput(true);
    details.reset();
}

}

void initializeLoadingScreen(Renderer& renderer){
    renderer_=&renderer;
    raster();
    wheel=std::make_unique<Texture>();
    if(!wheel->initRgba8(Size,Size,pixels.data(),pixels.size()))wheel.reset();
}
void shutdownLoadingScreen(){
    joinSpinner();
    restoreDetailedOutput();
    if(displayFrames[0]&&displayFrames[1]){
        // Hand the LCD back to libctru before freeing either scanout buffer.
        gfxScreenSwapBuffers(GFX_BOTTOM,false);
        for(unsigned attempts=0;attempts<3&&gspIsPresentPending(GSP_SCREEN_BOTTOM);++attempts)
            gspWaitForVBlank1();
    }
    for(auto*& target:displayFrames){
        if(target)linearFree(target);
        target=nullptr;
    }
    nextFrame=0;
    wheelHandoff=false;
    wheel.reset();
    renderer_=nullptr;
    depth=0;
    coursePlatform=WheelScope;
}
bool courseLoadingOwnsBottom(){return coursePlatform!=WheelScope;}
bool courseLoadingHasWheelHandoff(){return wheelHandoff;}
bool finishCourseLoadingBeforeIntro(void (*onFadeFrame)(std::uint8_t)){
    using namespace course_loading;
    if(!courseLoadingOwnsBottom()||!spinner)return false;
    joinSpinner();

    // GPU warmup retains the software loading cover. Once the GPU and the
    // animator are idle, the main thread owns every fade and scanout in order.
    const auto pending=[](){
        return gspIsPresentPending(GSP_SCREEN_BOTTOM)||(details&&gspIsPresentPending(GSP_SCREEN_TOP));
    };
    const auto waitForScanout=[&](){
        gspWaitForVBlank1();
        for(unsigned extra=0;extra<3&&pending();++extra)gspWaitForVBlank1();
        return !pending();
    };
    auto scan=[&](auto paint,int fadeOpacity=-1){
        for(unsigned wait=0;wait<4;++wait){
            if(presentBottom(paint)){
                if(onFadeFrame&&fadeOpacity>=0)onFadeFrame(std::uint8_t(fadeOpacity));
                return waitForScanout();
            }
            gspWaitForVBlank1();
        }
        return false;
    };
    if(details){
        while(details->entrance<=detailed_loading::ChromeScanouts){
            for(unsigned wait=0;pending()&&wait<4;++wait)gspWaitForVBlank1();
            if(!presentDetailed(details->displayedMs)||!waitForScanout())return false;
        }
    }
    if(!shown){
        // Extremely fast restarts can complete before the worker ever runs.
        // Show the first pose for one scanout so it still has a visible exit.
        scan([](uint8_t* frame,unsigned){
            std::array<uint8_t,MaxMaskPixels> mask{};
            const unsigned columns=frameWidth(coursePlatform);
            decodeFrame(frameOffset(coursePlatform,0,false),columns,mask.data());
            std::memset(frame,0,ScreenBytes);
            paintFrame(mask.data(),255,frame,LcdWidth,LcdHeight,columns);
            shown=true;
        });
    }
    if(!shown)return false;

    if(details)paintDetailedChoices(background.data(),details->displayedMs);
    else std::memcpy(background.data(),displayFrames[nextFrame^1],ScreenBytes);
    // Once the animator joins, keep a stable copy in ordinary CPU memory
    // while alternating the two buffers the display controller owns.
    std::unique_ptr<uint8_t[]> topStill;
    if(details){
        topStill.reset(new(std::nothrow) uint8_t[details->bytes()]);
        if(!topStill)return false;
        std::memcpy(topStill.get(),details->top[nextFrame^1],details->bytes());
    }
    for(unsigned step=1;step<=FadeOutScanouts;++step){
        const unsigned opacity=255-easeOpacity(step,FadeOutScanouts);
        if(!scan([&](uint8_t* frame,unsigned index){
            if(details){
                auto* top=details->top[index];
                std::memcpy(top,topStill.get(),details->bytes());
                dim(top,details->bytes(),opacity);
            }
            std::memcpy(frame,background.data(),ScreenBytes);
            dim(frame,ScreenBytes,opacity);
            if(details)detailed_loading::paintReviewChrome({frame,LcdWidth},details->decorations,
                                                           details->labels,255-opacity);
        },opacity))return false;
    }
    return true;
}

LoadingScope::LoadingScope(LoadingWheel mode):LoadingScope(WheelScope,mode,nullptr){}
LoadingScope::LoadingScope(unsigned platform,const DetailedRaceInfo* info):
    LoadingScope(platform,LoadingWheel::Normal,info){}
LoadingScope::LoadingScope(unsigned platform,LoadingWheel mode,const DetailedRaceInfo* info){
    if(!renderer_)return;
    ++depth;
    owner_=true;
    if(depth!=1)return;
    renderer_->waitForGpu();
    for(auto*& target:displayFrames)if(!target)target=static_cast<uint8_t*>(linearMemAlign(ScreenBytes,0x80));
    if(!displayFrames[0]||!displayFrames[1]){
        for(auto*& target:displayFrames){
            if(target)linearFree(target);
            target=nullptr;
        }
        return;
    }
    keepWheel=mode==LoadingWheel::CourseHandoff;
    if(platform==WheelScope){
        wheelHandoff=false;
        if(!renderer_->copyPresentedBottom(background.data()))background.fill(0);
    }
    loadingTop[0]=renderer_->loadingTop(0);
    const bool stereo=gfxIs3D();
    loadingTop[1]=stereo?renderer_->loadingTop(1):nullptr;
    if(!loadingTop[1])loadingTop[1]=loadingTop[0];
    // The SDK omits both top screen mode bits when replaying an 800px
    // framebuffer. Keep the same mode while only the lower wheel animates.
    loadingTopMode=GSP_BGR8_OES|(1u<<8)|(stereo?1u<<5:gfxIsWide()?0:1u<<6);
    prepareDetailed(std::min(platform,course_loading::EvolutionOnly),info);
    if(details){
        wheelHandoff=false;
        renderer_->setTopOutput(false);
        renderer_->setBottomOutput(false);
    }
    started=svcGetSystemTick();
    shown=false;
    stop.store(false,std::memory_order_release);
    coursePlatform=platform==WheelScope?WheelScope:std::min(platform,course_loading::EvolutionOnly);
    s32 priority=0x30;
    svcGetThreadPriority(&priority,CUR_THREAD_HANDLE);
    const int spinnerPriority=details?std::min<int>(priority+1,0x3f):std::max<int>(priority-1,0x18);
    spinner=threadCreate(details?detailedTimer:courseLoadingOwnsBottom()?courseTimer:wheelTimer,nullptr,
                         courseLoadingOwnsBottom()?24*1024:8*1024,spinnerPriority,-2,false);
    if(!spinner){
        if(details){renderer_->setTopOutput(true);renderer_->setBottomOutput(true);}
        details.reset();
        coursePlatform=WheelScope;
        wheelHandoff=false;
    }
}
LoadingScope::~LoadingScope(){
    if(!owner_||!depth||--depth)return;
    joinSpinner();
    restoreDetailedOutput();
    coursePlatform=WheelScope;
}

void drawLoadingWheel(Renderer& renderer,uint64_t waitStarted){
    if(!wheel||!wheel->ready||!waitStarted||svcGetSystemTick()-waitStarted<=WheelDelay)return;
    const float a=angle(waitStarted),c=std::cos(a),s=std::sin(a);
    constexpr float cx=300,cy=220,h=12;
    float q[4][2];
    const float local[4][2]={{-h,-h},{h,-h},{-h,h},{h,h}};
    for(unsigned i=0;i<4;++i){
        q[i][0]=cx+c*local[i][0]-s*local[i][1];
        q[i][1]=cy+s*local[i][0]+c*local[i][1];
    }
    constexpr float uv[4][2]={{0,0},{1,0},{0,1},{1,1}};
    constexpr uint32_t color[4]={~0u,~0u,~0u,~0u};
    renderer.drawScreenMaterialQuad(wheel.get(),q,uv,color,0,~0u,1);
}
}
