// Pinned visual approximations for two non-stock source materials. The
// original sourceMaterial remains untouched; these are not full GX parity.
import {createHash} from 'node:crypto';
import {compileMaterialTev} from './rd_register_tev.js';
export function compileFallbackSurface(material:any, context:any, archive:any){
 const key=context?.course;
 const pins:Record<string,[string,string]>={
  rd_dx_119_2:['4b18578b2da58aaa5280ca24e45eaebf7517713896c35a6c829b11184b25a4c1','7c2d15aa811b241f2fcaffc4f22aadfb54b7f3f25481dc363ee0983984abfffc'],
  rd_dx_132_0:['377a4e5b341755fc2965750f4063bf3255bbd30449c86dab4bcb34453e6063c7','3ddbfadc99e74501435e2b2cb16ea9ec17eff2508f85db21124abfd7abc8db6b']};
 const pin=pins[key];if(!pin||context.brresSha256!==pin[0]||createHash('sha256').update(JSON.stringify(material)).digest('hex')!==pin[1])return null;
 // Do not freeze material animation; a later source change requires review.
 if([archive.clr0,archive.pat0].some((clips:any[])=>clips.some((c:any)=>c.matAnimations.some((m:any)=>m.materialName===material.name))))return null;
 for(const clip of archive.srt0)for(const anim of clip.matAnimations)if(anim.materialName===material.name){
  if(key==='rd_dx_132_0'||anim.texAnimations.some((t:any,i:number)=>t&&(i===2||i===6)))return null;
 }
 const copy=structuredClone(material),st=copy.gxMaterial.tevStages;
 if(key==='rd_dx_132_0'){
  // noclip GX generateTexAccess returns vec4(1) for TEXMAP_NULL. Replace
  // TEXA with one only in this fixed source's first alpha equation.
  st[0].alphaInB=6;st[0].konstAlphaSel=0;
  const result=compileMaterialTev(copy,true);
  if(!result.program||JSON.stringify(result.bindings)!=='[{"map":0,"coord":0}]')throw Error('tapas compiler contract changed');
  return {...result,policy:'source-null-texalpha-white'};
 }
 // Keep the previously selected albedo/raster colour approximation, but use
 // the source final alpha 5/8*raster rather than the unrelated mask alpha.
 // Emission/indirect distortion remain omitted; 159/255 quantizes 5/8.
 const first=structuredClone(st[0]),second=structuredClone(st[3]);
 Object.assign(first,{colorInA:15,colorInB:10,colorInC:12,colorInD:15,colorRegId:0,alphaInA:7,alphaInB:4,alphaInC:5,alphaInD:7,alphaRegId:0,channelId:0,colorBias:0,colorScale:0,alphaBias:0,alphaScale:0,colorClamp:true,alphaClamp:true});
 Object.assign(second,{colorInA:15,colorInB:8,colorInC:0,colorInD:15,colorRegId:0,alphaInA:7,alphaInB:7,alphaInC:7,alphaInD:0,alphaRegId:0,channelId:0,colorBias:0,colorScale:0,alphaBias:0,alphaScale:0,colorClamp:true,alphaClamp:true,indTexMatrix:0,indTexWrapS:0,indTexWrapT:0,indTexAddPrev:false});
 copy.gxMaterial.tevStages=[first,second];
 const result=compileMaterialTev(copy,true);
 if(!result.program||!result.projection||JSON.stringify(result.bindings)!=='[{"map":2,"coord":2},{"map":6,"coord":6}]')throw Error('rainbow road fallback compiler contract changed: '+JSON.stringify(result));
 const program=result.program.map((row:number[])=>row.slice());
 if(JSON.stringify(program)!=='[[0,4,0,0,1,4294967295,0,0],[243,15,0,1,0,4294967295,0,0]]')throw Error('Rainbow fallback program changed');
 program[0][1]=0xe0;program[0][5]=0x9fffffff;
 return {...result,program,policy:'albedo-raster-source-alpha-quantized'};
}
