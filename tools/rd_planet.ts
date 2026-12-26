// Saturn's sampled GX chain; projected coordinates and indirect displacement
// are handled separately by the caller. Reject any unproven variant.
export function compileSaturn(material:any) {
 const gx=material.gxMaterial, s=gx?.tevStages;
 if(!s || s.length!==2 || !gx.texGens || !material.texSrts || !material.samplers) return null;
 const [a,b]=s;
 const key=(t:any)=>[t.colorInA,t.colorInB,t.colorInC,t.colorInD,t.colorOp,t.colorBias,t.colorScale,t.colorRegId,t.alphaInA,t.alphaInB,t.alphaInC,t.alphaInD,t.alphaOp,t.alphaBias,t.alphaScale,t.alphaRegId].join(',');
 if(key(a)!=='15,8,10,15,0,0,0,0,7,4,5,7,0,0,0,0' || key(b)!=='15,8,3,0,0,0,0,0,7,7,7,0,0,0,0,0') return null;
 if(!s.every((t:any)=>t.colorClamp&&t.alphaClamp&&[t.texSwapTable,t.rasSwapTable].every((x:any)=>Array.isArray(x)&&x.join(',')==='0,1,2,3'))) return null;
 if(a.channelId!==0 || gx.texGens[a.texCoordId]?.source!==4 || gx.texGens[b.texCoordId]?.source!==0 || material.texSrts[b.texCoordId]?.mapMode!==2 || !material.samplers[a.texMap] || !material.samplers[b.texMap]) return null;
 const alpha=material.colorRegisters?.[1]?.a;
 if(!Number.isFinite(alpha)||alpha<0||alpha>1) return null;
 const constant=((Math.round(alpha*255)<<24)|0xffffff)>>>0;
 return {bindings:[{map:b.texMap,coord:b.texCoordId},{map:a.texMap,coord:a.texCoordId}],bufferRgb:0,bufferAlpha:0,program:[
  [4,4,0,1,1,0,0,0],
  [3|(14<<4)|(15<<8),15,2<<4,8,0,constant,0,0]
 ]};
}

// Moon-side GX stage 1 references REG0 (authored constant) and REG1;
// the clouds texture bound there is not consumed by either equation.
export function compileMoonSide(material:any) {
 const gx=material.gxMaterial, s=gx?.tevStages;
 if(!s || s.length!==3 || !gx.texGens || !material.texSrts || !material.samplers) return null;
 const [a,b,c]=s;
 const key=(t:any)=>[t.colorInA,t.colorInB,t.colorInC,t.colorInD,t.colorOp,t.colorBias,t.colorScale,t.colorRegId,t.alphaInA,t.alphaInB,t.alphaInC,t.alphaInD,t.alphaOp,t.alphaBias,t.alphaScale,t.alphaRegId].join(',');
 if(key(a)!=='15,8,9,15,0,0,0,2,7,4,5,7,0,0,0,0' || key(b)!=='15,2,12,4,0,2,0,0,7,7,7,0,0,0,0,0' || key(c)!=='15,8,0,15,0,0,1,0,7,7,7,0,0,0,0,0') return null;
 if(!s.every((t:any)=>t.colorClamp&&t.alphaClamp&&[t.texSwapTable,t.rasSwapTable].every((x:any)=>Array.isArray(x)&&x.join(',')==='0,1,2,3'))) return null;
 if(a.channelId!==0 || gx.texGens[a.texCoordId]?.source!==0 || material.texSrts[a.texCoordId]?.mapMode!==2 || gx.texGens[c.texCoordId]?.source!==4 || !material.samplers[a.texMap] || !material.samplers[c.texMap]) return null;
 const reg=material.colorRegisters?.[1];
 if(!reg || ![reg.r,reg.g,reg.b].every((x:number)=>x===1)) return null;
 return {bindings:[{map:a.texMap,coord:a.texCoordId},{map:c.texMap,coord:c.texCoordId}],bufferRgb:0,bufferAlpha:0,program:[
  [3|(3<<4),3|(0<<4),2<<4,1,1,0,0,0],
  [15|(14<<4),15,0,3,0,0xffffffff,0,0],
  [4|(15<<4),15,0,1,0,0,1,0]
 ]};
}
