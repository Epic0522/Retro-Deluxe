import fs from 'node:fs';import os from 'node:os';import path from 'node:path';import {pathToFileURL} from 'node:url';import esbuild from 'esbuild';
const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'rd-register-endpoint-'));
try{
 const out=path.join(tmp,'compiler.mjs');await esbuild.build({entryPoints:['tools/rd_constant_tev.ts'],bundle:true,platform:'node',format:'esm',outfile:out});
 const {compileBinaryEndpointTev:compile}=await import(pathToFileURL(out));
 const rows=JSON.parse(fs.readFileSync('build/dx-feedback-11/tev-phase12-compiled.json'));
 const groups=JSON.parse(fs.readFileSync('build/dx-feedback-11/audit-phase9-final/material-groups.json'));const found=[];
 for(const r of rows.filter(r=>r.result.reason==='multiple RGB constants')){
  const e=groups[r.group].example,doc=JSON.parse(fs.readFileSync(r.source));
  const shape=doc.models.flatMap(m=>m.shapes).find(s=>s.name===e.shape&&s.material===e.material);if(!shape)throw Error('missing exact source shape');
  const mat=shape.sourceMaterial,stages=mat.gxMaterial.tevStages,s=stages[0];
  if([s.colorInA,s.colorInB,s.colorInC,s.colorInD].join(',')!=='4,2,8,15'||[s.colorOp,s.colorBias,s.colorScale,s.colorRegId,s.alphaRegId].join(',')!=='0,0,0,0,0'||!stages.every(s=>s.colorClamp&&s.alphaClamp))continue;
  found.push({...r,shape:e.shape,sourceMaterial:mat,strict:compile(mat),result:compile(mat,true)});
 }
 if(found.length!==30)throw Error('source candidate count '+found.length);
 const m=found.find(r=>r.result.program)?.sourceMaterial;if(!m)throw Error('no candidate compiled');
 for(const changes of [
  x=>{x.animatedTevInputs=['R2'];},x=>{x.animatedTevInputs=['R1'];},x=>{x.animatedTevInputs=['K0'];},
  x=>{x.colorRegisters[2].r=1.01;},x=>{x.colorRegisters[1].b=-.01;},
  x=>{x.gxMaterial.tevStages[0].alphaClamp=false;},x=>{x.gxMaterial.tevStages[0].colorClamp=false;},
  x=>{x.gxMaterial.tevStages.push({...structuredClone(x.gxMaterial.tevStages[0]),colorScale:2});},
  x=>{while(x.gxMaterial.tevStages.length<3)x.gxMaterial.tevStages.push(structuredClone(x.gxMaterial.tevStages[0]));},
 ]){const bad=structuredClone(m);changes(bad);if(compile(bad,true).program)throw Error('accepted unsafe approximate input');}
 fs.writeFileSync(process.argv[2],JSON.stringify(found));
}finally{fs.rmSync(tmp,{recursive:true,force:true});}
