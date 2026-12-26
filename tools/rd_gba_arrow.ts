// DX GBA Rainbow Road Remake, exact source only. GX uses K0 * raster plus
// C0 alpha * EnvCamera. PICA normalizes this normal while GX does not: the
// existing EnvCamera route is an explicit bounded visual approximation.
import {createHash} from 'node:crypto';
import {compileMaterialTev} from './rd_register_tev.js';
export function compileGbaArrow(material:any, context:any, archive:any){
 if(!['rd_dx_55_0','rd_dx_55_2'].includes(context?.course)||context.brresSha256!=='51db83675868cf1df9fb3af81c26c7b72a5817c031e7de44dcbf21fc2dc9086e'||
    createHash('sha256').update(JSON.stringify(material)).digest('hex')!=='7cd06765a45a59052ceb352677a9dc8f5e23a1544db8b1bc3f90be841b77c356')return null;
 if([archive.clr0,archive.srt0,archive.pat0].some((clips:any[])=>clips.some((c:any)=>c.matAnimations.some((m:any)=>m.materialName===material.name))))return null;
 const adjusted=structuredClone(material);adjusted.gxMaterial.texGens[0].normalize=true;
 const result=compileMaterialTev(adjusted,true);
 if(!result.program||result.environmentIndex!==0||result.bindings?.length!==1||result.bindings[0].map!==0||result.bindings[0].coord!==0)throw Error('GBA arrow compiler contract changed');
 return result;
}
