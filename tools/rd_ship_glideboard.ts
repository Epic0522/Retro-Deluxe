import {createHash} from 'node:crypto';
import {compileMaterialTev} from './rd_register_tev.js';
// One three-UV fallback: preserve animated blue base and arrow, replacing
// only the independent grayscale normal variation by its source mean.
export function compileShipGlideboard(material:any,context:any){
 if(context?.course!=='rd_dx_113_1'||material.name!=='ef_glideboard')return null;
 if(context.brresSha256!=='8e7bb3c36a0994f174c246f2a75bf07acce969e0625750ca89c8da52625c1132'||
    createHash('sha256').update(JSON.stringify(material)).digest('hex')!=='a6e1a09796073e3a5f6a776d1b398cac4b919fe8baef1b0d27edbb42fc7d1aaa')
  throw Error('Shipyard blue glideboard source changed');
 const copy=structuredClone(material),normal=.08930735868565935;
 copy.colorRegisters[2]={r:normal,g:normal,b:normal,a:0};
 copy.colorConstants[1].a=150.2691650390625/255;
 Object.assign(copy.gxMaterial.tevStages[0],{colorInA:15,colorInB:15,colorInC:15,colorInD:4,colorBias:0,
  alphaInA:7,alphaInB:6,alphaInC:5,alphaInD:7,konstAlphaSel:29,texMap:255,texCoordId:255});
 const result=compileMaterialTev(copy,true);
 if(!result.program||JSON.stringify(result.bindings)!=='[{"map":1,"coord":1},{"map":0,"coord":0}]')
  throw Error('Shipyard blue base/arrow compiler contract changed');
 return {...result,policy:'source-blue-base-and-arrow; independent normal variation replaced by source mean'};
}
