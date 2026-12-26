// Executes the production renderer include with observable GPU/resource calls.
// This verifies command state and ownership, not PICA pixels or performance.
#include <mkw/dof_math.hpp>
#include <mkw/bloom_math.hpp>
#include <mkw/retail_dof_mask.hpp>
#include <mkw/dof_warp_pixels.hpp>
#include <mkw/dof_warp_shader_data.hpp>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <cstdio>
using namespace mkw;
enum {GPU_RGBA8,GPU_TEXFACE_2D,GPU_RB_DEPTH24_STENCIL8,GPU_LINEAR,GPU_NEAREST,GPU_CLAMP_TO_EDGE,C3D_Both,C3D_RGB,C3D_Alpha,GPU_TEXTURE0,GPU_TEXTURE1,GPU_PRIMARY_COLOR,GPU_CONSTANT,GPU_REPLACE,GPU_MODULATE,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_GEQUAL,GPU_ALWAYS,GPU_WRITE_COLOR,GPU_SHORT,GPU_FLOAT,GPU_GEOMETRY_PRIM};
struct C3D_Tex{unsigned width=0,height=0;void* data=nullptr;int filter=GPU_LINEAR;};
struct C3D_FrameBuf{void* depthBuf=nullptr;};
struct C3D_RenderTarget{C3D_FrameBuf frameBuf;bool ownsDepth=false;};
struct V4{float x=0,y=0,z=0,w=0;};struct Matrix{V4 r[4];};
struct Vertex{char raw[44];};struct Env{unsigned colour=0;int alphaSource=0;};
static unsigned allocation=0,failAt=0,liveTex=0,liveTarget=0,liveVertices=0,waits=0;
static bool depthEnabled=false;static int depthCompare=0,writeMask=GPU_WRITE_COLOR,blendSrc=0,blendDst=0;
static float depthScale=-1,depthOffset=0;static Env envs[6];
static C3D_RenderTarget* bound=nullptr;
static bool allocOk(){return ++allocation!=failAt;}
using u32=unsigned;
struct DVLB_s{unsigned numDVLE=2;int DVLE[2]{};};struct shaderProgram_s{bool ready=false;};
struct C3D_AttrInfo{unsigned marker=42,count=4;};struct Buffer{const void* data=nullptr;unsigned stride=0;};
static C3D_AttrInfo attribs;static Buffer buffer;static shaderProgram_s* program=nullptr;
static unsigned liveShader=0,liveProgram=0,warpBatches=0,warpFlushes=0;
static DVLB_s* DVLB_ParseFile(u32* data,unsigned bytes){assert(bytes==sizeof(DofWarpShader)&&reinterpret_cast<const void*>(data)==DofWarpShader);if(!allocOk())return nullptr;++liveShader;return new DVLB_s;}
static void DVLB_Free(DVLB_s* p){delete p;--liveShader;}
static void shaderProgramInit(shaderProgram_s* p){p->ready=true;++liveProgram;}
static void shaderProgramFree(shaderProgram_s* p){assert(p->ready);p->ready=false;--liveProgram;}
static int shaderProgramSetVsh(shaderProgram_s*,int*){return allocOk()?0:-1;}
static int shaderProgramSetGsh(shaderProgram_s*,int*,unsigned stride){assert(stride==2);return allocOk()?0:-1;}
static bool R_FAILED(int result){return result<0;}
static C3D_AttrInfo* C3D_GetAttrInfo(){return &attribs;}static void AttrInfo_Init(C3D_AttrInfo* p){*p={0,0};}
static void AttrInfo_AddLoader(C3D_AttrInfo* p,unsigned id,int type,unsigned count){assert(id==p->count&&count==2&&type==(id?GPU_FLOAT:GPU_SHORT));++p->count;}
static void C3D_SetAttrInfo(C3D_AttrInfo* p){attribs=*p;}
static void C3D_BindProgram(shaderProgram_s* p){program=p;}
static Buffer* C3D_GetBufInfo(){return &buffer;}static void BufInfo_Init(Buffer* p){*p={};}
static void BufInfo_Add(Buffer* p,const void* data,unsigned stride,unsigned count,unsigned permutation){assert(count==2&&permutation==0x10&&stride==sizeof(DofWarpVertex));*p={data,stride};}
static void C3D_DrawArrays(int,unsigned,unsigned);
static bool C3D_TexInitVRAM(C3D_Tex* t,unsigned w,unsigned h,int){if(!allocOk())return false;*t={w,h,new char};++liveTex;return true;}
static C3D_RenderTarget* C3D_RenderTargetCreateFromTex(C3D_Tex*,int,int,int d){assert(d==-1);if(!allocOk())return nullptr;++liveTarget;return new C3D_RenderTarget;}
static void C3D_FrameBufDepth(C3D_FrameBuf* f,void* p,int){f->depthBuf=p;}
static void C3D_RenderTargetDelete(C3D_RenderTarget* t){assert(!t->ownsDepth);delete t;--liveTarget;}
static void C3D_TexDelete(C3D_Tex* t){delete static_cast<char*>(t->data);t->data=nullptr;--liveTex;}
static void C3D_TexSetFilter(C3D_Tex* t,int a,int b){assert(a==b);t->filter=a;}static void C3D_TexSetWrap(C3D_Tex*,int,int){}
static void* linearAlloc(unsigned size){if(!allocOk())return nullptr;++liveVertices;return std::malloc(size);}
static void linearFree(void* p){if(p)--liveVertices;std::free(p);}
static void flushGpuData(void*,unsigned size){if(size==DofWarpPixels*sizeof(DofWarpVertex))++warpFlushes;}
static void C3D_TexEnvBufUpdate(int,int){}static void C3D_TexEnvInit(Env* e){*e={};}static Env* C3D_GetTexEnv(unsigned i){return &envs[i];}
static void C3D_TexEnvSrc(Env* e,int target,int source,int=0){if(target==C3D_Both||target==C3D_Alpha)e->alphaSource=source;}static void C3D_TexEnvFunc(Env*,int,int){}static void C3D_TexEnvColor(Env* e,unsigned c){e->colour=c;}
static void C3D_AlphaBlend(int,int,int a,int b,int,int){blendSrc=a;blendDst=b;}
static void C3D_DepthMap(bool z,float s,float o){assert(z);depthScale=s;depthOffset=o;}
static void C3D_DepthTest(bool on,int cmp,int mask){depthEnabled=on;depthCompare=cmp;writeMask=mask;}
static void C3D_StencilTest(bool on,int,int,int,int){assert(!on);}
static void sceneDepthMap(const Matrix&){C3D_DepthMap(true,-1,0);}static void uploadProjection(int,const Matrix&){}
static C3D_Tex* units[3]{};static void C3D_TexBind(unsigned unit,C3D_Tex* t){units[unit]=t;}
struct Draw {C3D_RenderTarget* target;const C3D_Tex* source;bool depth;int cmp,mask,src,dst;unsigned colour;float z,du,dv;const C3D_Tex* second;};
struct Renderer {
 C3D_Tex sceneTex_{256,512,reinterpret_cast<void*>(1)},dofCompositeTex_{},dofBlurTex_[2]{};
 C3D_Tex dofMaskTex_{},dofDepthView_{},white_{8,8,reinterpret_cast<void*>(2)};
 C3D_RenderTarget scene_,top_;C3D_RenderTarget* sceneTarget_=&scene_;
 C3D_RenderTarget* dofCompositeTarget_=nullptr;C3D_RenderTarget* dofBlurTarget_[2]{};
 C3D_RenderTarget* dofMaskTarget_=nullptr;DofMaskPlanes dofPlanes_{};DofDepthProjection dofMaskProjection_{};bool dofMaskProjectionValid_=false;
 CourseDof dofSettings_{};Vertex* dofVertices_=nullptr;unsigned dofCount_=0,dofCapacity_=0;
 DofWarpVertex* dofWarpVertices_=nullptr;DVLB_s* dofWarpShader_=nullptr;shaderProgram_s dofWarpProgram_{},program_{};
 bool dofWarpProgramReady_=false,dofWarpPixelsValid_=false;float dofWarpPhaseU_=0,dofWarpPhaseV_=0;
 struct{unsigned triangles=0,drawCalls=0;}stats_;
 bool dofRequested_=false,dofFrame_=false,dofDrawing_=false,bloomFrame_=false,spriteStateReady_=false;
 static constexpr unsigned kDofVertices=6*48*2;Matrix projection_;int projectionLoc_=0;
 std::vector<Draw> draws;unsigned blooms=0;
 Renderer(){scene_.frameBuf.depthBuf=reinterpret_cast<void*>(42);const float n=100,f=400000;projection_.r[2].z=-n/(f-n);projection_.r[2].w=-n*f/(f-n);projection_.r[3].z=-1;}
 void waitForGpu(){++waits;}bool initSceneCapture(){return true;}void flushSprites(){}
 C3D_RenderTarget* topTarget(){return &top_;}
 void bloomPass(C3D_RenderTarget* t,unsigned,unsigned){bound=t;C3D_DepthTest(false,0,GPU_WRITE_COLOR);}
 void bloomQuad(const C3D_Tex& source,unsigned sw,unsigned sh,float,float,float du,float dv,unsigned secondWidth=0,unsigned secondHeight=0,const C3D_Tex* second=nullptr){
  assert(dofDrawing_&&dofVertices_&&dofCount_+6<=dofCapacity_);dofCount_+=6;
  assert(sw<=source.height&&sh<=source.width);
  if(&source==&dofBlurTex_[0]||&source==&dofBlurTex_[1])assert(sw==source.height&&sh==source.width);
  if(second){assert(secondWidth==second->height&&secondHeight==second->width);assert(second==&dofMaskTex_);}
  draws.push_back({bound,&source,depthEnabled,depthCompare,writeMask,blendSrc,blendDst,envs[0].colour,depthOffset,du,dv,second});
 }
 void applyBloomNow(){if(dofFrame_&&dofSettings_.mode==1&&dofPlanes_.count)assert(draws.back().target==dofMaskTarget_);++blooms;bloomFrame_=false;bound=dofFrame_?dofCompositeTarget_:topTarget();}
 bool configureDof(const CourseDof*);bool initDof(bool,bool=false);void freeDof();void requestDofNow(const CourseDof&);void applyCoursePostNow();void applyDofNow();void prepareDofMaskNow();
 bool initDofWarp();void freeDofWarp();void drawDofWarp(const CourseDofWarp&);
};
static Renderer* current=nullptr;
static void C3D_DrawArrays(int mode,unsigned first,unsigned count){
 auto& r=*current;assert(mode==GPU_GEOMETRY_PRIM&&count==8000&&first%8000==0&&first+count<=DofWarpPixels);
 assert(program==&r.dofWarpProgram_&&attribs.count==2&&buffer.data==r.dofWarpVertices_);
 const bool mask=r.dofSettings_.mode==1;
 assert(bound==r.dofCompositeTarget_&&depthEnabled==!mask&&writeMask==GPU_WRITE_COLOR&&blendSrc==GPU_SRC_ALPHA&&blendDst==GPU_ONE_MINUS_SRC_ALPHA);
 assert(units[0]==&r.dofBlurTex_[1]&&units[1]==(mask?&r.dofMaskTex_:nullptr));
 assert(envs[0].alphaSource==(mask?GPU_TEXTURE1:GPU_CONSTANT));
 if(!mask)assert(depthCompare==GPU_GEQUAL&&depthOffset>0&&depthOffset<1);
 ++warpBatches;
 if(!first)r.draws.push_back({bound,units[0],depthEnabled,depthCompare,writeMask,blendSrc,blendDst,envs[0].colour,depthOffset,0,0,units[1]});
}
#include "../../src/renderer_dof.inc"
#include "../../src/renderer_dof_warp.inc"
int main(){
 Renderer r;current=&r;
 assert(r.configureDof(nullptr)&&allocation==0);r.applyCoursePostNow();assert(r.draws.empty());
 CourseDof simple=CourseDofs[0];simple.mode=2;CourseDof masked=simple;masked.mode=1;
 for(const auto& d:{simple,masked})for(unsigned fail=1;fail<=(d.mode==1?9u:7u);++fail){allocation=0;failAt=fail;assert(!r.configureDof(&d));assert(!liveTex&&!liveTarget&&!liveVertices&&!r.dofCompositeTarget_);}
 allocation=0;failAt=0;assert(r.configureDof(&simple));assert(liveTex==3&&liveTarget==3&&liveVertices==1);
 assert(!r.dofCompositeTarget_->ownsDepth&&r.dofCompositeTarget_->frameBuf.depthBuf==r.scene_.frameBuf.depthBuf);
 for(const auto& d:CourseDofs){
  const auto allocs=allocation;const bool warp=d.flags&2,sameMode=bool(r.dofMaskTarget_)==(d.mode==1)&&bool(r.dofWarpVertices_)==warp;assert(r.configureDof(&d));if(sameMode)assert(allocation==allocs);assert(liveTex==(d.mode==1?4u:3u)&&liveTarget==liveTex&&liveVertices==1+unsigned(warp));
  for(bool bloom:{false,true}){
   r.draws.clear();r.dofCount_=0;const auto firstWarpBatch=warpBatches,firstFlush=warpFlushes;
   for(unsigned eye=0;eye<2;++eye){
    // A previous scene draw can leave a second sampler bound. Mode2's warp
    // must clear it because its alpha comes from the native constant instead.
    units[1]=&r.white_;
    const auto first=r.draws.size();r.requestDofNow(d);r.dofFrame_=r.dofRequested_;r.dofRequested_=false;r.bloomFrame_=bloom;
    r.applyCoursePostNow();assert(!r.dofFrame_&&!r.bloomFrame_&&!r.dofDrawing_);
    const auto end=r.draws.size();const unsigned maskDraws=d.mode==1?r.dofPlanes_.count+2:0;assert(end-first==d.taps+3+unsigned(!bloom)+maskDraws);
    if(d.mode==1){assert(r.dofMaskTarget_->frameBuf.depthBuf==r.dofBlurTex_[0].data);assert(r.dofDepthView_.data==r.scene_.frameBuf.depthBuf);assert(r.dofDepthView_.filter==GPU_NEAREST&&r.sceneTex_.filter==GPU_LINEAR);assert(r.draws[first].source==&r.dofDepthView_&&r.draws[first].target==r.dofBlurTarget_[0]);}
    const auto& capture=r.draws[first+maskDraws+unsigned(!bloom)];assert(capture.source==&r.sceneTex_&&capture.target==r.dofBlurTarget_[0]);
    unsigned depths=0;
    for(unsigned i=first;i<end;++i){const auto& q=r.draws[i];assert(q.mask==GPU_WRITE_COLOR);if(q.depth){++depths;assert(q.target==(d.mode==1?r.dofMaskTarget_:r.dofCompositeTarget_)&&q.cmp==GPU_GEQUAL);if(d.mode==2)assert(q.source==&r.dofBlurTex_[1]&&q.src==GPU_SRC_ALPHA&&q.dst==GPU_ONE_MINUS_SRC_ALPHA&&q.colour==d.farAlpha<<24);else assert(q.source==&r.white_&&q.src==GPU_ONE&&q.dst==GPU_ZERO);assert(q.z>0&&q.z<1);}}
    assert(depths==(d.mode==2?1:r.dofPlanes_.count));assert(r.draws.back().source==&r.dofCompositeTex_&&r.draws.back().target==r.topTarget());assert(depthScale==-1&&depthOffset==0);
    if(d.mode==1)assert(r.draws[end-2].source==&r.dofBlurTex_[1]&&r.draws[end-2].second==&r.dofMaskTex_&&!r.draws[end-2].depth);
    const auto count=r.draws.size();r.applyCoursePostNow();assert(r.draws.size()==count);
    if(warp){assert(program==&r.program_&&attribs.marker==42&&attribs.count==4);assert(r.dofWarpVertices_[0].x==0&&r.dofWarpVertices_[DofWarpPixels-1].y==239);}
   }
   assert(warpBatches-firstWarpBatch==(warp?24u:0u));
   if(warp)assert(warpFlushes-firstFlush<=1); // right eye never modifies shared pixels
  }
 }
 CourseDof beyond=simple;beyond.focus=800000;r.configureDof(&beyond);r.requestDofNow(beyond);r.dofFrame_=true;r.draws.clear();r.dofCount_=0;r.applyCoursePostNow();assert(r.draws.size()==2);for(const auto& d:r.draws)assert(!d.depth);
 beyond.mode=1;r.configureDof(&beyond);r.requestDofNow(beyond);r.dofFrame_=true;r.draws.clear();r.dofCount_=0;r.applyCoursePostNow();assert(!r.dofPlanes_.count&&r.draws.size()==2);
 assert(r.configureDof(nullptr));assert(!liveTex&&!liveTarget&&!liveVertices&&!r.dofCompositeTarget_&&!r.dofVertices_);
 CourseDof warp=*courseDof(CourseDofWarps[0].archive);
 for(unsigned fail=1;fail<=13;++fail){allocation=0;failAt=fail;assert(!r.configureDof(&warp));assert(!liveTex&&!liveTarget&&!liveVertices&&!liveShader&&!liveProgram);}
 auto mode2Warp=warp;mode2Warp.mode=2;
 for(unsigned fail=1;fail<=11;++fail){allocation=0;failAt=fail;assert(!r.configureDof(&mode2Warp));assert(!liveTex&&!liveTarget&&!liveVertices&&!liveShader&&!liveProgram);}
 failAt=0;allocation=0;assert(r.configureDof(&warp));r.dofCount_=0;r.dofFrame_=true;r.requestDofNow(warp);r.applyCoursePostNow();const auto previous=r.dofWarpVertices_[0].u;const auto flush=warpFlushes;
 auto next=warp;next.phaseU=.35f;next.phaseV=-.65f;r.requestDofNow(next);next.phaseU=100;next.phaseV=100; // command owns values
 r.dofCount_=0;r.dofFrame_=true;r.applyCoursePostNow();assert(warpFlushes==flush+1&&r.dofWarpVertices_[0].u!=previous);
 assert(r.configureDof(nullptr)&&!liveTex&&!liveTarget&&!liveVertices&&!liveShader&&!liveProgram);
 r.freeDof();assert(!liveTex&&!liveTarget&&!liveVertices);
 std::printf("PASS production DOF renderer%zu profiles x Bloom/off x two eyes,7/9/11/13 allocation failures, warp12 batches/eye, immutable stereo cache/value snapshot, mode1 mask/mode2 constant alpha and depth, cleared unused sampler, shader/attributes restored, depth ownership/no writes, composition and teardown; GPU pixels/performance pending\n",std::size(CourseDofs));
}
