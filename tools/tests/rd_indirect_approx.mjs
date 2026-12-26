import fs from 'node:fs';import os from 'node:os';import path from 'node:path';import {pathToFileURL} from 'node:url';import esbuild from 'esbuild';
const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'rd-ind-'));
try{
 const out=path.join(tmp,'mod.mjs');await esbuild.build({stdin:{contents:"export {compileIndirectApprox} from './tools/rd_indirect_approx.ts'; export {compileMaterialTev} from './tools/rd_register_tev.ts';",resolveDir:process.cwd()},bundle:true,platform:'node',format:'esm',outfile:out});
 const {compileIndirectApprox,compileMaterialTev}=await import(pathToFileURL(out).href);
 const rows=JSON.parse(fs.readFileSync('build/dx-feedback-11/tev-phase10-three-compiled.json'));
 const groups=JSON.parse(fs.readFileSync('build/dx-feedback-11/audit-phase9-final/material-groups.json'));const result=[];
 for(const r of rows.filter(r=>r.result.reason==='indirect texture matrix')){
  const e=groups[r.group].example,data=JSON.parse(fs.readFileSync(r.source));const m=data.models.flatMap(x=>x.shapes).find(x=>x.name===e.shape&&x.material===e.material).sourceMaterial;
  const before=JSON.stringify(m), compiled=compileIndirectApprox(m,compileMaterialTev);if(before!==JSON.stringify(m))throw Error('input mutated');
  result.push({...r,sourceMaterial:m,result:compiled});
 }
 const hit=result.find(r=>r.result.program);if(!hit)throw Error('no successful material');
 for(const [key,value] of [['indTexWrapS',1],['indTexWrapT',1],['indTexAddPrev',true],['indTexAlphaSel',1],['indTexUseOrigLOD',true],['channelId',5]]){
  const m=JSON.parse(JSON.stringify(hit.sourceMaterial));m.gxMaterial.tevStages[0][key]=value;
  if(compileIndirectApprox(m,compileMaterialTev).program)throw Error('unsafe accepted: '+key);
 }
 fs.writeFileSync(process.argv[2],JSON.stringify(result));console.log('indirect candidates',result.length,'compiled',result.filter(r=>r.result.program).length);
}finally{fs.rmSync(tmp,{recursive:true,force:true});}
