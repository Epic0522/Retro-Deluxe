import {createHash} from 'node:crypto';
import path from 'node:path';
import {compileMaterialTev} from './rd_register_tev.js';
// 119:1/2 identical-source rotating M_obj_jump only; no stock objects.
export function compileRainbowColumnBoard(material:any, archive:any, input:string, brresSha256:string){
 const expected:Record<string,string>={ef_dashboard:'45adb7e9097fd935fef239d93d86fe5a01f8fcbc15596d5fad4cb38917a992b4',ef_glideboard:'f6823edaa0bd88dd09f358b9a3d9639e2d4afd6ac0860db61313a7218c9d753b'};
 if(!/[/\\]assets[/\\]courses[/\\]rd_dx_119_[12][/\\]M_obj_jump\.brres$/.test(path.resolve(input))||brresSha256!=='1c57f3c31fef90498d30b746bc74dfc336360c36941671c1b9bf3c1c0e25ec75'||!expected[material.name]||createHash('sha256').update(JSON.stringify(material)).digest('hex')!==expected[material.name])return null;
 if([archive.clr0,archive.pat0].some((clips:any[])=>clips.some((c:any)=>c.matAnimations.some((m:any)=>m.materialName===material.name))))return null;
 const copy=structuredClone(material);
 if(material.name==='ef_dashboard')copy.gxMaterial.tevStages[1].colorBias=0; // Approximation: omit negative half bias, restore arrow.
 else copy.gxMaterial.tevStages=copy.gxMaterial.tevStages.slice(1); // drop normal-map alpha modulation; preserve base and arrow.
 for(const s of copy.gxMaterial.tevStages)s.indTexMatrix=0;
 const r=compileMaterialTev(copy,true);
 if(!r.program||JSON.stringify(r.bindings)!=='[{"map":0,"coord":0},{"map":1,"coord":1}]'||r.environmentIndex!==undefined||r.projection)throw Error('rainbow column board compiler contract changed: '+JSON.stringify(r));
 return {...r,policy:material.name==='ef_dashboard'?'negative-half-colour-bias-omitted':'normal-modulation-and-indirect-warp-omitted'};
}
