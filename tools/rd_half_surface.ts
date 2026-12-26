// A narrowly matched, byte-quantized split of the two-stage surface chain.
// Caller must prove whether any relevant material animation exists.
export function compileHalfSurface(material:any, options?:{allowApproximation?:boolean,hasAnimation?:boolean,hasMultipleSrtAnimations?:boolean}){
 const reject=(reason:string)=>({reason});
 if(!options?.allowApproximation)return reject('half-surface approximation requires opt-in');
 if(options.hasAnimation!==false||options.hasMultipleSrtAnimations!==false)return reject('animation context not proven static');
 if(material.animatedTevInputs?.length)return reject('animated TEV inputs');
 const gx=material.gxMaterial, stages=gx?.tevStages;
 if(!Array.isArray(stages)||stages.length!==2||!Array.isArray(gx.indTexStages)||gx.indTexStages.length)return reject('not direct two-stage surface');
 const [a,b]=stages;
 const inputs=(s:any,k:string)=>'ABCD'.split('').map(c=>s[k+'In'+c]).join(',');
 if(inputs(a,'color')!=='2,10,10,8'||inputs(a,'alpha')!=='7,4,5,7'||inputs(b,'color')!=='15,8,0,15'||inputs(b,'alpha')!=='0,7,7,7')return reject('surface equation mismatch');
 if(!stages.every((s:any)=>s.colorOp===0&&s.colorBias===0&&s.colorClamp&&s.colorRegId===0&&s.alphaOp===0&&s.alphaBias===0&&s.alphaScale===0&&s.alphaClamp&&s.alphaRegId===0&&s.channelId===0&&
  !s.indTexMatrix&&!s.indTexWrapS&&!s.indTexWrapT&&!s.indTexAddPrev&&!s.indTexAlphaSel&&!s.indTexUseOrigLOD&&[s.texSwapTable,s.rasSwapTable].every((v:any)=>Array.isArray(v)&&v.join(',')==='0,1,2,3'))||a.colorScale!==3||b.colorScale!==1)return reject('unsafe stage state');
 if(a.texMap!==1||a.texCoordId!==1||b.texMap!==0||b.texCoordId!==0||!material.samplers?.[0]||!material.samplers?.[1])return reject('texture or coordinate mapping');
 const id=(m:any)=>m&&Array.from({length:16},(_,i)=>Number(m[i])).every((x,i)=>Number.isFinite(x)&&x===(i%5===0?1:0));
 for(let i=0;i<2;i++){
  const g=gx.texGens?.[i],s=material.texSrts?.[i];
  if(!g||g.type!==1||![4,5].includes(g.source)||g.matrix!==60||g.postMatrix!==64+3*i||g.normalize||!s||s.mapMode!==0||s.refCamera!==-1||!id(s.effectMtx)||!s.srtMtx||Array.from({length:16},(_,k)=>Number(s.srtMtx[k])).some(x=>!Number.isFinite(x)))return reject('unsupported coordinate transform');
 }
 const c=material.colorRegisters?.[1];
 if(!c||!['r','g','b'].every(k=>Number.isFinite(c[k])&&c[k]>=0&&c[k]<=1))return reject('invalid register colour');
 const packed=([c.r,c.g,c.b,1] as number[]).reduce((v,x,i)=>v|(Math.round(x*255)<<(i*8)),0)>>>0;
 // Unit0 is first-stage shadow; unit1 is final albedo. Alpha is shadow.a * raster.a throughout.
 // Four stages: lerp(C0,ras,ras), half previous, + shadow*half, then albedo*previous*2.
 // No TEV buffer is used. The RGB intermediate remains within [0,1].
 return {program:[
  [0|(14<<4)|(0<<8),3|(0<<4),0,4,1,packed,0,0],
  [15|(14<<4),15,0,1,0,0xff808080,0,0],
  [3|(14<<4)|(15<<8),15,0,8,0,0xff808080,0,0],
  [4|(15<<4),15,0,1,0,0,1,0]
 ],bindings:[{map:1,coord:1},{map:0,coord:0}],bufferRgb:0,bufferAlpha:0,halfSurfaceApproximation:true};
}
