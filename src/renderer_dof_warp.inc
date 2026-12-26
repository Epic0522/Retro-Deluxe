bool Renderer::initDofWarp(){
    dofWarpVertices_=static_cast<DofWarpVertex*>(linearAlloc(DofWarpPixels*sizeof(DofWarpVertex)));
    if(!dofWarpVertices_)return false;
    dofWarpShader_=DVLB_ParseFile(reinterpret_cast<u32*>(const_cast<std::uint8_t*>(DofWarpShader)),sizeof DofWarpShader);
    if(!dofWarpShader_||dofWarpShader_->numDVLE!=2)return false;
    shaderProgramInit(&dofWarpProgram_);dofWarpProgramReady_=true;
    if(R_FAILED(shaderProgramSetVsh(&dofWarpProgram_,&dofWarpShader_->DVLE[0]))||
       R_FAILED(shaderProgramSetGsh(&dofWarpProgram_,&dofWarpShader_->DVLE[1],2)))return false;
    dofWarpPixelsValid_=false;return true;
}
void Renderer::freeDofWarp(){
    if(dofWarpProgramReady_)shaderProgramFree(&dofWarpProgram_);
    dofWarpProgramReady_=false;dofWarpProgram_={};
    if(dofWarpShader_)DVLB_Free(dofWarpShader_);
    dofWarpShader_=nullptr;
    linearFree(dofWarpVertices_);dofWarpVertices_=nullptr;dofWarpPixelsValid_=false;
}
void Renderer::drawDofWarp(const CourseDofWarp& settings){
    if(!dofWarpVertices_||!dofWarpProgramReady_)return;
    // FrameBegin has waited for the previous GPU frame. The command snapshots
    // both phases, so the right eye reuses identical, immutable pixel vertices.
    if(!dofWarpPixelsValid_||dofWarpPhaseU_!=dofSettings_.phaseU||dofWarpPhaseV_!=dofSettings_.phaseV){
        buildDofWarpPixels(dofWarpVertices_,settings,dofSettings_.phaseU,dofSettings_.phaseV);
        flushGpuData(dofWarpVertices_,DofWarpPixels*sizeof(DofWarpVertex));
        dofWarpPhaseU_=dofSettings_.phaseU;dofWarpPhaseV_=dofSettings_.phaseV;dofWarpPixelsValid_=true;
    }
    const C3D_AttrInfo saved=*C3D_GetAttrInfo();
    C3D_BindProgram(&dofWarpProgram_);
    auto* attr=C3D_GetAttrInfo();AttrInfo_Init(attr);
    AttrInfo_AddLoader(attr,0,GPU_SHORT,2);AttrInfo_AddLoader(attr,1,GPU_FLOAT,2);
    auto* buffer=C3D_GetBufInfo();BufInfo_Init(buffer);
    BufInfo_Add(buffer,dofWarpVertices_,sizeof(DofWarpVertex),2,0x10);
    C3D_TexBind(0,&dofBlurTex_[1]);C3D_TexBind(1,dofSettings_.mode==1?&dofMaskTex_:nullptr);
    // Bound each command's count; one input point emits exactly two triangles.
    constexpr unsigned batch=DofWarpWidth*20;
    for(unsigned first=0;first<DofWarpPixels;first+=batch){
        const auto count=std::min(batch,DofWarpPixels-first);
        C3D_DrawArrays(GPU_GEOMETRY_PRIM,first,count);stats_.triangles+=count*2;++stats_.drawCalls;
    }
    C3D_TexBind(1,nullptr);C3D_BindProgram(&program_);
    auto restore=saved;C3D_SetAttrInfo(&restore);
    // BindProgram reloads the scene's float24 constants (including c95) and
    // disables GSH; bloomPass then restores its full post-quad matrices/state.
    spriteStateReady_=false;
}
