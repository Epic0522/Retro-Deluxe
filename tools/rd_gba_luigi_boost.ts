// Source-pinned GBA Luigi airport remake: all three TEV samples survive.
// TEX0 is static; two independent animated UVs occupy the usual UV pairs.
import {compileTev} from './gx_tev.js';
export function compileGbaLuigiBoost(material:any,context:any,archive:any){
 if(context?.course!=='rd_dx_44_2'||context.brresSha256!=='5253062dc6951c3114567e4b1fae6d6ec77603f41979e4cbb96506dc435c9dc2'||material?.name!=='Boost')return null;
 const names=material.samplers.map((s:any)=>s?.name);
 if(JSON.stringify(names)!=='["ef_dashboard03_alb","dash_bmp","us_arrow_typeA"]')throw Error('Luigi Boost samplers changed');
 const clips=archive.srt0.flatMap((c:any)=>c.matAnimations.filter((m:any)=>m.materialName==='Boost').map((m:any)=>({c,m})));
 if(clips.length!==1||clips[0].c.duration!==200||clips[0].c.loopMode!==1||clips[0].m.texAnimations[0])throw Error('Luigi Boost animation changed');
 const identity=Array.from({length:16},(_,i)=>i%5===0?1:0);
 if(JSON.stringify(Array.from(material.texSrts[0].srtMtx))!==JSON.stringify(identity)||material.gxMaterial.texGens[0].source!==4||
    [archive.clr0,archive.pat0].some((clips:any[])=>clips.some((c:any)=>c.matAnimations.some((m:any)=>m.materialName==='Boost'))))throw Error('Luigi static third coordinate changed');
 const copy=structuredClone(material);
 // Retain the port's existing unwarped indirect-coordinate policy. The
 // native indirect sampler still contributes its exact colour TEV stage.
 copy.gxMaterial.tevStages[1].indTexMatrix=0;
 copy.gxMaterial.tevStages[1].texSwapTable=[0,1,2,3];
 copy.gxMaterial.tevStages[2].texCoordId=1;
 const compiled=compileTev(copy);
 if(!compiled.program||JSON.stringify(compiled.bindings)!=='[{"map":2,"coord":2},{"map":1,"coord":1},{"map":0,"coord":1}]'||compiled.thirdCoordSource!==1)throw Error('Luigi Boost TEV '+compiled.reason);
 // GX replicates the indirect texture's green channel into RGB. PICA
 // supplies that channel directly through its texture operand8.
 for(const stage of compiled.program)for(let slot=0;slot<3;slot++)if(((stage[0]>>(slot*4))&15)===4){
  if(((stage[2]>>(slot*4))&15)!==0)throw Error('Unexpected Luigi green operand');
  stage[2]|=8<<(slot*4);
 }
 return {...compiled,primaryMap:2,primaryCoord:2,secondaryMap:1,secondaryCoord:1,staticThirdCoord:0,
  reflection:{mode:36,thirdMap:0,constant:0,add:2,uv:[1,0,0,0,1,0]}};
}
