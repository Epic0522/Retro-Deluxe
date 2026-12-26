// Fixed-source visual fallback for the two DX tunnel versions. Keep the two
// direct surface albedo, raster and authored alpha. Discard the shadow RGB,
// environment contribution and the preceding subtract-half bias.
// This deliberately changes GX color arithmetic and is not parity.
import {createHash} from 'node:crypto';
import {compileMaterialTev} from './rd_register_tev.js';
export function compileSurfaceFallback(material:any, context:any, archive:any){
 const hashes:Record<string,string>={rd_dx_201_0:'271c0ab496f497d4b5ecf9edccf7adefdcce619629952bfc478b1fd398c9b36b',rd_dx_201_1:'f794e69334808d036a54c4c65120fe02160f6362a27ba9c437c62fc3b1776b8e'};
 if(!context||hashes[context.course]!==context.brresSha256||createHash('sha256').update(JSON.stringify(material)).digest('hex')!=='86f93b293d133ae38399e42972c4ef0b9d2a00cc804a403fd68ca0aa879b58cb')return null;
 if([archive.clr0,archive.pat0].some((clips:any[])=>clips.some((c:any)=>c.matAnimations.some((m:any)=>m.materialName===material.name))))return null;
 for(const clip of archive.srt0)for(const a of clip.matAnimations){
  if(a.materialName===material.name&&a.texAnimations.some((t:any,i:number)=>t&&i!==2))return null;
 }
 const copy=structuredClone(material);copy.gxMaterial.tevStages.splice(1,1);copy.gxMaterial.tevStages[0].colorBias=0;
 const result=compileMaterialTev(copy,true);
 if(!result.program||JSON.stringify(result.bindings)!=='[{"map":1,"coord":1},{"map":0,"coord":0}]'||result.environmentIndex!==undefined||result.projection)throw Error('Surface fallback compiler contract changed');
 // texture0 is the original shadow/bake: keep its alpha only. texture1 is
 // the authored albedo, multiplied by raster. Both are independently UV'd.
 // One PICA stage: RGB=texture1*raster; alpha=texture0.a*raster.a.
 if(JSON.stringify(result.program)!=='[[3,3,0,1,1,4294967295,0,0],[244,15,0,1,0,4294967295,0,0]]')throw Error('Surface fallback base program changed');
 return {...result,program:[[4,3,0,1,1,0xffffffff,0,0]]};
}
