// Reuse the existing compiler when each live GX register channel is either
// the latest value in that channel or an untouched initial register constant.
// RGB and alpha register ownership are tracked independently.
import {compileTev} from './gx_tev.js';
import {compileBinaryEndpointTev} from './rd_constant_tev.js';
import {describeRetailLightTexture} from './rd_light_texture.js';

export function compileRegisterTev(material:any){
 const copy=JSON.parse(JSON.stringify(material));
 const stages=copy.gxMaterial.tevStages;
 let currentColor=-1,currentAlpha=-1;
 const writtenColor=new Set<number>(),writtenAlpha=new Set<number>();
 let remapped=false;
 try {
  for(let i=0;i<stages.length;i++){
   const stage=stages[i];
   const select=(reg:number,alpha:boolean)=>{
    const current=alpha?currentAlpha:currentColor, written=alpha?writtenAlpha:writtenColor;
    if(i===0)return reg;
    if(reg===current)return 0;
    if(written.has(reg)||reg===0)throw new Error('register value is not available in previous');
    return reg;
   };
   for(const c of 'ABCD'){
    const key='colorIn'+c, v=stage[key];
    if(v<8){const alpha=!!(v&1);stage[key]=2*select(Math.floor(v/2),alpha)+(alpha?1:0);}
    const ak='alphaIn'+c, a=stage[ak];
    if(a<4)stage[ak]=select(a,true);
   }
   const rgb=stage.colorRegId, alpha=stage.alphaRegId;
   if(rgb!==0||alpha!==0)remapped=true;
   currentColor=rgb;currentAlpha=alpha;
   writtenColor.add(rgb);writtenAlpha.add(alpha);
   stage.colorRegId=0;stage.alphaRegId=0;
  }
  if(!remapped)return {reason:'no non-prev register writes'};
  return compileTev(copy);
 }catch(error){return {reason:(error as Error).message};}
}

export function compileMaterialTev(material:any,allowQuantizedEndpoints=false){
 const direct=compileTev(material);
 if(direct.reason==='generated light texture'){
  const light=describeRetailLightTexture(material);
  if(light)return {program:light.program,bufferRgb:0,bufferAlpha:0,
   bindings:[light.surface,light.generated0??{unused:true},light.generated],generatedLight:light.generated.light};
 }
 if(direct.reason==='TEV operation or register'){
  const registered=compileRegisterTev(material);
  return registered.program?{...registered,registerRemapped:true}:{...direct,registerReason:registered.reason};
 }
 if(direct.reason==='multiple RGB constants'){
  const split=compileBinaryEndpointTev(material,allowQuantizedEndpoints);
  return split.program?{...split,constantRemapped:true}:{...direct,constantReason:split.reason};
 }
 return direct;
}
