import {retailLighting} from './retail_lighting.js';
// Explicitly require the full parsed material-animation collections. Unknown
// or malformed context is not evidence that the material is static.
export function staticLightAnimationContext(material:any,archive:any):boolean {
 if(typeof material?.name!=='string'||!material.name||!archive)return false;
 for(const name of ['clr0','pat0','srt0']){
  const clips=archive[name];if(!Array.isArray(clips))return false;
  for(const clip of clips){
   if(!clip||!Array.isArray(clip.matAnimations))return false;
   for(const entry of clip.matAnimations){
    if(typeof entry?.materialName!=='string'||!entry.materialName)return false;
    if(entry.materialName===material.name)return false;
   }
  }
 }
 return true;
}
// Identifies a proven subset of the existing retail light texture pipeline.
// The serialized program describes its arithmetic for offline checks only;
// the renderer owns texture units 1/2 and generates their contents dynamically.
export function describeRetailLightTexture(material:any) {
 const s=material?.gxMaterial?.tevStages;
 if(!Array.isArray(s))return null;
 if(s.length===3)return describeThreeLight(material);
 if(s.length!==2)return null;
 const [a,b]=s, key=(x:any,p:string)=>'ABCD'.split('').map(c=>x[p+'In'+c]).join(',');
 if(key(a,'color')!=='15,8,10,15'||key(a,'alpha')!=='7,4,5,7'||key(b,'alpha')!=='0,7,7,7')return null;
 const second=key(b,'color');if(second!=='15,8,1,0'&&second!=='15,10,8,0')return null;
 if(!s.every((x:any)=>x.colorOp===0&&x.colorBias===0&&x.colorScale===0&&x.colorClamp&&x.colorRegId===0&&x.alphaOp===0&&x.alphaBias===0&&x.alphaScale===0&&x.alphaClamp&&x.alphaRegId===0&&x.channelId===0&&!x.indTexMatrix&&!x.indTexWrapS&&!x.indTexWrapT&&!x.indTexAddPrev&&[x.texSwapTable,x.rasSwapTable].every((v:any)=>v?.join(',')==='0,1,2,3')))return null;
 const gx=material.gxMaterial,gen0=gx.texGens[a.texCoordId],gen1=gx.texGens[b.texCoordId],lm=material.samplers[b.texMap];
 if(lm?.wrapS!==0||lm.wrapT!==0||lm.minFilter!==1||lm.magFilter!==1||lm.lodBias!==0||gen1?.postMatrix!==64+b.texCoordId*3||![-1,0].includes(material.texSrts[b.texCoordId]?.refCamera))return null;
 if(!material.samplers[a.texMap]||material.samplers[a.texMap].name.startsWith('lm_')||lm?.name!=='lm_1'||gen0?.source!==4||gen1?.source!==1||gen1.type!==0||gen1.matrix!==33||!gen1.normalize||material.texSrts[b.texCoordId]?.mapMode!==1)return null;
 const id=(m:any)=>m&&Array.from({length:16},(_,i)=>m[i]===([0,5,10,15].includes(i)?1:0)).every(Boolean);
 if(!id(material.texSrts[b.texCoordId]?.srtMtx)||!id(material.texSrts[b.texCoordId]?.effectMtx))return null;
 const retail=retailLighting(material,false);
 if(retail.limitation||((retail.word>>2)&3)!==2)return null;
 return {surface:{map:a.texMap,coord:a.texCoordId,unit:0},generated:{map:b.texMap,coord:b.texCoordId,unit:2,light:1},retail,
  program:[[3,3,0,1,1,0,0,0],second==='15,8,1,0'?[5|(15<<4)|(15<<8),15,2<<4,8,0,0,0,0]:[5|(0<<4)|(15<<8),15,0,8,0,0,0,0]]};
}

// Retail's three-layer path: generated lm_0, albedo, generated lm_1.
// Only the exact non-biased chain and independently representable alpha apply.
function describeThreeLight(material:any) {
 const gx=material.gxMaterial,[a,b,c]=gx.tevStages;
 const key=(x:any,p:string)=>'ABCD'.split('').map(k=>x[p+'In'+k]).join(',');
 const original=key(a,'alpha')==='7,7,7,7'&&key(b,'alpha')==='7,4,5,7'&&key(c,'alpha')==='6,7,7,7'&&c.konstAlphaSel===31;
 // A source variant writes zero first, then albedo alpha * K2.a, and
 // preserves that result. The caller must independently prove no affected
 // CLR/PAT/SRT tracks before setting the explicit animation-proof marker.
 const unitAlpha=key(a,'alpha')==='7,7,6,7'&&key(b,'alpha')==='7,4,6,7'&&key(c,'alpha')==='0,7,7,7'&&
  a.konstAlphaSel===30&&b.konstAlphaSel===30&&material.colorConstants?.[2]?.a===1&&
  material.retailLightStaticAnimationProof===true&&!(material.animatedTevInputs?.length);
 if(key(a,'color')!=='15,8,11,10'||key(b,'color')!=='15,8,0,4'||key(c,'color')!=='15,8,1,0'||(!original&&!unitAlpha))return null;
 if(![a,b,c].every((x:any)=>x.colorOp===0&&x.colorBias===0&&x.colorScale===0&&x.colorClamp&&x.colorRegId===0&&x.alphaOp===0&&x.alphaBias===0&&x.alphaScale===0&&x.alphaClamp&&x.alphaRegId===0&&x.channelId===0&&!x.indTexMatrix&&!x.indTexWrapS&&!x.indTexWrapT&&!x.indTexAddPrev&&[x.texSwapTable,x.rasSwapTable].every((v:any)=>v?.join(',')==='0,1,2,3')))return null;
 if(!['r','g','b'].every(k=>material.colorRegisters[2]?.[k]===0))return null;
 const id=(m:any)=>m&&Array.from({length:16},(_,i)=>m[i]===([0,5,10,15].includes(i)?1:0)).every(Boolean);
 const generated=(t:any,name:string)=>{const gen=gx.texGens[t.texCoordId],srt=material.texSrts[t.texCoordId],sampler=material.samplers[t.texMap];return sampler?.name===name&&sampler.wrapS===0&&sampler.wrapT===0&&sampler.minFilter===1&&sampler.magFilter===1&&sampler.lodBias===0&&gen?.source===1&&gen.type===0&&gen.matrix===30+t.texCoordId*3&&gen.normalize&&gen.postMatrix===64+t.texCoordId*3&&srt?.mapMode===1&&[-1,0].includes(srt.refCamera)&&id(srt.srtMtx)&&id(srt.effectMtx);};
 if(!generated(a,'lm_0')||!generated(c,'lm_1')||gx.texGens[b.texCoordId]?.source!==4||!material.samplers[b.texMap]||material.samplers[b.texMap].name.startsWith('lm_'))return null;
 const k=material.colorConstants?.[3]?.a;if(original&&(!Number.isFinite(k)||k<0||k>1))return null;
 const retail=retailLighting(material,false);if(retail.limitation||((retail.word>>2)&3)!==2)return null;
 return {surface:{map:b.texMap,coord:b.texCoordId,unit:0},generated0:{map:a.texMap,coord:a.texCoordId,unit:1,light:0},generated:{map:c.texMap,coord:c.texCoordId,unit:2,light:1},retail,
 program:[[4|(0<<4)|(0<<8),14,2<<4,8,0,0,0,0],[3|(15<<4),3,0,1,unitAlpha?0:1,0,0,0],[5|(15<<4)|(15<<8),unitAlpha?15:14,2<<4,8,0,unitAlpha?0:(Math.trunc(k*255)<<24)>>>0,0,0]]};
}

