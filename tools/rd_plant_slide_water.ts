// Plant Slide's source GX colour/alpha and moving wave layer. The existing
// projected-texture path retains the screen highlight. Indirect UV warp is
// still unsupported by this path and is explicitly recorded by the caller.
import {createHash} from 'node:crypto';
import {compileMaterialTev} from './rd_register_tev.js';
const pins:Record<string,{brres:string,materials:Record<string,string>}>= {
 rd_dx_112_0:{brres:'69dc7d3a09567e29ba728957da4c0946921509f8625cedfee00efb9a6bd36bba',materials:{
  mt_water_mat:'04e1a3be435475213f995caea18dc5a1dbece29474c5603fe0cf1ee95f950e1e',
  mt_water_back_mat:'484286050dd3e4187de2276300b31eaead9d02ae66d06de048aa2da8ca276a34',
  mt_River_mat:'49ecb08e97f41edd61cb6859f1e9b4264fdfec127cfb0400f6a2455bb3ddd4ea'}},
 rd_dx_112_1:{brres:'bbf76b2a3df8f664521b3d1f385a4bbb99d79314aebf99c32b26c889af37fa1a',materials:{
  mt_water_mat:'75554ed2dbaf10d01a88b6f8a500352c03ab16b704f28e8271719eaaa695af90',
  mt_water_back_mat:'f5175c20ea345422b0d2d0decaf0bff7845dc59d6ead58d72fe2021dbddb7022',
  mt_River_mat:'f04f612a3c74df2a2ce17f4f78a9fa229ed6982ff0585bb67780eb66ed8fad85'}}
};
export function compilePlantSlideWater(material:any,context:any){
 const pin=pins[context?.course];if(!pin||!pin.materials[material.name])return null;
 if(context.brresSha256!==pin.brres||createHash('sha256').update(JSON.stringify(material)).digest('hex')!==pin.materials[material.name])throw Error('Plant Slide water source changed');
 const copy=structuredClone(material),stages=copy.gxMaterial.tevStages;
 // GX first stage is C0 + (HALF-C0)*C1 + projected. Fold only its
 // constant part, preserving its clamp before the independently moving wave.
 const a=copy.colorRegisters[1],b=copy.colorRegisters[2];
 copy.colorRegisters[3]={r:a.r+(.5-a.r)*b.r,g:a.g+(.5-a.g)*b.g,b:a.b+(.5-a.b)*b.b,a:0};
 for(const s of stages)s.indTexMatrix=0;
 copy.gxMaterial.indTexStages=[];
 Object.assign(stages[0],{colorInA:15,colorInB:15,colorInC:15,colorInD:8});
 const add=structuredClone(stages[0]);
 Object.assign(add,{colorInA:0,colorInB:15,colorInC:15,colorInD:6,alphaInA:7,alphaInB:7,alphaInC:7,alphaInD:0});
 stages.splice(1,0,add);
 const result=compileMaterialTev(copy,true);
 if(!result.program||!result.projection||JSON.stringify(result.bindings)!=='[{"map":2,"coord":2},{"map":0,"coord":0}]')throw Error('Plant Slide water compiler contract changed');
 return result;
}
