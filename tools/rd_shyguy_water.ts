// Shy Guy Falls DX8.1 water approximation. Original material and SRT remain
// untouched; only this pinned course/material may use the synthetic chain.
import {createHash} from 'node:crypto';
import {compileTev} from './gx_tev.js';
const pins:Record<string,string>={
 'wtaer.003':'7060eb30de44f6014f3cff1a376d048a4194d829cb1d243fe9d12492b75f777d',
 'waterfall.003':'20bfe1fd545ed96b0f7ca9c7317760778eab4b3a9aec0fc9523ef81eb071df13'
};
const brres='01dccc715426e7870eed3e7b94f3b15fdcc1b54e1c91cd758c6f252cf44dc4cb';
export function compileShyGuyWater(material:any,context:any){
 if(context?.course!=='rd_dx_127_0'||context?.brresSha256!==brres||
    !pins[material.name]||createHash('sha256').update(JSON.stringify(material)).digest('hex')!==pins[material.name])return null;
 const m=structuredClone(material),stages=m.gxMaterial.tevStages;
 // No displacement sampler survives: source UV animation is still bound to
 // each retained direct texture. Source projected glow is represented by its
 // intensity mean; omitted waterfall alpha-map term uses its squared mean.
 m.gxMaterial.indTexStages=[];
 const glow=.24075617,glowSq=.09038969,fall=.64281078,fallSq=.41899475;
 const set=(s:any,kind:string,args:number[])=>'ABCD'.split('').forEach((c,i)=>s[kind+'In'+c]=args[i]);
 if(material.name==='wtaer.003'){
  m.gxMaterial.tevStages=stages.slice(0,3);
  const c=m.colorRegisters[3];c.r+=glow*.5;c.g+=glow*.5;c.b+=glow*.5;
  const last=stages[2];set(last,'color',[15,0,13,6]);set(last,'alpha',[7,7,7,0]);last.colorScale=0;
 }else{
  const r1=m.colorRegisters[1],r2=m.colorRegisters[2],r3=m.colorRegisters[3];
  const rgb=['r','g','b'];
  for(const c of rgb){m.colorRegisters[0][c]=(r3[c]*(1-glow)+r1[c]*glow)*.25;r2[c]*=.5;r3[c]=.5*(r3[c]*(1-fall)+fallSq);}
  m.colorConstants[0].a=r3.a+r1.a*glowSq/8;
  m.gxMaterial.tevStages=stages.slice(1,3);
  const first=m.gxMaterial.tevStages[0];set(first,'alpha',[7,7,7,6]);first.konstAlphaSel=12;
  set(m.gxMaterial.tevStages[1],'alpha',[7,7,7,0]);
  const last=structuredClone(stages[3]);set(last,'color',[15,0,12,6]);set(last,'alpha',[7,7,7,0]);last.colorScale=0;
  m.gxMaterial.tevStages.push(last);
 }
 for(const s of m.gxMaterial.tevStages){s.indTexMatrix=0;s.indTexStage=0;s.alphaRegId=0;}
 const compiled=compileTev(m);
 if(!compiled.program)return null;
 return {...compiled,approximation:'direct texture layers; mean projected glow and omitted waterfall layer; indirect warp omitted'};
}
