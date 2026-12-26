// EGG DrawPathDOF: capture before Bloom, composite far blur after Bloom.
bool Renderer::configureDof(const CourseDof* settings){
    waitForGpu();
    if(!settings||!dofNeedsResources(*settings)){freeDof();return true;}
    if(!initDof(settings->mode==1,bool(settings->flags&2)))return false;
    dofMaskProjectionValid_=false;dofWarpPixelsValid_=false;
    dofSettings_=*settings;return true;
}
bool Renderer::initDof(bool mask,bool warp){
    if(dofCompositeTarget_&&bool(dofMaskTarget_)==mask&&bool(dofWarpVertices_)==warp)return true;
    if(dofCompositeTarget_)freeDof();
    if(!initSceneCapture())return false;
    // Citro3D requires texture render targets in VRAM. The full target
    // shares scene depth read-only; no second depth surface is allocated.
    bool ok=C3D_TexInitVRAM(&dofCompositeTex_,256,512,GPU_RGBA8)&&
        (dofCompositeTarget_=C3D_RenderTargetCreateFromTex(&dofCompositeTex_,GPU_TEXFACE_2D,0,-1));
    if(ok)C3D_FrameBufDepth(&dofCompositeTarget_->frameBuf,sceneTarget_->frameBuf.depthBuf,GPU_RB_DEPTH24_STENCIL8);
    for(unsigned i=0;ok&&i<2;++i)ok=C3D_TexInitVRAM(&dofBlurTex_[i],128,256,GPU_RGBA8)&&
        (dofBlurTarget_[i]=C3D_RenderTargetCreateFromTex(&dofBlurTex_[i],GPU_TEXFACE_2D,0,-1));
    if(ok&&mask)ok=C3D_TexInitVRAM(&dofMaskTex_,128,256,GPU_RGBA8)&&
        (dofMaskTarget_=C3D_RenderTargetCreateFromTex(&dofMaskTex_,GPU_TEXFACE_2D,0,-1));
    if(ok&&mask){
        // PICA D24S8 and RGBA8 use the same4-byte Morton layout. Copy with
        // nearest filtering, like retail's captured Z texture (8021f1a4..b4).
        // Half-size blur colour becomes a temporary packed depth surface;
        // the later colour blur overwrites it after the mask has finished.
        dofDepthView_=sceneTex_;dofDepthView_.data=sceneTarget_->frameBuf.depthBuf;
        C3D_TexSetFilter(&dofDepthView_,GPU_NEAREST,GPU_NEAREST);
        C3D_FrameBufDepth(&dofMaskTarget_->frameBuf,dofBlurTex_[0].data,GPU_RB_DEPTH24_STENCIL8);
    }
    dofCapacity_=mask?kDofVertices:6*16*2;
    if(ok)ok=(dofVertices_=static_cast<Vertex*>(linearAlloc(dofCapacity_*sizeof(Vertex))));
    if(ok&&warp)ok=initDofWarp();
    if(!ok){freeDof();return false;}
    for(auto* t:{&dofCompositeTex_,&dofBlurTex_[0],&dofBlurTex_[1]}){
        C3D_TexSetFilter(t,GPU_LINEAR,GPU_LINEAR);C3D_TexSetWrap(t,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
    }
    if(mask){C3D_TexSetFilter(&dofMaskTex_,GPU_LINEAR,GPU_LINEAR);C3D_TexSetWrap(&dofMaskTex_,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);}
    std::memset(static_cast<void*>(dofVertices_),0,dofCapacity_*sizeof(Vertex));flushGpuData(dofVertices_,dofCapacity_*sizeof(Vertex));
    return true;
}
void Renderer::freeDof(){
    freeDofWarp();
    // CreateFromTex(-1) owns neither the texture nor the attached scene depth.
    if(dofCompositeTarget_)C3D_RenderTargetDelete(dofCompositeTarget_);
    dofCompositeTarget_=nullptr;
    for(auto*& t:dofBlurTarget_){if(t)C3D_RenderTargetDelete(t);t=nullptr;}
    if(dofMaskTarget_)C3D_RenderTargetDelete(dofMaskTarget_);dofMaskTarget_=nullptr;
    for(auto* t:{&dofCompositeTex_,&dofBlurTex_[0],&dofBlurTex_[1],&dofMaskTex_}){if(t->data)C3D_TexDelete(t);*t={};}
    linearFree(dofVertices_);dofVertices_=nullptr;dofCount_=0;
    dofRequested_=dofFrame_=dofDrawing_=false;dofSettings_={};
    dofCapacity_=0;dofMaskProjectionValid_=false;dofPlanes_={};
    dofDepthView_={}; // borrowed scene depth is not a texture allocation
}
void Renderer::requestDofNow(const CourseDof& settings){
    if(settings.focus!=dofSettings_.focus||settings.range!=dofSettings_.range||settings.mask!=dofSettings_.mask||settings.farAlpha!=dofSettings_.farAlpha)dofMaskProjectionValid_=false;
    dofSettings_=settings;dofRequested_=dofNeedsResources(settings);
}
void Renderer::applyCoursePostNow(){
    if(!bloomFrame_&&!dofFrame_)return;
    if(dofFrame_&&dofSettings_.mode==1)prepareDofMaskNow();
    if(bloomFrame_)applyBloomNow();
    else if(dofFrame_){
        flushSprites();dofDrawing_=true;
        bloomPass(dofCompositeTarget_,400,240);
        C3D_TexEnvBufUpdate(C3D_Both,0);for(unsigned i=0;i<6;++i)C3D_TexEnvInit(C3D_GetTexEnv(i));
        auto* e=C3D_GetTexEnv(0);C3D_TexEnvSrc(e,C3D_Both,GPU_TEXTURE0);C3D_TexEnvFunc(e,C3D_Both,GPU_REPLACE);
        C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
        bloomQuad(sceneTex_,400,240,400,240,0,0);dofDrawing_=false;
    }
    if(dofFrame_)applyDofNow();
}
void Renderer::prepareDofMaskNow(){
    flushSprites();dofDrawing_=true;
    C3D_StencilTest(false,GPU_ALWAYS,0,0xff,0xff);
    const DofDepthProjection p={projection_.r[2].z,projection_.r[2].w,projection_.r[3].z,projection_.r[3].w};
    if(!dofMaskProjectionValid_||std::memcmp(&p,&dofMaskProjection_,sizeof p)){
        // Perspective near/far from the actual frame's projection. Stereo and
        // intro crops change x/y only, so both eyes share these native steps.
        const float near=p.zw/(p.zz-1.f),far=p.zw/p.zz;
        const auto fog=nativeDofFogRegisters(dofSettings_.focus-dofSettings_.range*.5f,dofSettings_.farPlane(),near,far);
        dofPlanes_=nativeDofMaskPlanes(fog,dofSettings_.mask,dofSettings_.farAlpha);
        dofMaskProjection_=p;dofMaskProjectionValid_=true;
    }
    if(dofPlanes_.count){
        // Native mode1 samples the full captured Z texture with NEAREST into
        // its half-size mask; apply the curve after that sampling, not before.
        // Preserve every packed depth/stencil byte through an RGBA8 copy.
        bloomPass(dofBlurTarget_[0],256,128);
        C3D_TexEnvBufUpdate(C3D_Both,0);for(unsigned i=0;i<6;++i)C3D_TexEnvInit(C3D_GetTexEnv(i));
        auto* e=C3D_GetTexEnv(0);C3D_TexEnvSrc(e,C3D_Both,GPU_TEXTURE0);C3D_TexEnvFunc(e,C3D_Both,GPU_REPLACE);
        C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);
        bloomQuad(dofDepthView_,400,240,256,128,0,0);
        bloomPass(dofMaskTarget_,256,128);
        C3D_TexEnvSrc(e,C3D_Both,GPU_CONSTANT);C3D_TexEnvFunc(e,C3D_Both,GPU_REPLACE);
        C3D_TexEnvColor(e,0);bloomQuad(white_,1,1,256,128,0,0);
        for(unsigned i=0;i<dofPlanes_.count;++i){const auto& plane=dofPlanes_.planes[i];
            C3D_DepthMap(true,0,float(0xffffffu-plane.normalZ)/16777215.f);
            C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_COLOR);
            C3D_TexEnvColor(e,plane.alpha*0x01010101u);bloomQuad(white_,1,1,256,128,0,0);
        }
        sceneDepthMap(projection_);
    }
    dofDrawing_=false;
}
void Renderer::applyDofNow(){
    dofFrame_=false;flushSprites();dofDrawing_=true;
    const auto& d=dofSettings_;
    const float depth=dofReverseDepth({projection_.r[2].z,projection_.r[2].w,projection_.r[3].z,projection_.r[3].w},d.farPlane());
    auto env=[](){C3D_TexEnvBufUpdate(C3D_Both,0);for(unsigned i=0;i<6;++i)C3D_TexEnvInit(C3D_GetTexEnv(i));return C3D_GetTexEnv(0);};
    auto replace=[&](){auto* e=env();C3D_TexEnvSrc(e,C3D_Both,GPU_TEXTURE0);C3D_TexEnvFunc(e,C3D_Both,GPU_REPLACE);
        C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,GPU_ZERO,GPU_ONE,GPU_ZERO);};
    if(d.mode==1?dofPlanes_.count!=0:dofPlaneVisible(depth)){
        // Native uses a half-size GX copy. Fill the complete 256x128 PICA
        // surface so displaced taps clamp at actual image edges, never padding.
        // Resolution/copy-filter adaptation still needs target visual acceptance.
        constexpr unsigned width=256,height=128;
        bloomPass(dofBlurTarget_[0],width,height);replace();
        bloomQuad(sceneTex_,400,240,width,height,0,0);
        bloomPass(dofBlurTarget_[1],width,height);
        auto* e=env();C3D_TexEnvColor(e,dofTapCoefficient(d)*0x01010101u);
        C3D_TexEnvSrc(e,C3D_Both,GPU_TEXTURE0,GPU_CONSTANT);C3D_TexEnvFunc(e,C3D_Both,GPU_MODULATE);
        const float rx=dofTapRadius(d,width,608),ry=dofTapRadius(d,height,456);
        for(unsigned i=0;i<d.taps;++i){
            C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_ONE,i?GPU_ONE:GPU_ZERO,GPU_ONE,i?GPU_ONE:GPU_ZERO);
            const auto& tap=BloomRing[i*(16/d.taps)];
            bloomQuad(dofBlurTex_[0],width,height,width,height,tap[0]*rx,tap[1]*ry);
        }
        bloomPass(dofCompositeTarget_,400,240);
        e=env();C3D_TexEnvColor(e,d.farAlpha<<24);
        C3D_TexEnvSrc(e,C3D_RGB,GPU_TEXTURE0);C3D_TexEnvFunc(e,C3D_RGB,GPU_REPLACE);
        C3D_TexEnvSrc(e,C3D_Alpha,d.mode==1?GPU_TEXTURE1:GPU_CONSTANT);C3D_TexEnvFunc(e,C3D_Alpha,GPU_REPLACE);
        // GX LEQUAL in normal Z is GEQUAL in the renderer's reverse Z.
        // The shared depth surface is never cleared or written by this pass.
        if(d.mode==2){C3D_DepthMap(true,0,depth);C3D_DepthTest(true,GPU_GEQUAL,GPU_WRITE_COLOR);}
        C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
        if(d.flags&2){if(const auto* warp=courseDofWarp(d.archive))drawDofWarp(*warp);}
        else if(d.mode==1){C3D_TexBind(1,&dofMaskTex_);bloomQuad(dofBlurTex_[1],width,height,400,240,0,0,256,128,&dofMaskTex_);C3D_TexBind(1,nullptr);}
        else bloomQuad(dofBlurTex_[1],width,height,400,240,0,0);
    }
    sceneDepthMap(projection_);
    bloomPass(topTarget(),400,240);replace();
    bloomQuad(dofCompositeTex_,400,240,400,240,0,0);
    for(unsigned unit=0;unit<3;++unit)C3D_TexBind(unit,nullptr);
    auto* e=env();C3D_TexEnvSrc(e,C3D_Both,GPU_TEXTURE0,GPU_PRIMARY_COLOR);C3D_TexEnvFunc(e,C3D_Both,GPU_MODULATE);
    C3D_AlphaBlend(GPU_BLEND_ADD,GPU_BLEND_ADD,GPU_SRC_ALPHA,GPU_ONE_MINUS_SRC_ALPHA,GPU_ONE,GPU_ONE_MINUS_SRC_ALPHA);
    uploadProjection(projectionLoc_,projection_);spriteStateReady_=false;dofDrawing_=false;
}
