import fs from 'node:fs';import os from 'node:os';import path from 'node:path';import {pathToFileURL} from 'node:url';import esbuild from 'esbuild';
const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'rd-constant-'));
try{
 const out=path.join(tmp,'compiler.mjs');await esbuild.build({entryPoints:['tools/rd_constant_tev.ts'],bundle:true,platform:'node',format:'esm',outfile:out});
 const {compileBinaryEndpointTev}=await import(pathToFileURL(out).href);
 const rows=JSON.parse(fs.readFileSync('build/dx-feedback-11/tev-phase8-compiled.json'));
 const groups=JSON.parse(fs.readFileSync('build/dx-feedback-11/audit-phase7/material-groups.json'));const result=[];
 for(const r of rows.filter(r=>r.result.reason==='multiple RGB constants')){
  const e=groups[r.group].example, data=JSON.parse(fs.readFileSync(r.source));
  const mat=data.models.flatMap(m=>m.shapes).find(s=>s.name===e.shape&&s.material===e.material).sourceMaterial;
  result.push({...r,sourceMaterial:mat,result:compileBinaryEndpointTev(mat)});
 }
 const hit=result.find(r=>r.material==='bobleKasa');if(!hit?.result.program)throw Error('expected source not compiled: '+JSON.stringify(hit?.result));
 const unsafe=JSON.parse(JSON.stringify(hit.sourceMaterial));unsafe.colorRegisters[2].g=0.5;
 if(compileBinaryEndpointTev(unsafe).program)throw Error('non-binary endpoint accepted');
 fs.writeFileSync(process.argv[2],JSON.stringify(result));console.log('candidates',result.length,'compiled',result.filter(r=>r.result.program).length);
}finally{fs.rmSync(tmp,{recursive:true,force:true});}
