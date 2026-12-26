import fs from 'node:fs';import os from 'node:os';import path from 'node:path';import {pathToFileURL} from 'node:url';import esbuild from 'esbuild';
const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'rd-normal-'));
try{
 const out=path.join(tmp,'c.mjs');await esbuild.build({entryPoints:['tools/gx_tev.ts'],bundle:true,platform:'node',format:'esm',outfile:out});const {compileTev}=await import(pathToFileURL(out).href);
 const now=JSON.parse(fs.readFileSync('build/dx-feedback-11/tev-phase9-normal-compiled.json'));
 const old=new Map(JSON.parse(fs.readFileSync('build/dx-feedback-11/tev-phase8-final-compiled.json')).map(r=>[r.group,r]));
 const rows=now.filter(r=>r.result.program && r.result.environmentIndex!==undefined && !old.get(r.group).result.program);
 if(!rows.length)throw Error('no normal candidates');
 for(const r of rows){
  const mat=r.sourceMaterial, i=r.result.environmentIndex,b=r.result.bindings[i];
  if(mat.gxMaterial.texGens[b.coord].source!==1)throw Error('normal binding lost');
  const bad=JSON.parse(JSON.stringify(mat));bad.gxMaterial.texGens[b.coord].normalize=false;
  if(compileTev(bad).program)throw Error('non-normalized path was accepted');
  const effect=JSON.parse(JSON.stringify(mat));effect.texSrts[b.coord].effectMtx[0]=0.75;
  if(compileTev(effect).program)throw Error('nonidentity effect accepted');
 }
 const sample=rows.find(r=>r.material==='HeyhoBall');
 const dual=JSON.parse(JSON.stringify(sample.sourceMaterial)), gx=dual.gxMaterial;
 dual.samplers.push(JSON.parse(JSON.stringify(dual.samplers[0])));
 dual.texSrts[1]=JSON.parse(JSON.stringify(dual.texSrts[0]));
 gx.texGens.push({...gx.texGens[0],matrix:33,postMatrix:67});
 const second=JSON.parse(JSON.stringify(gx.tevStages[0]));second.texMap=1;second.texCoordId=1;gx.tevStages.push(second);
 if(compileTev(dual).reason!=='multiple normal coordinates')throw Error('two normals: '+JSON.stringify(compileTev(dual)));
 gx.texGens[0].source=4;dual.texSrts[0].mapMode=0;
 const secondary=compileTev(dual);if(!secondary.program||secondary.environmentIndex!==1)throw Error('secondary env missing: '+JSON.stringify(secondary));
 rows.push({group:'12345678',material:'synthetic secondary normal',sourceMaterial:dual,result:secondary});
 fs.writeFileSync(process.argv[2],JSON.stringify(rows));console.log('normal binding candidates',rows.length-1,'plus synthetic secondary');
}finally{fs.rmSync(tmp,{recursive:true,force:true});}
