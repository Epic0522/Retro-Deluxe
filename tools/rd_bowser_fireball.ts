// This source's two original meshes are retained. Coordinates in the second
// GX stage use an indirect warp that is not implemented here; only the colour
// and alpha equations are lowered, with byte-quantized PICA intermediates.
import {createHash} from 'node:crypto';
import {compileMaterialTev} from './rd_register_tev.js';
export function compileBowserFireball(material:any,brresHash:string){
 if(brresHash!=='9941e404ddf472d51f595f5e56e13b739d3537b8296236b3b5ccd26b5af6a79d')return null;
 const hash=createHash('sha256').update(JSON.stringify(material)).digest('hex');
 if(hash==='6ad5fe775494eadb93907bfc34b06a020d4bc087ea1f25e059cda0e5e7b808cc'){
  const [c0,c1]=[material.colorRegisters[1],material.colorRegisters[2]];
  const pack=(rgb:any,a:number)=>[rgb.r,rgb.g,rgb.b,a].reduce((v:number,x:number,i:number)=>(v|(Math.round(x*255)<<(i*8)))>>>0,0);
  // GX: P=clamp(Tenv*.25), A=clamp((1-Tenv.a)*2),
  // RGB=clamp(lerp(C1,C0,Tfire)+P), alpha=clamp(A-C0.a*Tfire.a).
  // Previous-buffer captures stage 1 in both channels.
  return {primaryMap:1,primaryCoord:1,secondaryMap:0,secondaryCoord:0,
   reflection:{mode:32,constant:0,add:0,uv:[1,0,0,0,1,0]},
   stages:[
    [4|(14<<4),4,1<<12,1,0,0xff808080,0,1],
    [15|(14<<4),15,0,1,0,0xff808080,0,0],
    [14|(3<<4),3|(14<<4),1<<4,1,1,pack(c1,c0.a),0,0],
    [14|(3<<4)|(15<<8),15,0,8,0,pack(c0,1),0,0],
    [13|(15<<4),13|(15<<4),0,2,5,0xffffffff,0,0]],bufferRgb:2,bufferAlpha:2};
 }
 if(hash==='e38bfa4acfdbe3bdf98313394e4dbc7335de70a5e218688ad186b4531832d409'){
  const copy=structuredClone(material);copy.gxMaterial.indTexStages=[];
  for(const stage of copy.gxMaterial.tevStages){stage.indTexMatrix=0;stage.indTexBiasSel=0;}
  const compiled=compileMaterialTev(copy,true);
  if(!compiled.program||compiled.bindings.length!==1)return null;
  return {primaryMap:0,primaryCoord:0,secondaryMap:-1,secondaryCoord:0,reflection:null,
   stages:compiled.program,bufferRgb:compiled.bufferRgb,bufferAlpha:compiled.bufferAlpha};
 }
 return null;
}
