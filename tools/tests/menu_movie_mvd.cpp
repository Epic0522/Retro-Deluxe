// Executes the production MVD adapter against observable service/allocation
// calls. Tests ownership/seeking/tiling/failure paths, not hardware H264 pixels.
#include <mkw/movie_h264.hpp>
#include <mkw/menu_movie.hpp>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <set>
#include <atomic>
using Result=int;
constexpr int MVD_STATUS_OK=0x17000,MVD_STATUS_PARAMSET=0x17001,MVD_STATUS_BUSY=0x17002,MVD_STATUS_FRAMEREADY=0x17003,MVD_STATUS_INCOMPLETEPROCESSING=0x17004,MVD_STATUS_NALUPROCFLAG=0x17007;
constexpr int MVDMODE_VIDEOPROCESSING=1,MVD_INPUT_H264=0x20001,MVD_OUTPUT_RGB565=0x40004,MVD_DEFAULT_WORKBUF_SIZE=0x9006c8;
#define R_FAILED(x) ((x)<0)
#define MVD_CHECKNALUPROC_SUCCESS(x) ((x)==MVD_STATUS_OK||(x)==MVD_STATUS_PARAMSET||(x)==MVD_STATUS_FRAMEREADY||(x)==MVD_STATUS_INCOMPLETEPROCESSING||(x)==MVD_STATUS_NALUPROCFLAG)
struct MVDSTD_Config{unsigned width,height;std::uint16_t* output;};
struct MVDSTD_ProcessNALUnitOut{unsigned a,b,remaining_size;};
static bool isNew=true,service=false;static int initResult=0,renderResult=MVD_STATUS_OK,busy=0;static unsigned allocations=0,failAllocation=0,initializations=0,exits=0,vcl=0,flushes=0,invalidations=0;static std::set<void*> live;
static bool mvdRegistered=true;static int registrationResult=0;
static Result srvIsServiceRegistered(bool* p,const char* name){assert(!std::strcmp(name,"mvd:STD"));*p=mvdRegistered;return registrationResult;}
static Result APT_CheckNew3DS(bool* p){*p=isNew;return 0;}
static void* linearMemAlign(std::size_t bytes,std::size_t align){if(++allocations==failAllocation)return nullptr;void* p=std::aligned_alloc(align,(bytes+align-1)&~(align-1));assert(p);live.insert(p);return p;}
static void linearFree(void* p){assert(live.erase(p)==1);std::free(p);}
static Result mvdstdInit(int mode,int input,int output,unsigned work,void*){assert(!service&&mode==1&&input==0x20001&&output==0x40004&&work==0x9006c8);++initializations;if(initResult)return initResult;service=true;return 0;}
static void mvdstdExit(){assert(service);service=false;++exits;}
static void mvdstdGenerateDefaultConfig(MVDSTD_Config* c,unsigned w,unsigned h,unsigned ow,unsigned oh,std::uint32_t*,std::uint32_t* out,std::uint32_t*){assert(w==ow&&h==oh);*c={w,h,reinterpret_cast<std::uint16_t*>(out)};}
static Result mvdstdProcessVideoFrame(void* data,std::size_t bytes,unsigned flag,MVDSTD_ProcessNALUnitOut*){assert(service&&flag==0&&bytes>3);const auto* p=static_cast<unsigned char*>(data);assert(!p[0]&&!p[1]&&p[2]==1);const unsigned type=p[3]&31;if(type==1||type==5){++vcl;return MVD_STATUS_FRAMEREADY;}assert(type==7||type==8);return MVD_STATUS_PARAMSET;}
static Result mvdstdRenderVideoFrame(MVDSTD_Config* c,bool wait){assert(service&&!wait);if(busy){--busy;return MVD_STATUS_BUSY;}if(renderResult!=MVD_STATUS_OK)return renderResult;for(unsigned y=0;y<c->height;++y)for(unsigned x=0;x<c->width;++x)c->output[y*c->width+x]=(x*13)^(y*53);return MVD_STATUS_OK;}
static Result GSPGPU_FlushDataCache(void*,unsigned){++flushes;return 0;}
static Result GSPGPU_InvalidateDataCache(void*,unsigned){++invalidations;return 0;}
static void svcSleepThread(long long){}
namespace mkw {
struct MenuMovie::Impl{std::atomic<bool> closing{false};FILE* file=nullptr;movieh264::Header avc;unsigned width=0,height=0,frameBytes=0;std::vector<unsigned char> accessUnit,staging;};
#include "../../src/menu_movie_h264.inc"
}
int main(int argc,char** argv){
 assert(argc==2);using namespace mkw;MenuMovie::Impl a,b;
 for(auto* s:{&a,&b}){s->file=std::fopen(argv[1],"rb");assert(s->file&&movieh264::readHeader(s->file,s->avc));s->width=s->avc.video.width;s->height=s->avc.video.height;s->frameBytes=s->avc.video.frameBytes;s->staging.resize(s->frameBytes);}
 MvdMovieDecoder decoder;assert(decoder.decode(a,18,0,a.height/8));assert(vcl==4&&initializations==1&&live.size()==2);
 const auto initialVcl=vcl;assert(decoder.decode(a,18,2,6)&&vcl==initialVcl&&initializations==1);
 assert(decoder.decode(a,21,2,6)&&vcl==initialVcl+3&&initializations==1);
 assert(decoder.decode(a,5,0,a.height/8)&&initializations==1&&vcl==initialVcl+9);
 assert(decoder.decode(b,2,0,b.height/8)&&initializations==2);
 decoder.release(&a);assert(service&&live.size()==2);decoder.release(&b);assert(!service&&live.empty());
 const auto beforeUnavailable=initializations;mvdRegistered=false;assert(!MvdMovieDecoder::available()&&!decoder.decode(a,0,0,1)&&live.empty()&&initializations==beforeUnavailable);mvdRegistered=true;registrationResult=-1;assert(!MvdMovieDecoder::available()&&!decoder.decode(a,0,0,1)&&live.empty()&&initializations==beforeUnavailable);registrationResult=0;
 isNew=false;assert(!decoder.decode(a,0,0,1)&&live.empty());isNew=true;
 for(unsigned fail:{1u,2u}){allocations=0;failAllocation=fail;assert(!decoder.decode(a,0,0,1)&&live.empty()&&!service);}failAllocation=0;
 initResult=-5;assert(!decoder.decode(a,0,0,1)&&live.empty()&&!service);initResult=0;
 renderResult=-6;assert(!decoder.decode(a,0,0,1)&&live.empty()&&!service);renderResult=MVD_STATUS_OK;
 busy=3;assert(decoder.decode(a,0,2,6)&&!busy);a.closing.store(true);assert(!decoder.decode(a,1,0,1)&&live.empty()&&!service);a.closing.store(false);decoder.release(&a);assert(live.empty()&&!service&&flushes&&invalidations);
 std::fclose(a.file);std::fclose(b.file);
 std::printf("PASS production MVD adapter IDR seek/forward catchup/same-frame reuse, single-owner switch/release, New3DS detection, allocation/init/render failures and bounded BUSY polling, worker cache calls/tiling; actual device decode/speed/picture pending\n");
}
