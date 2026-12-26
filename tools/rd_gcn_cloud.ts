// Original GCN cloud material: only the pinned Wii conversion and one material.
// J3D BTK centre/rotation/translation semantics; no guessed rotation or speed.
import fs from 'node:fs';import path from 'node:path';
import {mat4} from 'gl-matrix';import ArrayBufferSlice from '../vendor/noclip/src/ArrayBufferSlice.js';import {createHash} from 'node:crypto';import {compileTev} from './gx_tev.js';
const PIN='b3621074623b26435da2948fafd108a312f6176e20ba6fc823b4d9869b6c6cff';
export function originalGcnCloudTextures(archive:any,context:any,root:string){
 if(context?.course!=='rd_dx_71_0'||context.brresSha256!==PIN)return;
 const recipe=JSON.parse(fs.readFileSync(path.join(root,'project/rd-gcn-cloud-original-20261106.json'),'utf8'));
 for(const t of recipe.sourceTextures){const b=fs.readFileSync(path.join(root,t.path));
  if(createHash('sha256').update(b).digest('hex')!==t.sha256)throw Error('Original GCN cloud texture changed');
  archive.tex0.push({name:t.runtimeName,format:t.format,width:t.width,height:t.height,mipCount:1,minLOD:0,maxLOD:0,data:new ArrayBufferSlice(b.buffer,b.byteOffset,b.byteLength),paletteData:null,paletteFormat:null});
 }
}
export function originalGcnCloud(source:any,context:any,root:string){
 if(context?.course!=='rd_dx_71_0'||context.brresSha256!==PIN||source.name!=='toumei10_v')return null;
 const recipe=JSON.parse(fs.readFileSync(path.join(root,'project/rd-gcn-cloud-original-20261106.json'),'utf8'));
 const orig=recipe.material,clip=recipe.animations[0];if(clip.isMaya||clip.duration!==3600||clip.loopMode!==2)throw Error('Original GCN BTK contract changed');
 const sample=(t:any,f:number)=>{
  const a=t.frames;if(a.length===1||f<=a[0].time)return a[0].value;
  const i=a.findIndex((x:any)=>x.time>f);if(i<0)return a[a.length-1].value;
  const l=a[i-1],r=a[i],d=r.time-l.time,u=(f-l.time)/d;
  return (2*u*u*u-3*u*u+1)*l.value+(u*u*u-2*u*u+u)*d*l.tangentOut+(-2*u*u*u+3*u*u)*r.value+(u*u*u-u*u)*d*r.tangentIn;
 };
 const matrix=(index:number,f:number)=>{
  const a=clip.uvAnimationEntries.find((a:any)=>a.texGenIndex===index);
  if(!a){const m=orig.texMatrices[index].matrix;return mat4.fromValues(...Array.from({length:16},(_,i)=>m[i])as[number,number,number,number,number,number,number,number,number,number,number,number,number,number,number,number]);}
  const ss=sample(a.scaleS,f),st=sample(a.scaleT,f),theta=sample(a.rotationQ,f)*Math.PI,c=Math.cos(theta),s=Math.sin(theta),m=mat4.create();
  m[0]=ss*c;m[4]=-ss*s;m[1]=st*s;m[5]=st*c;
  m[12]=sample(a.translationS,f)+a.centerS-m[0]*a.centerS-m[4]*a.centerT;
  m[13]=sample(a.translationT,f)+a.centerT-m[1]*a.centerS-m[5]*a.centerT;return m;
 };
 const m=structuredClone(source),coord=[1,2,0],maps=[1,2,0];
 m.gxMaterial.tevStages=orig.gxMaterial.tevStages.map((s:any)=>({...s,texMap:maps[s.texMap],texCoordId:coord[s.texCoordId]}));
 m.gxMaterial.indTexStages=orig.gxMaterial.indTexStages.map((s:any)=>({...s,texture:maps[s.texture],texCoordId:coord[s.texCoordId]}));
 // J3D stores [C0,C1,C2,PREV]; BRRES and compileTev use [PREV,C0,C1,C2].
 // In particular C0 is the authored yellow (.098,.098,0), not white C1.
 m.colorRegisters=[orig.colorRegisters[3],...orig.colorRegisters.slice(0,3)];m.colorConstants=orig.colorConstants;
 m.samplers=[recipe.samplers[2],recipe.samplers[0],recipe.samplers[1]].map((s:any)=>({...s,namePalette:null}));
 m.samplers[0].name="rd_gcn_cloud_rainbow02";m.samplers[2].name="rd_gcn_cloud_indwp13";
 const sourceIndex=[2,0,1];
 for(let i=0;i<3;i++){m.texSrts[i].srtMtx=matrix(sourceIndex[i],0);m.texSrts[i].effectMtx=mat4.create();}
 m.gxMaterial.texGens[0]={type:1,source:4,matrix:60,normalize:false,postMatrix:64};
 m.gxMaterial.texGens[1]={type:0,source:0,matrix:0,normalize:false,postMatrix:67};
 m.gxMaterial.texGens[2]={type:1,source:4,matrix:60,normalize:false,postMatrix:70};
 m.texSrts[0].mapMode=m.texSrts[2].mapMode=0;m.texSrts[1].mapMode=2;
 m.indTexMatrices=orig.indTexMatrices.map((x:any)=>{const scale=x[3]/1024;return new Float32Array([Math.trunc(x[0]/scale)*scale,Math.trunc(x[1]/scale)*scale,Math.trunc(x[2]/scale)*scale,scale,Math.trunc(x[4]/scale)*scale,Math.trunc(x[5]/scale)*scale,Math.trunc(x[6]/scale)*scale,0]);});
 const copy=structuredClone(m);for(const s of copy.gxMaterial.tevStages){s.indTexMatrix=0;s.indTexBiasSel=0;}
 const compiled=compileTev(copy);if(!compiled.program||!compiled.projection||compiled.bindings.length!==2)throw Error('Original cloud direct TEV compile: '+compiled.reason);
 return {material:m,compiled,frames:clip.duration,matrix:(i:number,f:number)=>matrix(sourceIndex[i],f),sourceArchiveSHA256:recipe.sourceArchiveSHA256};
}
