#include <mkw/renderer.hpp>
#include <mkw/player_shadow.hpp>
#include <mkw/scene_shadow.hpp>
#include <mkw/rainbow_shadow.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
namespace mkw {
namespace {
// Preselect the supporting corner once per projection instead of testing
// three signs for every visited node, block and triangle. Match ClipFrustum's
// PICA planes, sum order and outward slack, including cancellation at z=0.
struct ReceiverClip : ClipFrustum {
 struct Plane {
  Vec3 Bounds::*bx;
  Vec3 Bounds::*by;
  Vec3 Bounds::*bz;
  float x,y,z,w;
  bool outside(const Bounds& b)const{
   const float dx=x*(b.*bx).x,dy=y*(b.*by).y,dz=z*(b.*bz).z;
   const float distance=dx+dy+dz+w;
   return distance < -1e-5f*(std::fabs(dx)+std::fabs(dy)+std::fabs(dz)+std::fabs(w)+1.f);
  }
 };
 Plane planes[6];
 explicit ReceiverClip(const float* m):ClipFrustum(m){
  auto corner=[](float v){return v>=0.f?&Bounds::maximum:&Bounds::minimum;};
  for(unsigned i=0;i<6;++i){
   const auto* row=m+4*(i/2);
   auto coeff=[&](unsigned j){return i==5?-row[j]:(i&1)?m[12+j]-row[j]:m[12+j]+row[j];};
   const float x=coeff(0),y=coeff(1),z=coeff(2);
   planes[i]={corner(x),corner(y),corner(z),x,y,z,coeff(3)};
  }
 }
 bool intersects(const Bounds& b,unsigned mask=AllPlanes)const{
  for(mask&=AllPlanes;mask;mask&=mask-1){
   if(planes[__builtin_ctz(mask)].outside(b))return false;
  }
  return true;
 }
};
// Resolve the actual static receiving geometry under the racer before drawing.
// Placement hint only: never use a center ray to hide/switch the whole shadow.
bool hasPlayerReceiver(const Model* const* models,unsigned count,Vec3 origin,Vec3& ground,Vec3& normal,float startHeight=120.f,float* visibleTop=nullptr,float topLimit=512.f,float* roadOpacity=nullptr){
 const Vec3 start=origin+Vec3{0,startHeight,0};
 const float ceiling=visibleTop?std::max(start.y,origin.y+topLimit):start.y;
 float nearest=1920.f,opacityDistance=128.f;bool eligible=false,opacityIsRoad=false;
 auto covers=[&](Vec3 lo,Vec3 hi){return start.x>=lo.x&&start.x<=hi.x&&start.z>=lo.z&&start.z<=hi.z&&hi.y>=start.y-nearest&&lo.y<=ceiling;};
 auto coversColumn=[&](const Bounds& bounds){
  const float pad=1.e-5f*(std::fabs(start.x)+std::fabs(start.z)+std::fabs(bounds.minimum.x)+std::fabs(bounds.maximum.x)+std::fabs(bounds.minimum.z)+std::fabs(bounds.maximum.z)+1.f);
  return start.x>=bounds.minimum.x-pad&&start.x<=bounds.maximum.x+pad&&start.z>=bounds.minimum.z-pad&&start.z<=bounds.maximum.z+pad;
 };
 for(unsigned i=0;i<count;++i){
  const auto& model=*models[i];if(!covers(model.minimum,model.maximum))continue;
  for(unsigned j=model.firstShadowReceiver;j<model.visibility.size();++j){
   const auto& sub=model.submeshes[j];
   // Blended light sheets are not the solid surface below the racer.
   const bool roadFade=(sub.lighting&rainbowShadow::Flag)!=0;
   if((sub.flags&2)&&!roadFade&&!playerShadow::receives(sub.flags))continue;
   // Authored road overlays do not replace their underlying solid receiver.
   // In particular a no-depth-write decal must not flip the whole racer to
   // the fallback just because it is tied with / above the road triangle.
   if(!playerShadow::receives(sub.flags)&&
      (sub.lighting&(retail::CoplanarLayer|retail::RaisedRoadLayer)))continue;
   auto triangle=[&](unsigned n){
     const Vec3 a=model.vertices[model.indices[n]].position;
     const Vec3 b=model.vertices[model.indices[n+1]].position;
     const Vec3 c=model.vertices[model.indices[n+2]].position;
     const Vec3 ab=b-a,ac=c-a;
     const float det=ab.x*ac.z-ab.z*ac.x;if(std::fabs(det)<1e-5f)return;
     const float x=start.x-a.x,z=start.z-a.z;
     const float u=(x*ac.z-z*ac.x)/det,v=(ab.x*z-ab.z*x)/det;
     if(u<0||v<0||u+v>1)return;
     const float y=a.y+u*ab.y+v*ac.y;
     if(visibleTop&&y<=ceiling&&playerShadow::receives(sub.flags))*visibleTop=std::max(*visibleTop,y);
     // Alpha lookup tolerates the same small mesh/KCL height offsets as
     // receiver placement, including a surface just above the floor ray.
     const float opacityError=std::fabs(y-(start.y-4.f));
     if(roadOpacity&&(opacityError<opacityDistance-.1f||
        (roadFade&&!opacityIsRoad&&opacityError<=opacityDistance+.1f))){
      opacityDistance=opacityError;opacityIsRoad=roadFade;
      const float a0=model.vertices[model.indices[n]].color[3];
      const float a1=model.vertices[model.indices[n+1]].color[3];
      const float a2=model.vertices[model.indices[n+2]].color[3];
      *roadOpacity=roadFade?(a0+u*(a1-a0)+v*(a2-a0))/255.f:1.f;
     }
     const float distance=start.y-y;
     if(distance>=0&&(distance<nearest||(roadFade&&distance<=nearest+.1f))){nearest=distance;eligible=roadFade||playerShadow::receives(sub.flags);
      ground={start.x,start.y-distance,start.z};normal=normalized(cross(ab,ac));
      if(normal.y<0)normal=-normal;}
   };
   if(model.supportOrder.size()==model.indexCount/3&&model.contactVisibility.size()==model.visibility.size()){
    // Spatial selection narrows the ray first. Sorting source offsets retains
    // the authored same-height, alpha and parent-block traversal decisions.
    static thread_local std::vector<uint32_t> candidates;
    candidates.clear();
    visitVisibilityBlocks(model.contactVisibility[j],coversColumn,[&](const VisibilityBlock& block){
     for(unsigned at=block.indices.first;at<block.indices.first+block.indices.count;at+=3){
      const Vec3 a=model.vertices[model.contactIndices[at]].position;
      const Vec3 b=model.vertices[model.contactIndices[at+1]].position;
      const Vec3 c=model.vertices[model.contactIndices[at+2]].position;
      Bounds bounds{a,a};bounds.include(b);bounds.include(c);
      // A block intersecting the floor ray may contain many unrelated
      // triangles. Preserve the column's rounding slack before sorting
      // only the source offsets that can actually cover that ray.
      if(coversColumn(bounds))candidates.push_back(model.supportOrder[at/3]);
     }
    });
    std::sort(candidates.begin(),candidates.end());
    unsigned parent=~0u;bool accepted=false;
    for(unsigned n:candidates){
     const unsigned next=(n-sub.first)/384;
     if(next!=parent){
      parent=next;const auto& block=model.visibility[j].blocks[parent];
      accepted=covers(block.bounds.minimum,block.bounds.maximum);
     }
     if(accepted)triangle(n);
    }
   }else{
    for(const auto& block:model.visibility[j].blocks){
     if(!covers(block.bounds.minimum,block.bounds.maximum))continue;
     for(unsigned n=block.indices.first;n+2<block.indices.first+block.indices.count;n+=3)triangle(n);
    }
   }
  }
 }
 return eligible;
}
void freeShadowTarget(C3D_Tex& texture,C3D_RenderTarget*& target){
 if(target)C3D_RenderTargetDelete(target);
 target=nullptr;
 if(texture.data)C3D_TexDelete(&texture);
 texture={};
}

bool initShadowTarget(C3D_Tex& texture,C3D_RenderTarget*& target,unsigned size,bool depth){
 if(!C3D_TexInitVRAM(&texture,size,size,GPU_RGBA8))return false;
 const auto format=depth?C3D_DEPTHTYPE(GPU_RB_DEPTH16):C3D_DEPTHTYPE(-1);
 target=C3D_RenderTargetCreateFromTex(&texture,GPU_TEXFACE_2D,0,format);
 if(!target){freeShadowTarget(texture,target);return false;}
 C3D_TexSetFilter(&texture,GPU_LINEAR,GPU_LINEAR);
 C3D_TexSetWrap(&texture,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
 texture.border=0;
 return true;
}
}

void Renderer::filterShadowCapture(C3D_RenderTarget* destination,bool point){
 // Blur premultiplied light depth and coverage with the same weights.
 // Three symmetric bilinear taps broaden the rim while solid texels stay 255.
 C3D_FrameDrawOn(destination);
 C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,destination->frameBuf.width,destination->frameBuf.height);
 C3D_Mtx projection,identity;
 Mtx_Ortho(&projection,0,1,0,240,-1,1,false);
 Mtx_Identity(&identity);
 C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,projectionLoc_,&projection);
 C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,modelViewLoc_,&identity);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,skinnedLoc_,false);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,skinnedNormalsLoc_,false);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,playerShadowProjectLoc_,true);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,environmentTexture2Loc_,true);
 const float inverseSize=1.f/float(shadowFilterSource_.width);
 const float span=float(destination->frameBuf.width)*inverseSize;
 const float radius=(point?1.15f:1.f)*inverseSize;
 const float x=radius*.8660254f;
 C3D_FVUnifSet(GPU_VERTEX_SHADER,envRowLoc_[0],span,0,0,0);
 C3D_FVUnifSet(GPU_VERTEX_SHADER,envRowLoc_[1],0,span/240.f,0,radius);
 C3D_FVUnifSet(GPU_VERTEX_SHADER,envRowLoc_[2],0,0,0,1);
 C3D_FVUnifSet(GPU_VERTEX_SHADER,uv1RowLoc_[0],span,0,0,x);
 C3D_FVUnifSet(GPU_VERTEX_SHADER,uv1RowLoc_[1],0,span/240.f,0,-.5f*radius);
 C3D_FVUnifSet(GPU_VERTEX_SHADER,normalRowLoc_[0],span,0,0,-x);
 C3D_FVUnifSet(GPU_VERTEX_SHADER,normalRowLoc_[1],0,span/240.f,0,-.5f*radius);
 C3D_FVUnifSet(GPU_VERTEX_SHADER,shadowReceiverFadeLoc_,1,0,0,0);

 C3D_AlphaTest(false,GPU_ALWAYS,0);
 C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);
 C3D_TexEnvBufUpdate(C3D_Both,0);
 for(unsigned stage=0;stage<6;++stage)C3D_TexEnvInit(C3D_GetTexEnv(stage));
 auto* pair=C3D_GetTexEnv(0);
 C3D_TexEnvColor(pair,0x80808080u);
 C3D_TexEnvSrc(pair,C3D_Both,GPU_TEXTURE0,GPU_TEXTURE1,GPU_CONSTANT);
 C3D_TexEnvFunc(pair,C3D_Both,GPU_INTERPOLATE);
 auto* mean=C3D_GetTexEnv(1);
 C3D_TexEnvColor(mean,0xaaaaaaaau);
 C3D_TexEnvSrc(mean,C3D_Both,GPU_PREVIOUS,GPU_TEXTURE2,GPU_CONSTANT);
 C3D_TexEnvFunc(mean,C3D_Both,GPU_INTERPOLATE);
 for(unsigned unit=0;unit<3;++unit)C3D_TexBind(unit,&shadowFilterSource_);
 auto* attributes=C3D_GetAttrInfo();AttrInfo_Init(attributes);
 AttrInfo_AddLoader(attributes,0,GPU_FLOAT,3);AttrInfo_AddLoader(attributes,1,GPU_FLOAT,3);
 AttrInfo_AddLoader(attributes,2,GPU_FLOAT,4);AttrInfo_AddLoader(attributes,3,GPU_UNSIGNED_BYTE,4);
 auto* buffer=C3D_GetBufInfo();BufInfo_Init(buffer);
 BufInfo_Add(buffer,overlay_+2*kOverlayCapacity,sizeof(Vertex),4,0x3210);
 C3D_DrawArrays(GPU_TRIANGLES,0,6);stats_.triangles+=2;++stats_.drawCalls;
 for(unsigned unit=0;unit<3;++unit)C3D_TexBind(unit,nullptr);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,playerShadowProjectLoc_,false);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,environmentTexture2Loc_,false);
}

bool Renderer::configurePlayerShadow(bool enabled,bool pointOnly){
 auto configureContact=[&]{
  if(pointOnly){playerContactTex_.reset();return;}
  if(playerContactTex_.ready)return;
  // One shared soft contact decal for every wheel/vehicle, generated once.
  std::array<uint8_t,32*32*4> pixels{};
  for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x){
   const float dx=(float(x)-15.5f)/14.5f,dy=(float(y)-15.5f)/14.5f;
   // Coverage, not final opacity: contact and silhouette share the final 112/255 shade.
   // Keep the tire footprint solid; feather only the outer rim.
   // A centre-only peak left the visible contact beside the tire too pale.
   const float t=std::clamp((1.f-std::sqrt(dx*dx+dy*dy))/.35f,0.f,1.f);
   pixels[(y*32+x)*4+3]=uint8_t(std::round(255.f*t*t*(3.f-2.f*t)));
  }
  // If the optional decal allocation fails, the accepted dynamic shadow stays.
  playerContactTex_.initRgba8(32,32,pixels.data(),pixels.size());
 };
 if(enabled&&playerShadowTarget_){
  if(pointOnly==playerShadowPointOnly_)return true;
  waitForGpu();
  playerShadowPointOnly_=pointOnly;
  configureContact();
  if(pointOnly){linearFree(shadowIndices_);shadowIndices_=nullptr;shadowIndexUsed_=0;}
  else if(!shadowIndices_)shadowIndices_=static_cast<uint16_t*>(linearAlloc(ShadowIndexCapacity*sizeof(uint16_t)));
  return true;
 }
 playerShadowPointOnly_=enabled&&pointOnly;
 waitForGpu();
 if(!enabled){
  linearFree(shadowIndices_);shadowIndices_=nullptr;shadowIndexUsed_=0;
  configureSceneShadow(false);
  freeShadowTarget(actorShadowTex_,actorShadowTarget_);
  freeShadowTarget(playerShadowTex_,playerShadowTarget_);
  freeShadowTarget(shadowFilterSource_,shadowFilterTarget_);
  playerShadowRoadOpacity_=1.f;
  playerShadowReceiver_=playerShadowBuried_=playerShadowPointSupport_=false;
  playerShadowBuriedEnter_=playerShadowBuriedExit_=0;
  playerShadowGround_=playerShadowLastOrigin_={};playerShadowGroundNormal_={0,1,0};
  if(playerShadowClipTex_.data)C3D_TexDelete(&playerShadowClipTex_);
  playerShadowClipTex_={};playerContactTex_.reset();playerShadowDepthTex_.reset();playerShadowFadeTex_.reset();return true;
 }
 const unsigned size=playerShadow::Size;
 initShadowTarget(shadowFilterSource_,shadowFilterTarget_,size,true);
 if(!initShadowTarget(playerShadowTex_,playerShadowTarget_,size,!shadowFilterTarget_)){
  freeShadowTarget(shadowFilterSource_,shadowFilterTarget_);
  if(!initShadowTarget(playerShadowTex_,playerShadowTarget_,size,true))return false;
 }
 if(!C3D_TexInit(&playerShadowClipTex_,8,8,GPU_RGBA8)){
  configurePlayerShadow(false);return false;
 }
 // Range coverage also supplies the accepted 112/255 shadow opacity.
 std::memset(playerShadowClipTex_.data,112,8*8*4);
 GSPGPU_FlushDataCache(playerShadowClipTex_.data,8*8*4);
 C3D_TexSetFilter(&playerShadowClipTex_,GPU_NEAREST,GPU_NEAREST);
 C3D_TexSetWrap(&playerShadowClipTex_,GPU_CLAMP_TO_BORDER,GPU_CLAMP_TO_BORDER);
 playerShadowClipTex_.border=0;
 // Receiver depth must be sampled after interpolation: PICA clamps primary
 // vertex colors before interpolation, corrupting large road triangles.
 std::vector<uint8_t> depthPixels(256*8*4);
 for(unsigned y=0;y<8;++y)for(unsigned x=0;x<256;++x){
  const auto at=(y*256+x)*4;depthPixels[at]=uint8_t(x);depthPixels[at+3]=255;
 }
 if(!playerShadowDepthTex_.initRgba8(256,8,depthPixels.data(),depthPixels.size())){
  configurePlayerShadow(false);return false;
 }
 C3D_TexSetFilter(&playerShadowDepthTex_.gpu,GPU_LINEAR,GPU_LINEAR);
 C3D_TexSetWrap(&playerShadowDepthTex_.gpu,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
 // Same bounded clip as normal shadows, with an immutable alpha ramp.
 // Sampling the original road vertex alpha gives a spatial fade at exactly
 // the authored transparent sections, shared by the silhouette and wheel AO.
 auto& fadePixels=depthPixels;
 std::fill(fadePixels.begin(),fadePixels.end(),0);
 for(unsigned y=0;y<256;++y)for(unsigned x=0;x<8;++x)
  fadePixels[(y*8+x)*4+3]=uint8_t(std::round(112.f*float(255-y)/255.f));
 if(!playerShadowFadeTex_.initRgba8(8,256,fadePixels.data(),fadePixels.size())){
  configurePlayerShadow(false);return false;
 }
 C3D_TexSetFilter(&playerShadowFadeTex_.gpu,GPU_LINEAR,GPU_LINEAR);
 C3D_TexSetWrap(&playerShadowFadeTex_.gpu,GPU_CLAMP_TO_BORDER,GPU_CLAMP_TO_EDGE);
 playerShadowFadeTex_.gpu.border=0;
 configureContact();
 if(!pointOnly&&!shadowIndices_)shadowIndices_=static_cast<uint16_t*>(linearAlloc(ShadowIndexCapacity*sizeof(uint16_t)));
 // A separate capture preserves the player's texture for the second eye.
 // Optional allocation failure keeps the original Lakitu volume available.
 initShadowTarget(actorShadowTex_,actorShadowTarget_,size,!shadowFilterTarget_);
 return true;
}
bool Renderer::configureSceneShadow(bool enabled){
 if(enabled&&sceneShadowReady())return true;
 waitForGpu();
 if(!enabled){
  for(unsigned i=0;i<sceneShadowTarget_.size();++i){
   freeShadowTarget(sceneShadowTex_[i],sceneShadowTarget_[i]);
   sceneShadowCapture_[i]={};
  }
  return true;
 }
 const unsigned size=sceneShadow::MapSize;
 for(unsigned i=0;i<sceneShadowTarget_.size();++i){
  if(sceneShadowTarget_[i])continue;
  if(!initShadowTarget(sceneShadowTex_[i],sceneShadowTarget_[i],size,!shadowFilterTarget_))break;
 }
 return !enabled||sceneShadowReady();
}
void Renderer::playerShadowNow(const ShadowCaster* casters,unsigned count,const Model* const* receivers,unsigned receiverCount,Vec3 origin,Vec3 lightDirection,float scale,const ShadowVolume* fallback,const ShadowReceiver* objects,unsigned objectCount,bool actor,const SceneShadowLight* point,float opacity,unsigned pointSlot,bool updateSupport){
 // The judge has an independent capture, and must never overwrite the
 // player's support/snow/fade history. Restore it even on an early return.
 if(actor&&!actorShadowTarget_){if(fallback)shadowVolumesNow(fallback,1,.5f,actor&&!shadowUnion_?1:0);return;}
 if(point&&(!sceneShadowReady(pointSlot)||opacity<=0.f))return;
 const auto savedGround=playerShadowGround_,savedNormal=playerShadowGroundNormal_,savedOrigin=playerShadowLastOrigin_;
 const bool savedReceiver=playerShadowReceiver_,savedBuried=playerShadowBuried_,savedPointSupport=playerShadowPointSupport_;
 const auto savedEnter=playerShadowBuriedEnter_,savedExit=playerShadowBuriedExit_;
 const float savedOpacity=playerShadowRoadOpacity_;
 auto restore=[&](void*){if(actor){
  std::swap(playerShadowTex_,actorShadowTex_);std::swap(playerShadowTarget_,actorShadowTarget_);
  playerShadowGround_=savedGround;playerShadowGroundNormal_=savedNormal;playerShadowLastOrigin_=savedOrigin;
  playerShadowReceiver_=savedReceiver;playerShadowBuried_=savedBuried;playerShadowPointSupport_=savedPointSupport;
  playerShadowBuriedEnter_=savedEnter;playerShadowBuriedExit_=savedExit;playerShadowRoadOpacity_=savedOpacity;
 }if(point){std::swap(playerShadowTex_,sceneShadowTex_[pointSlot]);std::swap(playerShadowTarget_,sceneShadowTarget_[pointSlot]);}};
 std::unique_ptr<void,decltype(restore)> guard(this,restore);
 if(actor){
  std::swap(playerShadowTex_,actorShadowTex_);std::swap(playerShadowTarget_,actorShadowTarget_);
  playerShadowGround_={origin.x,fallback?fallback->transform.r[1].w-100.f:origin.y-300.f,origin.z};
  playerShadowGroundNormal_={0,1,0};playerShadowReceiver_=true;playerShadowBuried_=false;playerShadowRoadOpacity_=1.f;
 }
 if(point){std::swap(playerShadowTex_,sceneShadowTex_[pointSlot]);std::swap(playerShadowTarget_,sceneShadowTarget_[pointSlot]);}
 // Like the authored volume shadow, visibility follows the racer and the
 // already rendered scene depth. The center ray only places contacts and
 // rejects an entered snow shell; missing one triangle never hides the pass.
 const bool movingSupport=count&&casters[0].movingSupport;
#ifndef MKW_RELEASE
 const auto supportStart=svcGetSystemTick();
#endif
 if(!actor&&(!point||updateSupport)&&!eye_&&!bottomWorldPass_){
  if(length(origin-playerShadowLastOrigin_)>512.f){
   playerShadowReceiver_=false;playerShadowBuried_=false;
   playerShadowBuriedEnter_=playerShadowBuriedExit_=0;
  }
  playerShadowLastOrigin_=origin;
  Vec3 supportNormal{};float supportY=0,maxRadius=0,wheelCenterY=0;unsigned supports=0;
  for(unsigned i=0;i<count;++i){const auto& c=casters[i];
   maxRadius=std::max(maxRadius,c.contactRadius);
   if(!c.wheelContact||c.contactRadius<=0||c.contactNormal.y<=.2f)continue;
   const Vec3 n=c.contactNormal,p=c.contactCenter-n*c.contactRadius;
   supportY+=p.y-(n.x*(origin.x-p.x)+n.z*(origin.z-p.z))/n.y;
   supportNormal+=n;wheelCenterY+=c.contactCenter.y;++supports;
  }
  if(supports){supportY/=float(supports);wheelCenterY/=float(supports);supportNormal=normalized(supportNormal);}
  Vec3 candidate{},candidateNormal{};float topY=-1.e30f,roadOpacity=1.f;
  const float startHeight=supports?supportY+4.f-origin.y:120.f;
  const bool found=!movingSupport&&hasPlayerReceiver(receivers,receiverCount,origin,candidate,candidateNormal,
      startHeight,&topY,std::max(32.f,maxRadius*2.5f),&roadOpacity);
  // A point projection needs a visible road at the actual collision support.
  // A lower floor beneath glass must not turn the surrounding walls into a receiver.
  playerShadowPointSupport_=movingSupport||(found&&roadOpacity>.01f&&(!supports||
      std::fabs(candidate.y-supportY)<=playerShadow::contactHeightTolerance()));
  // A material boundary may change alpha abruptly even though its triangle
  // interpolation is smooth. Ease the actual support opacity once per frame.
  playerShadowRoadOpacity_+=(std::clamp(roadOpacity,0.f,1.f)-playerShadowRoadOpacity_)*.15f;
  if(supports){
   // The actual collision support wins over a lower floor hit when a road
   // seam or suspension offset puts the center ray just below the surface.
   playerShadowGround_={origin.x,supportY,origin.z};playerShadowGroundNormal_=supportNormal;
   if(found&&std::fabs(candidate.y-supportY)<=playerShadow::contactHeightTolerance()){
    playerShadowGround_=candidate;playerShadowGroundNormal_=candidateNormal;
   }else if(!movingSupport&&topY>=supportY-4.f&&topY<=supportY+8.f){
    playerShadowGround_.y=topY;
   }
   playerShadowReceiver_=true;
   // An enclosing shell must sit above the wheel centres AND have a
   // distinct lower rendered support. A road/KCL offset alone is not snow.
   // Retain the existing temporal hysteresis, without using it as visibility.
   if(movingSupport){playerShadowBuried_=false;playerShadowBuriedEnter_=playerShadowBuriedExit_=0;}
   else if(found&&candidate.y<topY-8.f&&topY>wheelCenterY){
    playerShadowBuriedExit_=0;
    if(++playerShadowBuriedEnter_>=3)playerShadowBuried_=true;
   }else{
    playerShadowBuriedEnter_=0;
    if(++playerShadowBuriedExit_>=3)playerShadowBuried_=false;
   }
  }else if(found&&!playerShadowBuried_){
   playerShadowGround_=candidate;playerShadowGroundNormal_=candidateNormal;playerShadowReceiver_=true;
  }else if(!playerShadowReceiver_){
   playerShadowGround_=origin-Vec3{0,std::max(40.f,maxRadius),0};playerShadowGroundNormal_={0,1,0};
   playerShadowReceiver_=true;
  }
 }
#ifndef MKW_RELEASE
 renderMetrics.shadowSupportMs+=float((svcGetSystemTick()-supportStart)*1000.0/SYSCLOCK_ARM11);
#endif
 if(point&&(!playerShadowPointSupport_||playerShadowBuried_||dot(playerShadowGroundNormal_,point->projectionPosition()-playerShadowGround_)<=4.f))return;
 const bool softTerrain=playerShadowBuried_;
 if(!playerShadowTarget_||!count){if(fallback&&!softTerrain)shadowVolumesNow(fallback,1,.5f,actor&&!shadowUnion_?1:0);return;}
 flushSprites();retailEndSubmesh();resetMaterialUniforms();
 // Isolated projection passes must not inherit scrolling road/object UVs.
 // Otherwise the contact pass samples a shifted silhouette, marks its stencil,
 // then rejects the correctly projected receiver beneath it.
 C3D_FVUnifSet(GPU_VERTEX_SHADER,uvScrollLoc_,0,0,0,0);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,environmentTexture2Loc_,false);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,environmentPrimaryLoc_,false);
 float extent=std::max(320.f,320.f*scale);
 auto casterCorners=[&](auto include){
  for(unsigned i=0;i<count;++i){
   const auto& caster=casters[i];if(!caster.model)continue;
   const auto bounds=caster.hasBounds?caster.bounds:Bounds{caster.model->minimum,caster.model->maximum};
   for(unsigned corner=0;corner<8;++corner){
    const Vec3 p{corner&1?bounds.maximum.x:bounds.minimum.x,corner&2?bounds.maximum.y:bounds.minimum.y,corner&4?bounds.maximum.z:bounds.minimum.z};
    const auto& m=caster.transform;
    include(Vec3{m.r[0].x*p.x+m.r[0].y*p.y+m.r[0].z*p.z+m.r[0].w,
                 m.r[1].x*p.x+m.r[1].y*p.y+m.r[1].z*p.z+m.r[1].w,
                 m.r[2].x*p.x+m.r[2].y*p.y+m.r[2].z*p.z+m.r[2].w});
   }
  }
 };
 Vec3 projectionSource=point?point->projectionPosition():Vec3{};
 if(point){
  float casterTop=dot(origin-playerShadowGround_,playerShadowGroundNormal_);
  casterCorners([&](Vec3 p){
   extent=std::max(extent,length(p-origin)+16.f*scale);
   casterTop=std::max(casterTop,dot(p-playerShadowGround_,playerShadowGroundNormal_));
  });
  if(point->kind==3){
   projectionSource=point->longestBlastProjection(playerShadowGround_,playerShadowGroundNormal_,casterTop,scale);
  }else{
   // Use Grumble Volcano's authored unit-height reach as the fixed standard.
   // Elevating only the projection eye preserves each complete silhouette
   // and the source's direction within the current support plane.
   const Vec3 normal=playerShadowGroundNormal_;
   const float originalHeight=dot(projectionSource-playerShadowGround_,normal);
   const float maxSlope=playerShadow::VolcanoLengthPerHeight*sceneShadow::MaxLengthMultiplier;
   const float clearance=std::max(1.f,scale);
   float height=originalHeight;
   casterCorners([&](Vec3 p){
    const Vec3 ray=p-projectionSource;
    const Vec3 tangent=ray-normal*dot(ray,normal);
    const float casterHeight=dot(p-playerShadowGround_,normal);
    height=std::max(height,casterHeight+std::max(clearance,length(tangent)/maxSlope));
   });
   if(height>originalHeight){
    const float guard=std::max(.25f,height*.0001f);
    projectionSource+=normal*(height-originalHeight+guard);
   }
  }
 }
 Vec3 direction=point?normalized(origin-projectionSource,{0,-1,0}):playerShadow::directionOnSupport(lightDirection,playerShadowGroundNormal_);
 unsigned captureSize=point?(point->kind<2?sceneShadow::CaptureSize:sceneShadow::MapSize):playerShadow::Size;
 float textureScale=point?float(captureSize)/float(sceneShadow::MapSize):1.f;
 float lightDistance=point?length(origin-projectionSource):1600.f;
 const Vec3 eye=point?projectionSource:origin-direction*lightDistance;
 // R carries caster light-depth; A remains the exact existing silhouette.
 // Match the span to racer scale so small/large states retain precision.
 float depthSpan=std::max(1024.f,1024.f*scale);
 C3D_Mtx lightView,lightProjection;
 const Vec3 lightUp=std::fabs(direction.y)>.98f?Vec3{0,0,1}:Vec3{0,1,0};
 Mtx_LookAt(&lightView,FVec3_New(eye.x,eye.y,eye.z),FVec3_New(origin.x,origin.y,origin.z),FVec3_New(lightUp.x,lightUp.y,lightUp.z),false);
 if(point){
  // Fit actual receiver depth to retain the complete projected silhouette.
  float farDistance=lightDistance+extent;
  auto include=[&](Vec3 lo,Vec3 hi){
   const Vec3 offset{std::max(std::fabs(lo.x-eye.x),std::fabs(hi.x-eye.x)),
                     std::max(std::fabs(lo.y-eye.y),std::fabs(hi.y-eye.y)),
                     std::max(std::fabs(lo.z-eye.z),std::fabs(hi.z-eye.z))};
   farDistance=std::max(farDistance,length(offset)+extent);
  };
  for(unsigned i=0;i<receiverCount;++i)include(receivers[i]->minimum,receivers[i]->maximum);
  for(unsigned i=0;i<objectCount;++i)include(objects[i].bounds.minimum,objects[i].bounds.maximum);
  // A nearby point source sees the near side of the model at a larger
  // angle than its centre plane. Fit the whole sphere and the texel guard.
  const float halfAngle=std::asin(std::min(.98f,extent/lightDistance));
  const float fieldOfView=2.f*std::atan(std::tan(halfAngle)*1.10f);
  Mtx_Persp(&lightProjection,fieldOfView,1.f,
      std::max(1.f,lightDistance-extent*2.f),farDistance,false);
 }else Mtx_Ortho(&lightProjection,-extent,extent,-extent,extent,1.f,4000.f,false);
 // Extra captures run at most30Hz. Reuse their matching world-space
 // projector with the texture so an uncaptured frame never reprojects it.
 auto* cache=point?&sceneShadowCapture_[pointSlot]:nullptr;
 const uint64_t now=point?svcGetSystemTick():0;
 const bool capture=!eye_&&!bottomWorldPass_&&(!point||!cache->ticks||now-cache->ticks>=SYSCLOCK_ARM11/30);
 if(point){
  if(capture){
   *cache={lightView,lightProjection,origin,direction,extent,depthSpan,lightDistance,captureSize,point->id,now,true};
  }else{
   if(!cache->valid||cache->source!=point->id)return;
   lightView=cache->view;lightProjection=cache->projection;
   // The silhouette updates at30Hz, while its placement follows every frame.
   // Translate the cached projector with the racer; keep its capture depth
   // relative to that live origin so the texture never trails behind the kart.
   const Vec3 movement=origin-cache->origin;
   for(unsigned row=0;row<3;++row)
    lightView.r[row].w-=lightView.r[row].x*movement.x+
        lightView.r[row].y*movement.y+lightView.r[row].z*movement.z;
   direction=cache->direction;extent=cache->extent;
   depthSpan=cache->depthSpan;lightDistance=cache->lightDistance;
   captureSize=cache->size;textureScale=float(captureSize)/float(sceneShadow::MapSize);
  }
 }
 // Stereo and the intro lower view sample the same completed capture.
 if(capture){
  C3D_FrameSplit(GX_CMDLIST_FLUSH);
  // Capture into shared scratch only when this cached target has no depth.
  // On allocation failure the same receiver can sample a direct capture.
  const bool filter=shadowFilterTarget_&&!playerShadowTarget_->frameBuf.depthBuf;
  auto* captureTarget=filter?shadowFilterTarget_:playerShadowTarget_;
  C3D_RenderTargetClear(captureTarget,C3D_CLEAR_ALL,0,0);
  C3D_FrameDrawOn(captureTarget);C3D_SetViewport(0,0,captureSize,captureSize);
  C3D_BoolUnifSet(GPU_VERTEX_SHADER,shadowCaptureLoc_,true);
  // The capture shader uses the receiver uniform's spare lane to choose its
  // floor-intersection equation. The receiver itself only reads xyz.
  C3D_FVUnifSet(GPU_VERTEX_SHADER,shadowReceiverFadeLoc_,1,0,0,point?1.f:0.f);
  C3D_FVUnifSet(GPU_VERTEX_SHADER,shadowDepthLoc_,0,0,-1.f/depthSpan,.5f-lightDistance/depthSpan);
  // Light-depth at the intersection of this vertex's projection ray and
  // the supporting plane. Clamping only the depth (not UV/geometry) keeps
  // wheel silhouettes complete when suspension lets the mesh cross ground.
  const Vec3 floorNormal=playerShadowGroundNormal_;
  const float nd=dot(floorNormal,direction);
  C3D_Mtx inverseLight=lightView;
  float floorRow[4]={0,0,0,1};
  if(point){
   const Vec3 n{dot({lightView.r[0].x,lightView.r[0].y,lightView.r[0].z},floorNormal),
                dot({lightView.r[1].x,lightView.r[1].y,lightView.r[1].z},floorNormal),
                dot({lightView.r[2].x,lightView.r[2].y,lightView.r[2].z},floorNormal)};
   floorRow[0]=n.x;floorRow[1]=n.y;floorRow[2]=n.z;floorRow[3]=dot(floorNormal,playerShadowGround_-eye);
  }else if(nd<-.05f&&Mtx_Inverse(&inverseLight)){
   const Vec3 coefficient=(direction-floorNormal/nd)/depthSpan;
   const float plane[4]={coefficient.x,coefficient.y,coefficient.z,
    .5f-dot(direction,origin)/depthSpan+dot(floorNormal,playerShadowGround_)/(nd*depthSpan)};
   std::fill(std::begin(floorRow),std::end(floorRow),0.f);
   for(unsigned c=0;c<4;++c)for(unsigned r=0;r<4;++r)floorRow[c]+=plane[r]*inverseLight.r[r].c[3-c];
  }
  C3D_FVUnifSet(GPU_VERTEX_SHADER,shadowFloorLoc_,floorRow[0],floorRow[1],floorRow[2],floorRow[3]);
  // Leave a resolution-scaled transparent guard. Rasterization or
  // bilinear sampling at a frustum edge must never expose a black border.
  const unsigned guard=point?2u:4u;
  C3D_SetScissor(GPU_SCISSOR_NORMAL,guard,guard,captureSize-guard,captureSize-guard);
  C3D_BoolUnifSet(GPU_VERTEX_SHADER,playerShadowProjectLoc_,false);
  C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,projectionLoc_,&lightProjection);
  C3D_DepthMap(true,-1,0);C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_ALL);
  C3D_StencilTest(false,GPU_ALWAYS,0,0xff,0);
  C3D_CullFace(GPU_CULL_NONE);
  C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
  C3D_BoolUnifSet(GPU_VERTEX_SHADER,projectedWaterLoc_,false);
  C3D_BoolUnifSet(GPU_VERTEX_SHADER,environmentMappedLoc_,false);
  C3D_BoolUnifSet(GPU_VERTEX_SHADER,retailBoolLoc_,false);
  C3D_BoolUnifSet(GPU_VERTEX_SHADER,diffuseLightingLoc_,false);
  C3D_FVUnifSet(GPU_VERTEX_SHADER,lightLoc_,1,1,1,1);
  for(unsigned stage=0;stage<6;++stage)C3D_TexEnvInit(C3D_GetTexEnv(stage));
  auto setCutout=[](bool enabled){
   auto* e=C3D_GetTexEnv(0);C3D_TexEnvInit(e);C3D_TexEnvColor(e,0xff000000u);
   C3D_TexEnvSrc(e,C3D_Alpha,enabled?GPU_TEXTURE0:GPU_CONSTANT);
   C3D_TexEnvFunc(e,C3D_Alpha,GPU_REPLACE);
   C3D_AlphaTest(enabled,GPU_GREATER,127);
   if(enabled){
    C3D_TexEnvSrc(e,C3D_RGB,GPU_PRIMARY_COLOR,GPU_TEXTURE0);
    C3D_TexEnvOpRgb(e,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_ALPHA);
    C3D_TexEnvFunc(e,C3D_RGB,GPU_MODULATE);
   }else C3D_TexEnvSrc(e,C3D_RGB,GPU_PRIMARY_COLOR);
  };
  bool wasCutout=false;setCutout(false);
  // AO is projected separately along each wheel's support normal. It must
  // not enter the sunlight capture, where curved receivers stretch it.
  for(unsigned i=0;i<count;++i){
   const auto& c=casters[i];if(!c.model)continue;const auto& model=*c.model;
   C3D_Mtx mv;Mtx_Multiply(&mv,&lightView,&c.transform);C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,modelViewLoc_,&mv);
   auto* attr=C3D_GetAttrInfo();AttrInfo_Init(attr);
   AttrInfo_AddLoader(attr,0,GPU_FLOAT,3);AttrInfo_AddLoader(attr,1,GPU_FLOAT,3);AttrInfo_AddLoader(attr,2,GPU_FLOAT,4);AttrInfo_AddLoader(attr,3,GPU_UNSIGNED_BYTE,4);
   auto* buf=C3D_GetBufInfo();BufInfo_Init(buf);BufInfo_Add(buf,model.vertices,sizeof(Vertex),4,0x3210);
   const bool skin=c.palette&&c.bones<=MaxSkinBones;
   const bool lit=skin&&model.skinBoneIndices&&!model.fixedLighting&&!model.staticLightingBaked;
   if(lit){AttrInfo_AddLoader(attr,4,GPU_FLOAT,1);BufInfo_Add(buf,model.skinBoneIndices,sizeof(float),1,4);}
   C3D_BoolUnifSet(GPU_VERTEX_SHADER,skinnedLoc_,skin);C3D_BoolUnifSet(GPU_VERTEX_SHADER,skinnedNormalsLoc_,lit);
   if(skin)for(unsigned b=0;b<c.bones;++b)for(unsigned r=0;r<3;++r){const auto* m=c.palette+b*c.stride+r*4;C3D_FVUnifSet(GPU_VERTEX_SHADER,bonesLoc_+int(b*3+r),m[0],m[1],m[2],m[3]);}
   for(const auto& s:model.submeshes){
    const unsigned first=c.count?std::max<unsigned>(s.first,c.first):s.first;
    const unsigned end=c.count?std::min<unsigned>(s.first+s.count,c.first+c.count):s.first+s.count;
    if(end<=first)continue;
    const bool cutout=(s.flags&1)&&s.texture>=0;
    if(cutout!=wasCutout){setCutout(cutout);wasCutout=cutout;}
    if(cutout)C3D_TexBind(0,model.textures[s.texture]->sampledGpu());
    C3D_DrawElements(GPU_TRIANGLES,end-first,C3D_UNSIGNED_SHORT,model.indices+first);
    stats_.triangles+=(end-first)/3;++stats_.drawCalls;
   }
  }
  C3D_BoolUnifSet(GPU_VERTEX_SHADER,shadowCaptureLoc_,false);
  if(filter)filterShadowCapture(playerShadowTarget_,point!=nullptr);
 }
 // The original scene's depth/stencil stays intact across the auxiliary pass.
 auto* target=bottomWorldPass_?bottomTarget_:(bloomFrame_||dofFrame_||stadiumFrame_)?sceneTarget_:topTarget();
 C3D_FrameDrawOn(target);
 C3D_SetViewport(0,0,240,worldRows());
 C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,240,worldRows());
 C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,projectionLoc_,&projection_);
 C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,modelViewLoc_,&view_);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,skinnedLoc_,false);C3D_BoolUnifSet(GPU_VERTEX_SHADER,skinnedNormalsLoc_,false);
 auto* attr=C3D_GetAttrInfo();AttrInfo_Init(attr);
 AttrInfo_AddLoader(attr,0,GPU_FLOAT,3);AttrInfo_AddLoader(attr,1,GPU_FLOAT,3);AttrInfo_AddLoader(attr,2,GPU_FLOAT,4);AttrInfo_AddLoader(attr,3,GPU_UNSIGNED_BYTE,4);
 C3D_Mtx inverse=view_,worldToLight,viewToLight;
 if(!Mtx_Inverse(&inverse)){if(fallback)shadowVolumesNow(fallback,1,.5f,actor&&!shadowUnion_?1:0);return;}
 Mtx_Multiply(&worldToLight,&lightProjection,&lightView);Mtx_Multiply(&viewToLight,&worldToLight,&inverse);
 for(unsigned r=0;r<2;++r)C3D_FVUnifSet(GPU_VERTEX_SHADER,envRowLoc_[r],
  .5f*textureScale*(viewToLight.r[r].x+viewToLight.r[3].x),.5f*textureScale*(viewToLight.r[r].y+viewToLight.r[3].y),
  .5f*textureScale*(viewToLight.r[r].z+viewToLight.r[3].z),.5f*textureScale*(viewToLight.r[r].w+viewToLight.r[3].w));
 C3D_FVUnifSet(GPU_VERTEX_SHADER,envRowLoc_[2],viewToLight.r[3].x,viewToLight.r[3].y,viewToLight.r[3].z,viewToLight.r[3].w);
 C3D_FVUnifSet(GPU_VERTEX_SHADER,envParamLoc_,0,0,0,0);
 // Compare each receiver to the captured caster at the same light UV.
 // Four 8-bit steps cover quantization plus the finite TEV comparison ramp,
 // preserving full opacity at contact without the previous
 // broad front-side allowance (which accepted the opposing bowl wall).
 const float depthPlane[4]={direction.x/depthSpan,direction.y/depthSpan,direction.z/depthSpan,
     .5f-dot(direction,origin)/depthSpan+4.f/255.f};
 float depthRow[4]{};
 for(unsigned c=0;c<4;++c)for(unsigned r=0;r<4;++r)depthRow[c]+=depthPlane[r]*inverse.r[r].c[3-c];
 C3D_FVUnifSet(GPU_VERTEX_SHADER,shadowDepthLoc_,depthRow[0],depthRow[1],depthRow[2],depthRow[3]);
 // A bounded light-space volume, not an infinite projected image. Unit 1
 // includes the whole caster footprint (including front wheel contacts),
 // while excluding surfaces beyond that footprint toward the light.
 const float reach=actor?2400.f:1800.f;
 float plane[4]={direction.x/reach,direction.y/reach,direction.z/reach,(extent*.5f-dot(direction,origin))/reach};
 if(point){
  // The complete point-light cone receives shadows at any distance. Range
  // clipping here cut long silhouettes into the visible rectangular boundary.
  plane[0]=plane[1]=plane[2]=0;plane[3]=.5f;
 }

 float clipRow[4]{};
 for(unsigned c=0;c<4;++c)for(unsigned r=0;r<4;++r)clipRow[c]+=plane[r]*inverse.r[r].c[3-c];
 C3D_FVUnifSet(GPU_VERTEX_SHADER,uv1RowLoc_[0],clipRow[0],clipRow[1],clipRow[2],clipRow[3]);
 // While inside a soft shell, clip its upper surface against the actual
 // lower support plane. Scene depth still occludes the shadow naturally;
 // never pull it through the opaque snow or toggle the whole caster off.
 float supportRow[4]={0,0,0,.5f};
 if(softTerrain){
  const Vec3 n=playerShadowGroundNormal_;
  const float supportPlane[4]={n.x/reach,n.y/reach,n.z/reach,
      1.f-(dot(n,playerShadowGround_)+4.f)/reach};
  std::fill(std::begin(supportRow),std::end(supportRow),0.f);
  for(unsigned c=0;c<4;++c)for(unsigned r=0;r<4;++r)supportRow[c]+=supportPlane[r]*inverse.r[r].c[3-c];
 }
 C3D_FVUnifSet(GPU_VERTEX_SHADER,uv1RowLoc_[1],supportRow[0],supportRow[1],supportRow[2],supportRow[3]);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,projectedWaterLoc_,true);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,playerShadowProjectLoc_,true);
 C3D_TexBind(1,&playerShadowClipTex_);
 // Reject whole receiver blocks outside the light capture, before issuing
 // GPU draws. Previously every nearby block was sent even with all UVs outside.
 float clipRows[16];for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)
  clipRows[r*4+c]=worldToLight.r[r].c[3-c];
 ReceiverClip shadowFrustum(clipRows);
 C3D_Tex projected=playerShadowTex_;
 projected.param=(projected.param&~GPU_TEXTURE_MODE(7))|GPU_TEXTURE_MODE(GPU_TEX_PROJECTION);
 C3D_Mtx cameraClip;Mtx_Multiply(&cameraClip,&projection_,&view_);
 float cameraRows[16];for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c)cameraRows[r*4+c]=cameraClip.r[r].c[3-c];
 const ClipFrustum receiverView(cameraRows);
 // Render-thread scratch: reuse capacity, rebuild for each projection/eye.
 // Never reuse model pointers or visibility decisions across frames.
 struct ReceiverRun {const Model* model;unsigned sub;IndexRange range;bool fade;const uint16_t* packed=nullptr;};
 static std::vector<ReceiverRun> receiverRuns;
 struct VisibleReceiver {const Model* model;const SubmeshVisibility* vis;unsigned sub,viewMask;bool fade;};
 static std::vector<VisibleReceiver> visibleReceivers;
 bool viewPrepared=false,receiversPrepared=false,contactPass=false;
 const float viewDeterminant=view_.r[0].x*(view_.r[1].y*view_.r[2].z-view_.r[1].z*view_.r[2].y)
     -view_.r[0].y*(view_.r[1].x*view_.r[2].z-view_.r[1].z*view_.r[2].x)
     +view_.r[0].z*(view_.r[1].x*view_.r[2].y-view_.r[1].y*view_.r[2].x);
 auto receiversPass=[&](){
  if(!receiversPrepared){
   receiverRuns.clear();const float radius=actor?2400.f:extent*4.f;
   // Camera, material and model eligibility stay fixed for this eye. Build
   // the list only on a visible tire pass. Airborne and single projections
   // use the direct path without allocating or populating scratch.
   auto projectSubmesh=[&](const Model& model,unsigned j,bool fade,const SubmeshVisibility& vis,unsigned viewMask){
     const unsigned lightMask=shadowFrustum.remainingPlanes(vis.bounds);
     if(lightMask==ClipFrustum::Outside||viewMask==ClipFrustum::Outside)return;
     const bool spatial=model.contactIndices&&model.contactVisibility.size()==model.visibility.size();
     IndexRange run{};
     auto submit=[&](){if(run.count){receiverRuns.push_back({&model,j,run,fade});run={};}};
     const auto accepts=[&](const Bounds& bounds){
      return (model.contactIndices||point||playerShadow::intersects(bounds.minimum,bounds.maximum,origin,radius))&&
          shadowFrustum.intersects(bounds,lightMask)&&(!viewMask||receiverView.intersects(bounds,viewMask));
     };
     visitVisibilityBlocks(vis,accepts,[&](const VisibilityBlock& block){
      auto append=[&](IndexRange indices){
       if(run.count&&run.first+run.count!=indices.first)submit();
       if(!run.count)run.first=indices.first;
       run.count+=indices.count;
      };
      if(spatial){
       const unsigned triangleLight=lightMask?shadowFrustum.remainingPlanes(block.bounds):0;
       const unsigned triangleView=viewMask?receiverView.remainingPlanes(block.bounds):0;
       if(!triangleLight&&!triangleView){append(block.indices);return;}
       const auto* ids=model.contactIndices;
       for(unsigned at=block.indices.first;at<block.indices.first+block.indices.count;at+=3){
        const Vec3 a=model.vertices[ids[at]].position;
        const Vec3 b=model.vertices[ids[at+1]].position;
        const Vec3 c=model.vertices[ids[at+2]].position;
        Bounds bounds{a,a};bounds.include(b);bounds.include(c);
        if((triangleLight&&!shadowFrustum.intersects(bounds,triangleLight))||(triangleView&&!receiverView.intersects(bounds,triangleView))||
           (triangleLight&&!shadowFrustum.intersectsTriangle(a,b,c,triangleLight))||
           (triangleView&&!receiverView.intersectsTriangle(a,b,c,triangleView))){submit();continue;}
        append({at,3});
       }
      }else append(block.indices);
     });
     submit();
   };
   if(viewPrepared){
    for(const auto& entry:visibleReceivers)
     projectSubmesh(*entry.model,entry.sub,entry.fade,*entry.vis,entry.viewMask);
   }else{
    if(contactPass)visibleReceivers.clear();
    for(unsigned i=0;i<receiverCount;++i){
     const auto& model=*receivers[i];
     if(!point&&!playerShadow::intersects(model.minimum,model.maximum,origin,radius))continue;
     const bool modelFade=std::any_of(model.submeshes.begin(),model.submeshes.end(),[](const auto& s){return s.lighting&rainbowShadow::Flag;});
     // The Alt2 road marker is scoped to one submesh. Keep the original Wii
     // model-wide behaviour unchanged and don't tint/cull unrelated receivers.
     const bool alt2=modelFade&&model.vertexCount==20505&&model.indexCount==68757&&
         std::any_of(model.submeshes.begin(),model.submeshes.end(),[](const auto& s){return s.first==49515&&s.count==19242&&(s.lighting&rainbowShadow::Flag);});
     for(unsigned j=model.firstShadowReceiver;j<model.visibility.size();++j){
      const auto& sub=model.submeshes[j];
      const bool fade=alt2?bool(sub.lighting&rainbowShadow::Flag):modelFade;
      if(sub.lighting&retail::CullAll)continue;
      if(!(sub.lighting&rainbowShadow::Flag)&&!playerShadow::receives(sub.flags))continue;
      const bool spatial=model.contactIndices&&model.contactVisibility.size()==model.visibility.size();
      const auto& vis=spatial?model.contactVisibility[j]:model.visibility[j];
      if(contactPass){
       const unsigned mask=receiverView.remainingPlanes(vis.bounds);
       if(mask==ClipFrustum::Outside)continue;
       visibleReceivers.push_back({&model,&vis,j,mask,fade});
       projectSubmesh(model,j,fade,vis,mask);
      }else{
       projectSubmesh(model,j,fade,vis,receiverView.remainingPlanes(vis.bounds));
      }
     }
    }
    viewPrepared=contactPass;
   }
   // Concatenate only already selected indices. Keep material order and exact
   // triangle order, without reintroducing the gaps rejected above.
   const unsigned packedStart=(shadowIndexUsed_+15u)&~15u;
   unsigned used=packedStart,out=0;
   for(unsigned first=0;first<receiverRuns.size();){
    unsigned end=first+1,total=receiverRuns[first].range.count;
    while(end<receiverRuns.size()&&receiverRuns[end].model==receiverRuns[first].model&&receiverRuns[end].sub==receiverRuns[first].sub){total+=receiverRuns[end].range.count;++end;}
    if(shadowIndices_&&end-first>1&&used<=ShadowIndexCapacity&&total<=ShadowIndexCapacity-used){
     const auto head=receiverRuns[first];const auto* ids=head.model->contactIndices?head.model->contactIndices:head.model->indices;
     auto* dest=shadowIndices_+used;unsigned offset=0;
     for(unsigned i=first;i<end;++i){const auto range=receiverRuns[i].range;std::memcpy(dest+offset,ids+range.first,range.count*sizeof(uint16_t));offset+=range.count;}
     receiverRuns[out++]={head.model,head.sub,{0,total},head.fade,dest};used+=total;
    }else for(unsigned i=first;i<end;++i)receiverRuns[out++]=receiverRuns[i];
    first=end;
   }
   receiverRuns.resize(out);
   if(used>packedStart){flushGpuData(shadowIndices_+packedStart,(used-packedStart)*sizeof(uint16_t));shadowIndexUsed_=used;}
   receiversPrepared=true;
  }
  const Model* bound=nullptr;unsigned boundSub=~0u;
  for(const auto& run:receiverRuns){
   const auto& model=*run.model;const auto& sub=model.submeshes[run.sub];
   if(bound!=&model){
    auto* buf=C3D_GetBufInfo();BufInfo_Init(buf);BufInfo_Add(buf,model.vertices,sizeof(Vertex),4,0x3210);
    bound=&model;boundSub=~0u;
   }
   if(boundSub!=run.sub){
    C3D_CullFace(run.fade&&!(sub.flags&4)?(viewDeterminant<0?GPU_CULL_BACK_CCW:GPU_CULL_FRONT_CCW):GPU_CULL_NONE);
    const float fade=point?opacity*(run.fade?playerShadowRoadOpacity_:1.f):run.fade?playerShadowRoadOpacity_:0.f;
    C3D_FVUnifSet(GPU_VERTEX_SHADER,shadowReceiverFadeLoc_,point||run.fade?0.f:1.f,0,fade,0);
    C3D_TexBind(1,point||run.fade?&playerShadowFadeTex_.gpu:&playerShadowClipTex_);
    C3D_DepthMap(true,-1,playerShadow::receiverBias(sub.lighting)+playerShadow::ReceiverReplayBias);
    boundSub=run.sub;
   }
   C3D_DrawElements(GPU_TRIANGLES,run.range.count,C3D_UNSIGNED_SHORT,run.packed?run.packed:(model.contactIndices?model.contactIndices:model.indices)+run.range.first);
   stats_.triangles+=run.range.count/3;++stats_.drawCalls;
  }
 };
 // Moving/static drivable objects use the exact mesh/pose that wrote
 // scene depth this frame. The same stencil deduplicates track/object layers.
 auto objectPass=[&](){
 for(unsigned i=0;i<objectCount;++i){
  const auto& r=objects[i];if(!r.model||!r.count||!shadowFrustum.intersects(r.bounds)||!receiverView.intersects(r.bounds))continue;
  const auto& model=*r.model;
  C3D_Mtx mv;Mtx_Multiply(&mv,&view_,&r.transform);C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,modelViewLoc_,&mv);
  const bool skin=r.palette&&r.bones<=MaxSkinBones;
  const bool indexed=skin&&model.skinBoneIndices&&!model.fixedLighting&&!model.staticLightingBaked;
  auto* a=C3D_GetAttrInfo();AttrInfo_Init(a);
  AttrInfo_AddLoader(a,0,GPU_FLOAT,3);AttrInfo_AddLoader(a,1,GPU_FLOAT,3);
  AttrInfo_AddLoader(a,2,GPU_FLOAT,4);AttrInfo_AddLoader(a,3,GPU_UNSIGNED_BYTE,4);
  auto* buf=C3D_GetBufInfo();BufInfo_Init(buf);BufInfo_Add(buf,model.vertices,sizeof(Vertex),4,0x3210);
  if(indexed){AttrInfo_AddLoader(a,4,GPU_FLOAT,1);BufInfo_Add(buf,model.skinBoneIndices,sizeof(float),1,4);}
  C3D_BoolUnifSet(GPU_VERTEX_SHADER,skinnedLoc_,skin);C3D_BoolUnifSet(GPU_VERTEX_SHADER,skinnedNormalsLoc_,indexed);
  if(skin)for(unsigned b=0;b<r.bones;++b)for(unsigned row=0;row<3;++row){
   const auto* m=r.palette+b*12+row*4;C3D_FVUnifSet(GPU_VERTEX_SHADER,bonesLoc_+int(b*3+row),m[0],m[1],m[2],m[3]);
  }
  C3D_DepthMap(true,-1,playerShadow::receiverBias(r.lighting)+playerShadow::ReceiverReplayBias);
  C3D_DrawElements(GPU_TRIANGLES,r.count,C3D_UNSIGNED_SHORT,model.indices+r.first);
  stats_.triangles+=r.count/3;++stats_.drawCalls;
 }
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,skinnedLoc_,false);C3D_BoolUnifSet(GPU_VERTEX_SHADER,skinnedNormalsLoc_,false);
 };
 // Both projections shade actual surfaces with one shared stencil.
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,environmentMappedLoc_,false);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,retailBoolLoc_,false);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,diffuseLightingLoc_,false);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,projectedWaterLoc_,true);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,playerShadowProjectLoc_,true);
 C3D_FVUnifSet(GPU_VERTEX_SHADER,lightLoc_,1,1,1,1);
 C3D_TexEnvBufUpdate(C3D_Both,0);
 C3D_AlphaTest(true,GPU_GREATER,0);
 C3D_AlphaBlend(GPU_BLEND_ADD,shadowUnion_?GPU_BLEND_MAX:GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,shadowUnion_?GPU_ONE:GPU_ONE_MINUS_SRC_ALPHA);
 C3D_DepthTest(true,GPU_GEQUAL,shadowUnion_?GPU_WRITE_ALPHA:GPU_WRITE_COLOR);
 C3D_StencilTest(true,GPU_EQUAL,0,0xff,0xff);
 C3D_StencilOp(GPU_STENCIL_KEEP,GPU_STENCIL_KEEP,GPU_STENCIL_INCR);

 // Resolve max(body coverage, contact coverage) locally BEFORE marking
 // stencil. A faint body fringe must not reject a darker contact footprint.
 // No collision-plane polygon is drawn into the scene, including platforms.
#ifndef MKW_RELEASE
 const auto contactStart=svcGetSystemTick();
 const unsigned beforeContactDraws=stats_.drawCalls,beforeContactTriangles=stats_.triangles;
#endif
 for(unsigned wheel=0;!point&&playerContactTex_.ready&&wheel<count;++wheel){
  const auto& c=casters[wheel];if(c.hideContact||c.contactRadius<=0.f)continue;
  const float opacity=playerShadow::contactOpacity(c.contactRadius,dot(c.contactCenter-playerShadowGround_,playerShadowGroundNormal_));
  if(opacity<=0.f)continue;
  const Vec3 n=normalized(c.contactNormal,playerShadowGroundNormal_);
  Vec3 point=c.contactCenter-n*c.contactRadius;
  if(!c.wheelContact&&playerShadowGroundNormal_.y>.2f)
   point.y-=dot(point-playerShadowGround_,playerShadowGroundNormal_)/playerShadowGroundNormal_.y;
  const Vec3 axle{c.transform.r[0].x,c.transform.r[1].x,c.transform.r[2].x};
  const Vec3 tangent=normalized(axle-n*dot(axle,n),{1,0,0});
  const Vec3 forward=normalized(cross(n,tangent));
  const float width=std::max(c.contactHalfWidth,1.f),height=std::max(c.contactRadius*c.contactSpread,1.f);
  C3D_Mtx aoView,aoProjection,aoWorld,aoCamera;
  const Vec3 aoEye=point+n*100.f;
  Mtx_LookAt(&aoView,FVec3_New(aoEye.x,aoEye.y,aoEye.z),FVec3_New(point.x,point.y,point.z),FVec3_New(forward.x,forward.y,forward.z),false);
  Mtx_Ortho(&aoProjection,-width,width,-height,height,68.f,132.f,false);
  Mtx_Multiply(&aoWorld,&aoProjection,&aoView);Mtx_Multiply(&aoCamera,&aoWorld,&inverse);
  float rows[16];for(unsigned r=0;r<4;++r)for(unsigned col=0;col<4;++col)rows[r*4+col]=aoWorld.r[r].c[3-col];
  shadowFrustum=ReceiverClip(rows);receiversPrepared=false;contactPass=true;
  // Conservative projection of the whole contact slab, with filter/rounding
  // margin. Tilted PICA viewport is 240 by screenWidth. Near-plane crossings
  // fall back to an unrestricted scissor rather than clipping visible pixels.
  const float viewportY=float(worldRows());
  float x0=240.f,y0=viewportY,x1=0,y1=0;
  bool safe=true;
  for(unsigned corner=0;corner<8;++corner){
   const Vec3 v=point+tangent*((corner&1?1.f:-1.f)*width*1.125f)
       +forward*((corner&2?1.f:-1.f)*height*1.125f)+n*(corner&4?40.f:-40.f);
   auto project=[&](unsigned r){return cameraClip.r[r].x*v.x+cameraClip.r[r].y*v.y+cameraClip.r[r].z*v.z+cameraClip.r[r].w;};
   const float cw=project(3);if(cw<=1e-3f){safe=false;break;}
   const float x=(project(0)/cw+1.f)*120.f,y=(project(1)/cw+1.f)*viewportY*.5f;
   x0=std::min(x0,x);x1=std::max(x1,x);y0=std::min(y0,y);y1=std::max(y1,y);
  }
  if(safe){
   const unsigned left=unsigned(std::clamp(std::floor(x0-2.f),0.f,240.f)),right=unsigned(std::clamp(std::ceil(x1+2.f),0.f,240.f));
   const unsigned top=unsigned(std::clamp(std::floor(y0-2.f),0.f,viewportY)),bottom=unsigned(std::clamp(std::ceil(y1+2.f),0.f,viewportY));
   if(left>=right||top>=bottom)continue;
   C3D_SetScissor(GPU_SCISSOR_NORMAL,left,top,right,bottom);
  }else C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,240,unsigned(viewportY));
  for(unsigned r=0;r<2;++r)C3D_FVUnifSet(GPU_VERTEX_SHADER,normalRowLoc_[r],
   .5f*(aoCamera.r[r].x+aoCamera.r[3].x),.5f*(aoCamera.r[r].y+aoCamera.r[3].y),
   .5f*(aoCamera.r[r].z+aoCamera.r[3].z),.5f*(aoCamera.r[r].w+aoCamera.r[3].w));
  C3D_BoolUnifSet(GPU_VERTEX_SHADER,environmentTexture2Loc_,true);
  // Clip receiver depth to a 64-unit slab around the actual tire support,
  // so a distant bowl wall cannot inherit another copy of this footprint.
  const float plane[4]={n.x/64.f,n.y/64.f,n.z/64.f,.5f-dot(n,point)/64.f};
  float row[4]{};for(unsigned col=0;col<4;++col)for(unsigned r=0;r<4;++r)row[col]+=plane[r]*inverse.r[r].c[3-col];
  C3D_FVUnifSet(GPU_VERTEX_SHADER,uv1RowLoc_[0],row[0],row[1],row[2],row[3]);
  C3D_FVUnifSet(GPU_VERTEX_SHADER,uv1RowLoc_[1],supportRow[0],supportRow[1],supportRow[2],supportRow[3]);
  // Resolve the footprint and the union in one pass on actual receivers.
  // RGB carries a binary gate: four saturated x4 stages turn any nonzero
  // 8-bit clipped contact into 255. Alpha independently carries the
  // clipped max(contact, body), so the soft edge is applied only once.
  C3D_TexBind(0,&projected);C3D_TexBind(2,&playerContactTex_.gpu);
  for(unsigned stage=0;stage<6;++stage)C3D_TexEnvInit(C3D_GetTexEnv(stage));
  auto* ao=C3D_GetTexEnv(0);C3D_TexEnvColor(ao,uint32_t(std::round(255.f*opacity))<<24);
  C3D_TexEnvSrc(ao,C3D_Both,GPU_TEXTURE2,GPU_CONSTANT);
  C3D_TexEnvOpRgb(ao,GPU_TEVOP_RGB_SRC_ALPHA,GPU_TEVOP_RGB_SRC_ALPHA);
  C3D_TexEnvFunc(ao,C3D_Both,GPU_MODULATE);
  for(unsigned stage=1;stage<=4;++stage)C3D_TexEnvScale(C3D_GetTexEnv(stage),C3D_RGB,GPU_TEVSCALE_4);
  auto* difference=C3D_GetTexEnv(1);
  C3D_TexEnvSrc(difference,C3D_RGB,GPU_PREVIOUS,GPU_TEXTURE1);
  C3D_TexEnvOpRgb(difference,GPU_TEVOP_RGB_SRC_COLOR,GPU_TEVOP_RGB_SRC_ALPHA);
  C3D_TexEnvFunc(difference,C3D_RGB,GPU_MODULATE);
  C3D_TexEnvSrc(difference,C3D_Alpha,GPU_PREVIOUS,GPU_TEXTURE0);
  C3D_TexEnvFunc(difference,C3D_Alpha,GPU_SUBTRACT);
  auto* united=C3D_GetTexEnv(2);
  C3D_TexEnvSrc(united,C3D_Alpha,GPU_PREVIOUS,GPU_TEXTURE0);
  C3D_TexEnvFunc(united,C3D_Alpha,GPU_ADD);
  auto* clip=C3D_GetTexEnv(3);
  C3D_TexEnvSrc(clip,C3D_Alpha,GPU_PREVIOUS,GPU_TEXTURE1);
  C3D_TexEnvFunc(clip,C3D_Alpha,GPU_MODULATE);
  auto* gate=C3D_GetTexEnv(5);C3D_TexEnvColor(gate,0);
  C3D_TexEnvSrc(gate,C3D_RGB,GPU_CONSTANT);
  C3D_TexEnvSrc(gate,C3D_Alpha,GPU_PREVIOUS,GPU_PREVIOUS);
  C3D_TexEnvOpAlpha(gate,GPU_TEVOP_A_SRC_ALPHA,GPU_TEVOP_A_SRC_R);
  C3D_TexEnvFunc(gate,C3D_Alpha,GPU_MODULATE);
  C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,modelViewLoc_,&view_);
  auto* attributes=C3D_GetAttrInfo();AttrInfo_Init(attributes);
  AttrInfo_AddLoader(attributes,0,GPU_FLOAT,3);AttrInfo_AddLoader(attributes,1,GPU_FLOAT,3);AttrInfo_AddLoader(attributes,2,GPU_FLOAT,4);AttrInfo_AddLoader(attributes,3,GPU_UNSIGNED_BYTE,4);
  receiversPass();C3D_CullFace(GPU_CULL_NONE);
  C3D_FVUnifSet(GPU_VERTEX_SHADER,shadowReceiverFadeLoc_,1,0,0,0);C3D_TexBind(1,&playerShadowClipTex_);
  objectPass();
 }
#ifndef MKW_RELEASE
 renderMetrics.contactMs+=float((svcGetSystemTick()-contactStart)*1000.0/SYSCLOCK_ARM11);
 renderMetrics.contactDraws+=stats_.drawCalls-beforeContactDraws;
 renderMetrics.contactTriangles+=stats_.triangles-beforeContactTriangles;
#endif
 C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,240,worldRows());
 receiversPrepared=false;contactPass=false;
 // Shade the remaining body projection after the contact union.
 shadowFrustum=ReceiverClip(clipRows);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,environmentTexture2Loc_,false);
 C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,modelViewLoc_,&view_);
 auto* bodyAttr=C3D_GetAttrInfo();AttrInfo_Init(bodyAttr);
 AttrInfo_AddLoader(bodyAttr,0,GPU_FLOAT,3);AttrInfo_AddLoader(bodyAttr,1,GPU_FLOAT,3);AttrInfo_AddLoader(bodyAttr,2,GPU_FLOAT,4);AttrInfo_AddLoader(bodyAttr,3,GPU_UNSIGNED_BYTE,4);
 // Stencil excludes pixels already resolved by a wheel.
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,environmentMappedLoc_,false);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,retailBoolLoc_,false);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,diffuseLightingLoc_,false);
 C3D_FVUnifSet(GPU_VERTEX_SHADER,lightLoc_,1,1,1,1);
 C3D_TexEnvBufUpdate(C3D_Both,0);
 C3D_FVUnifSet(GPU_VERTEX_SHADER,uv1RowLoc_[0],clipRow[0],clipRow[1],clipRow[2],clipRow[3]);
 C3D_FVUnifSet(GPU_VERTEX_SHADER,uv1RowLoc_[1],supportRow[0],supportRow[1],supportRow[2],supportRow[3]);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,projectedWaterLoc_,true);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,playerShadowProjectLoc_,true);
 C3D_TexBind(1,&playerShadowClipTex_);
 for(unsigned stage=0;stage<6;++stage)C3D_TexEnvInit(C3D_GetTexEnv(stage));
 // R = filtered(depth * coverage), A = filtered(coverage). Compare
 // receiverDepth*A-R: equivalent to comparing conditional caster depth,
 // without division or contamination from the transparent background.
 auto* weightedReceiver=C3D_GetTexEnv(0);
 C3D_TexEnvColor(weightedReceiver,0x70000000u);
 C3D_TexEnvSrc(weightedReceiver,C3D_RGB,GPU_CONSTANT);C3D_TexEnvFunc(weightedReceiver,C3D_RGB,GPU_REPLACE);
 C3D_TexEnvSrc(weightedReceiver,C3D_Alpha,GPU_TEXTURE2,GPU_TEXTURE0);
 C3D_TexEnvOpAlpha(weightedReceiver,GPU_TEVOP_A_SRC_R,GPU_TEVOP_A_SRC_ALPHA);
 C3D_TexEnvFunc(weightedReceiver,C3D_Alpha,GPU_MODULATE);
 auto* depthCompare=C3D_GetTexEnv(1);
 C3D_TexEnvSrc(depthCompare,C3D_Alpha,GPU_PREVIOUS,GPU_TEXTURE0);
 C3D_TexEnvOpAlpha(depthCompare,GPU_TEVOP_A_SRC_ALPHA,GPU_TEVOP_A_SRC_R);
 C3D_TexEnvFunc(depthCompare,C3D_Alpha,GPU_SUBTRACT);C3D_TexEnvScale(depthCompare,C3D_Alpha,GPU_TEVSCALE_4);
 for(unsigned stage=2;stage<=3;++stage)C3D_TexEnvScale(C3D_GetTexEnv(stage),C3D_Alpha,GPU_TEVSCALE_4);
 // Use the captured alpha as coverage. Linear texture sampling provides
 // the soft outline without routing coverage through the RGB combiner.
 auto* silhouette=C3D_GetTexEnv(4);
 C3D_TexEnvSrc(silhouette,C3D_Alpha,GPU_PREVIOUS,GPU_TEXTURE0);C3D_TexEnvFunc(silhouette,C3D_Alpha,GPU_MODULATE);
 auto* range=C3D_GetTexEnv(5);
 C3D_TexEnvSrc(range,C3D_Alpha,GPU_PREVIOUS,GPU_TEXTURE1);C3D_TexEnvFunc(range,C3D_Alpha,GPU_MODULATE);
 C3D_AlphaTest(true,GPU_GREATER,0);C3D_CullFace(GPU_CULL_NONE);
 C3D_AlphaBlend(GPU_BLEND_ADD,shadowUnion_?GPU_BLEND_MAX:GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,shadowUnion_?GPU_ONE:GPU_ONE_MINUS_SRC_ALPHA);
 C3D_TexBind(0,&projected);C3D_TexBind(2,&playerShadowDepthTex_.gpu);
 C3D_DepthTest(true,GPU_GEQUAL,shadowUnion_?GPU_WRITE_ALPHA:GPU_WRITE_COLOR);
 C3D_StencilTest(true,GPU_EQUAL,0,0xff,0xff);
 C3D_StencilOp(GPU_STENCIL_KEEP,GPU_STENCIL_KEEP,GPU_STENCIL_INCR);
 receiversPass();
 C3D_CullFace(GPU_CULL_NONE);
 C3D_FVUnifSet(GPU_VERTEX_SHADER,shadowReceiverFadeLoc_,point?0.f:1.f,0,point?opacity:0.f,0);
 C3D_TexBind(1,point?&playerShadowFadeTex_.gpu:&playerShadowClipTex_);
 objectPass();
 C3D_TexBind(0,nullptr);C3D_TexBind(1,nullptr);C3D_TexBind(2,nullptr);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,projectedWaterLoc_,false);
 C3D_BoolUnifSet(GPU_VERTEX_SHADER,playerShadowProjectLoc_,false);
 // Reset per-caster coverage. Scene alpha retains the maximum across
 // casters, so faint edges cannot block a darker overlapping silhouette.
 {
 C3D_StencilTest(true,GPU_ALWAYS,0,0xff,0xff);
 C3D_StencilOp(GPU_STENCIL_KEEP,GPU_STENCIL_KEEP,GPU_STENCIL_ZERO);
 // The stencil-clear quad uses packed Vertex, not the optional fifth bone
 // attribute of the last animated object receiver.
 auto* restoredAttr=C3D_GetAttrInfo();AttrInfo_Init(restoredAttr);
 AttrInfo_AddLoader(restoredAttr,0,GPU_FLOAT,3);AttrInfo_AddLoader(restoredAttr,1,GPU_FLOAT,3);
 AttrInfo_AddLoader(restoredAttr,2,GPU_FLOAT,4);AttrInfo_AddLoader(restoredAttr,3,GPU_UNSIGNED_BYTE,4);
 screenFadeNow(0,false,false,shadowUnion_?3:0);
 }
 C3D_StencilTest(false,GPU_ALWAYS,0,0xff,0);C3D_StencilOp(GPU_STENCIL_KEEP,GPU_STENCIL_KEEP,GPU_STENCIL_KEEP);
 C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER,projectionLoc_,&projection_);
 C3D_DepthMap(true,-1,0);C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_ALL);
 resetMaterialUniforms();clearEnvironmentUvNow();spriteStateReady_=false;
}
}
