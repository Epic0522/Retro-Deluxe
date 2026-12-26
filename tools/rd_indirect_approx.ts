// Explicit visual approximation: retain direct sampling and the complete
// colour/alpha chain, but omit active GX indirect coordinate displacement.
// Callback avoids a dependency cycle with compileMaterialTev.
export function compileIndirectApprox(material:any, compile:(value:any)=>any){
 const gx=material.gxMaterial, stages=gx?.tevStages, ind=gx?.indTexStages;
 if(!Array.isArray(stages)||!Array.isArray(ind))return {reason:'missing indirect metadata'};
 if(stages.some((s:any)=>s.indTexWrapS||s.indTexWrapT||s.indTexAddPrev||s.indTexAlphaSel||s.indTexUseOrigLOD||s.channelId===5||s.channelId===6))return {reason:'indirect side effects'};
 const active=stages.map((s:any,index:number)=>({index,stage:s})).filter(({stage}:any)=>stage.indTexMatrix&&stage.indTexStage<ind.length);
 if(!active.length)return {reason:'no active indirect displacement'};
 const copy=JSON.parse(JSON.stringify(material));
 for(const {index} of active)copy.gxMaterial.tevStages[index].indTexMatrix=0;
 const result=compile(copy);
 if(!result.program)return {reason:result.reason,baseCompile:result};
 return {...result,approximation:{kind:'omitted-indirect-coordinate-displacement',severity:'unverified',originalReferenceRequired:true,sourceMaterial:{name:material.name,index:material.index},
  stages:active.map(({index,stage}:any)=>({index,indTexStage:stage.indTexStage,indTexMatrix:stage.indTexMatrix,indTexFormat:stage.indTexFormat,indTexBiasSel:stage.indTexBiasSel,texMap:stage.texMap,texCoordId:stage.texCoordId})),
  sourceIndirectStages:JSON.parse(JSON.stringify(ind)),sourceIndirectMatrices:JSON.parse(JSON.stringify(material.indTexMatrices??[]))}};
}
