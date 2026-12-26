// Only equivalent, unanimated mesh coordinate generators may share UV0/UV1.
// Caller supplies complete parsed CLR0/PAT0/SRT0 collections; absence is unknown.
import {compileTev} from './gx_tev.js';
export function compileSharedThirdUv(material:any, context?:{clr0:any[],pat0:any[],srt0:any[]}){
 const fail=(reason:string)=>({reason});
 if(!context||!['clr0','pat0','srt0'].every(k=>Array.isArray((context as any)[k])))return fail('animation context unavailable');
 for(const clips of [context.clr0,context.pat0,context.srt0])for(const clip of clips){
  if(!Array.isArray(clip?.matAnimations))return fail('malformed animation context');
  if(clip.matAnimations.some((m:any)=>m?.materialName===material.name))return fail('material animation present');
 }
 if(material.animatedTevInputs?.length)return fail('animated TEV input');
 const gx=material.gxMaterial,stages=gx?.tevStages;
 if(!Array.isArray(stages)||!Array.isArray(gx.indTexStages)||gx.indTexStages.length)return fail('indirect metadata');
 if(stages.some((s:any)=>s.indTexMatrix||s.indTexWrapS||s.indTexWrapT||s.indTexAddPrev||s.indTexAlphaSel||s.indTexUseOrigLOD))return fail('indirect state');
 const bindings:{map:number,coord:number}[]=[];
 for(const s of stages){
  const uses='ABCD'.split('').some(c=>[8,9].includes(s['colorIn'+c])||s['alphaIn'+c]===4);
  if(!uses)continue;
  const sampler=material.samplers?.[s.texMap],gen=gx.texGens?.[s.texCoordId];
  const srt=material.texSrts?.[s.texCoordId];
  const identity=(m:any)=>m&&Array.from({length:16},(_,i)=>m[i]).every((v,i)=>v===(i%5===0?1:0));
  if(!sampler||typeof sampler.name!=='string'||!gen||/^lm_[01]$/.test(sampler.name)||gen.type!==1||!Number.isInteger(gen.source)||gen.source<4||gen.source>11||gen.matrix!==60||gen.normalize||gen.postMatrix!==64+3*s.texCoordId||
     !srt||srt.mapMode!==0||srt.refCamera!==-1||srt.refLight!==-1||!identity(srt.effectMtx)||!srt.srtMtx||!Array.from({length:16},(_,i)=>srt.srtMtx[i]).every(Number.isFinite))return fail('non-mesh coordinate or generated light');
  if(!bindings.some(x=>x.map===s.texMap&&x.coord===s.texCoordId))bindings.push({map:s.texMap,coord:s.texCoordId});
 }
 if(bindings.length!==3)return fail('requires exactly three bindings');
 const same=(a:any,b:any):boolean=>{
  if(a===b)return true;
  if(!a||!b||typeof a!=='object'||typeof b!=='object')return false;
  const ak=Object.keys(a).sort(),bk=Object.keys(b).sort();return ak.length===bk.length&&ak.every((k,i)=>k===bk[i]&&same(a[k],b[k]));
 };
 const third=bindings[2].coord,gen=gx.texGens[third],thirdSrt=material.texSrts?.[third];
 const match=bindings.slice(0,2).findIndex(b=>{
  const g=gx.texGens[b.coord],srt=material.texSrts?.[b.coord];
  return g.source===gen.source&&g.type===gen.type&&g.matrix===gen.matrix&&g.normalize===gen.normalize&&!!thirdSrt&&same(thirdSrt,srt);
 });
 if(match<0)return fail('third UV differs from both existing transforms');
 const copy=JSON.parse(JSON.stringify(material));
 for(const stage of copy.gxMaterial.tevStages)if(stage.texMap===bindings[2].map&&stage.texCoordId===third)stage.texCoordId=bindings[match].coord;
 const compiled=compileTev(copy);
 if(!compiled.program)return fail('compiled chain: '+compiled.reason);
 if(compiled.thirdCoordSource!==match||compiled.bindings?.length!==3||compiled.bindings[2].map!==bindings[2].map)return fail('compiled binding mismatch');
 return {...compiled,bindings,thirdCoordSource:match,sharedThirdUv:{source:match?'uv1':'uv0',originalCoord:third,sharedCoord:bindings[match].coord,coordinateEquivalent:true,arithmeticStatus:'unverified'}};
}
