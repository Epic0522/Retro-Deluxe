// Fixed-source moon fallback: retain the original shadow and asteroid layers
// and brown C0 as a tint; GX additive bias/scale are deliberately omitted.
import {createHash} from 'node:crypto';
import {compileMaterialTev} from './rd_register_tev.js';
export function compileRainbow1192Moon(material:any,context:any,archive:any){
 if(context?.course!=='rd_dx_119_2'||context.brresSha256!=='4b18578b2da58aaa5280ca24e45eaebf7517713896c35a6c829b11184b25a4c1'||createHash('sha256').update(JSON.stringify(material)).digest('hex')!=='3f7f56fc6d5cd1d76a8b54ed50f84c8163f9c5ef3c9c2ba0a16bce030faf4ac7')return null;
 if([archive.clr0,archive.srt0,archive.pat0].some((clips:any[])=>clips.some((clip:any)=>clip.matAnimations.some((x:any)=>x.materialName===material.name))))return null;
 const copy=structuredClone(material),s=copy.gxMaterial.tevStages[1];s.colorBias=0;s.colorScale=0;
 const result=compileMaterialTev(copy,true);
 if(!result.program||JSON.stringify(result.bindings)!=='[{"map":1,"coord":1},{"map":0,"coord":0}]'||JSON.stringify(result.program)!=='[[3,3,0,1,1,4294967295,0,0],[3828,15,0,8,0,4284052620,0,0]]')throw Error('Moon fallback source program changed');
 return {...result,program:[result.program[0],[244,15,0,1,0,0xffffffff,0,0],[239,15,0,1,0,0xff59748c,0,0]],policy:'both-textures-C0-tint; additive bias and half-scale omitted'};
}
