// Split A*(1-T)+B*T across two stages. Binary A makes the first term
// byte-exact; nonbinary constant A is available only as an explicit, labelled
// approximation because the extra intermediate introduces quantization.
import {compileTev} from './gx_tev.js';
export function compileBinaryEndpointTev(material:any,allowQuantizedEndpoints=false){
 const copy=JSON.parse(JSON.stringify(material));const stages=copy.gxMaterial.tevStages;
 const s=stages[0];
 if(!s||s.colorOp!==0||s.colorBias!==0||s.colorScale!==0||!s.colorClamp||s.colorRegId!==0||s.alphaRegId!==0||s.colorInD!==15||![8,9].includes(s.colorInC)||![2,4,6,12,14].includes(s.colorInA)||![2,4,6].includes(s.colorInB))return {reason:'not binary endpoint interpolation'};
 let endpoint:number[]|undefined;
 if(s.colorInA===12)endpoint=[1,1,1];
 else if(s.colorInA===14){
  const sel=s.konstColorSel;
  if(Number.isInteger(sel)&&sel>=0&&sel<=7)endpoint=Array(3).fill((8-sel)/8);
  else if(Number.isInteger(sel)&&sel>=12&&sel<32){
   const index=(sel-12)%4, color=copy.colorConstants?.[index];
   if(copy.animatedTevInputs?.includes('K'+index))return {reason:'animated binary endpoint'};
   if(color)endpoint=sel<16?[color.r,color.g,color.b]:Array(3).fill(color[['r','g','b','a'][Math.floor((sel-16)/4)]]);
  }
 }else {
  const reg=copy.colorRegisters[s.colorInA/2];
  if(reg)endpoint=[reg.r,reg.g,reg.b];
 }
 const binary=!!endpoint&&endpoint.every(v=>v===0||v===1);
 const approximate=!binary&&[2,4,6,14].includes(s.colorInA)&&allowQuantizedEndpoints;
 if(!binary&&!approximate)return {reason:'first endpoint is not binary'};
 if(approximate){
  // Limit newly enabled register endpoints to the sampled one/two-stage
  // family. Extra amplified stages need their own quantization evidence.
  if(s.colorInA!==14&&(stages.length>2||stages.slice(1).some((stage:any)=>
     ![0,1,3].includes(stage.colorScale)||![0,1,3].includes(stage.alphaScale))))return {reason:'unsupported quantized register chain'};
  if(s.colorInA!==14&&copy.animatedTevInputs?.some((key:string)=>key!=='R1.a'))return {reason:'animated quantized register chain'};
  const other=copy.colorRegisters?.[s.colorInB/2];
  if(!endpoint?.every(v=>Number.isFinite(v)&&v>=0&&v<=1)||!other||
     !['r','g','b'].every(k=>Number.isFinite(other[k])&&other[k]>=0&&other[k]<=1)||
     (s.colorInA!==14&&copy.animatedTevInputs?.includes('R'+(s.colorInA/2)))||
     copy.animatedTevInputs?.includes('R'+(s.colorInB/2))||
     stages.some((stage:any)=>!stage.colorClamp||!stage.alphaClamp))return {reason:'unsafe quantized endpoint'};
 }
 // The extra byte-quantized intermediate can be magnified by later colour
 // scaling. In real KONST-endpoint roads a later x2 exceeds 3/255; leave
 // scaled chains unsupported until an independently verified encoding exists.
 if(!approximate&&(s.colorInA===12||s.colorInA===14)&&stages.slice(1).some((stage:any)=>stage.colorScale!==0))return {reason:'binary constant endpoint followed by color scale'};
 // Both endpoints are untouched initial registers; the original stage alpha
 // remains in the first pass and the inserted pass preserves it unchanged.
 const second=JSON.parse(JSON.stringify(s));
 s.colorInB=15;
 second.colorInA=15;second.colorInB=material.gxMaterial.tevStages[0].colorInB;second.colorInD=0;
 second.alphaInA=7;second.alphaInB=7;second.alphaInC=7;second.alphaInD=0;
 second.alphaOp=0;second.alphaBias=0;second.alphaScale=0;second.alphaClamp=true;
 stages.splice(1,0,second);
 const result=compileTev(copy);
 return approximate&&result.program?{...result,quantizedEndpointApproximation:true}:result;
}
