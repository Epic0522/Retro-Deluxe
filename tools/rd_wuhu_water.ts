// Wuhu Loop uses two independently warped projected glow samples followed
// by its visible mt_water wave mask. Keep the source RGB/alpha equations.
// The 3DS path transfers the second warp's authored motion to the wave UV;
// its two per-pixel indirect lookups remain a bounded approximation.
import {createHash} from 'node:crypto';
import {mat4} from 'gl-matrix';
import {bindSRT0Animator} from '../vendor/noclip/src/rres/brres.js';
import {compileMaterialTev} from './rd_register_tev.js';

function selected(material:any,context:any){
 if(context?.course!=='rd_dx_108_1'||material.name!=='mt_water.001')return false;
 if(context.brresSha256!=='0772c9bed9d008ee91a3b7459ab3b0e6deb5db31f153595b34adc97471da7c59'||
    createHash('sha256').update(JSON.stringify(material)).digest('hex')!=='c907c900af47f7d8a9c7c3e98af1863c29a42539db81a3263889b875f686aed2')
  throw Error('Wuhu Loop water source changed');
 return true;
}

export function compileWuhuWater(material:any,context:any){
 if(!selected(material,context))return null;
 const copy=structuredClone(material);
 for(const stage of copy.gxMaterial.tevStages)stage.indTexMatrix=0;
 copy.gxMaterial.indTexStages=[];
 const result=compileMaterialTev(copy,true);
 if(!result.program||!result.projection||JSON.stringify(result.bindings)!=='[{"map":0,"coord":0},{"map":2,"coord":2}]')
  throw Error('Wuhu Loop water compiler contract changed');
 // The compiler normalizes its projected input to slot0. The course
 // renderer binds wave to slot0 and projected glow to slot1.
 for(const row of result.program)for(const channel of [0,1]){
  const original=row[channel];let mapped=0;
  for(let input=0;input<3;++input){
   const source=(original>>(input*4))&15;
   const destination=source===3?4:source===4?3:source;
   mapped|=destination<<(input*4);
  }
  row[channel]=mapped;
 }
 return result;
}

export function wuhuWaveAnimator(material:any,context:any,archive:any,controller:any,coord:number){
 if(coord!==2||!selected(material,context))return null;
 const clip=archive.srt0.find((clip:any)=>clip.matAnimations.some((m:any)=>m.materialName===material.name));
 if(!clip||clip.duration!==300||clip.loopMode!==1)throw Error('Wuhu Loop wave animation changed');
 const source=bindSRT0Animator(controller,clip,material.name,3);
 if(!source)throw Error('Missing original Wuhu Loop indirect-wave motion');
 controller.setTimeInFrames(0);
 const first=mat4.create();source.calcTexMtx(first);
 const inverse=mat4.invert(mat4.create(),first);
 if(!inverse)throw Error('Singular original Wuhu Loop wave matrix');
 const base=material.texSrts[2].srtMtx,current=mat4.create(),delta=mat4.create();
 return {calcTexMtx(out:mat4){
  source.calcTexMtx(current);
  mat4.mul(delta,current,inverse);
  mat4.mul(out,delta,base);
 }};
}
