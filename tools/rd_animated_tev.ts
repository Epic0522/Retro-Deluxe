// Preserve a single authored CLR0 clip when its only GPU change is one
// constant-colour stage. Other animation channels need separate runtime paths.
import {bindCLR0Animator} from '../vendor/noclip/src/rres/brres.js';
import {colorToRGBA8,colorFromRGBA8} from '../vendor/noclip/src/Color.js';
import AnimationController from '../vendor/noclip/src/AnimationController.js';
import {compileMaterialTev} from './rd_register_tev.js';

// All matching clips must leave every affected source color exactly unchanged.
// A one-element CLR track is the source format's constant representation;
// sampling a few frames of an arbitrary track is not sufficient proof.
function identityClrTracks(material:any,clips:any[]):number[]|null{
 const indices=new Set<number>();
 for(const clip of clips){
  if(typeof clip.name!=='string'||!clip.name||!Number.isInteger(clip.duration)||clip.duration<1||
     clip.duration>65534||![0,1].includes(clip.loopMode)||!Array.isArray(clip.matAnimations))return null;
  const matching=clip.matAnimations.filter((m:any)=>m.materialName===material.name);
  if(matching.length!==1||!Array.isArray(matching[0].clrAnimations))return null;
  const tracks=matching[0].clrAnimations;
  for(let i=0;i<tracks.length;i++){
   const track=tracks[i];if(!track)continue;
   if(i<4||i>10||!Number.isInteger(track.mask)||track.mask<0||track.mask>0xffffffff||
      !(Array.isArray(track.frames)||track.frames instanceof Uint32Array)||track.frames.length!==1||
      !Number.isInteger(track.frames[0])||track.frames[0]<0||track.frames[0]>0xffffffff)return null;
   const color=i<7?material.colorRegisters?.[i-3]:material.colorConstants?.[i-7];
   if(!color||!['r','g','b','a'].every(k=>Number.isFinite(color[k])&&color[k]>=0&&color[k]<=1))return null;
   const combined=(colorToRGBA8(color)&track.mask)|track.frames[0];
   const evaluated={r:0,g:0,b:0,a:0};colorFromRGBA8(evaluated,combined);
   if(!['r','g','b','a'].every(k=>(evaluated as any)[k]===color[k]))return null;
   indices.add(i);
  }
 }
 return indices.size?[...indices].sort((a,b)=>a-b):null;
}

export function compileAnimatedTev(material:any, clips:any[],allowQuantizedEndpoints=false){

 const relevant=clips.filter(clip=>clip.matAnimations.some((m:any)=>m.materialName===material.name));
 // A proved identity CLR track is equivalent to the original static color.
 // Unknown or genuinely animated inputs retain the existing strict path.
 if(!relevant.length)return compileMaterialTev(material,allowQuantizedEndpoints);
 if(allowQuantizedEndpoints){
  const identical=identityClrTracks(material,relevant);
  if(identical){
   const compiled=compileMaterialTev(material,true);
   if(compiled.program)return {...compiled,sourceAnimatedColors:identical};
  }
 }
 if(relevant.length!==1)return {reason:'multiple CLR0 clips require runtime selection'};
 const clip=relevant[0],track=clip.matAnimations.find((m:any)=>m.materialName===material.name);
 if(track.clrAnimations.slice(0,4).some(Boolean))return {reason:'animated material or ambient raster input'};
 const count=clip.loopMode===1?clip.duration:clip.duration+1;
 if(!Number.isInteger(count)||count<1||count>65535)return {reason:'CLR0 duration outside TEV colour track'};
 const controller=new AnimationController();
 const tracks=track.clrAnimations.map((data:any,index:number)=>{
  if(!data)return null;
  const bank=index<7?'colorRegisters':'colorConstants',register=index<7?index-3:index-7;
  return {bank,register,index,data,animator:bindCLR0Animator(controller,clip,material.name,index)};
 }).filter(Boolean);
 const prepared=structuredClone(material);
 // This narrowly proven CLR form changes C0 alpha only. Its RGB remains a
 // static interpolation endpoint; mark alpha so even 0/1 cannot fold away.
 const alphaOnly=allowQuantizedEndpoints&&[0,1].includes(clip.loopMode)&&typeof clip.name==='string'&&!!clip.name&&tracks.length>0&&
  clip.matAnimations.filter((m:any)=>m.materialName===material.name).length===1&&
  tracks.every(binding=>binding.index===4&&Number.isInteger(binding.data.mask)&&
   binding.data.mask>=0&&binding.data.mask<=0xffffffff&&
   (binding.data.mask>>>8)===0xffffff&&
   (Array.isArray(binding.data.frames)||binding.data.frames instanceof Uint32Array)&&
   binding.data.frames.length>0&&Array.from(binding.data.frames).every((v:any)=>
    Number.isInteger(v)&&v>=0&&v<=0xffffffff&&(v>>>8)===0));
 prepared.animatedTevInputs=alphaOnly?['R1.a']:tracks.map(binding=>(binding.bank==='colorRegisters'?'R':'K')+binding.register);
 const compiled=compileMaterialTev(prepared,alphaOnly);
 if(!compiled.program)return compiled;
 const samples:number[][]=[];
 const changed=new Set<number>();
 for(let frame=0;frame<count;++frame){
  const current=structuredClone(prepared);controller.setTimeInFrames(frame);
  for(const binding of tracks){
   const color={r:0,g:0,b:0,a:0};
   binding.animator.calcColor(color,material[binding.bank][binding.register]);
   current[binding.bank][binding.register]=color;
  }
  const result=compileMaterialTev(current,alphaOnly);
  if(!result.program||result.program.length!==compiled.program.length||
     JSON.stringify(result.bindings)!==JSON.stringify(compiled.bindings)||
     result.bufferRgb!==compiled.bufferRgb||result.bufferAlpha!==compiled.bufferAlpha||
     !!result.projection!==!!compiled.projection)return {reason:'CLR0 changes compiled TEV structure'};
  for(let stage=0;stage<result.program.length;++stage){
   for(let field=0;field<8;++field){
    if(result.program[stage][field]===compiled.program[stage][field])continue;
    if(field!==5)return {reason:'CLR0 changes compiled TEV operands'};
    changed.add(stage);
   }
  }
  samples.push(result.program.map((row:number[])=>row[5]));
 }
 if(changed.size>1)return {reason:'CLR0 requires multiple TEV colour tracks'};
 if(!changed.size)return {...compiled,sourceAnimatedColors:tracks.map(binding=>binding.index)};
 const stage=[...changed][0];
 return {...compiled,sourceAnimatedColors:tracks.map(binding=>binding.index),colorTrack:{clipName:clip.name,stage,loop:clip.loopMode===1,samples:samples.map(row=>row[stage])}};
}
