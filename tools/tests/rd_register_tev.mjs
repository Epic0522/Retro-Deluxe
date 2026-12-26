import fs from 'node:fs';import os from 'node:os';import path from 'node:path';import {pathToFileURL} from 'node:url';import esbuild from 'esbuild';
const dir=fs.mkdtempSync(path.join(os.tmpdir(),'rd-reg-'));
try{
 const out=path.join(dir,'m.mjs');await esbuild.build({entryPoints:['tools/rd_register_tev.ts'],bundle:true,platform:'node',format:'esm',outfile:out});
 const {compileRegisterTev}=await import(pathToFileURL(out).href);
 const rows=JSON.parse(fs.readFileSync('build/dx-feedback-11/tev-phase7-final-compiled.json'));
 const groups=JSON.parse(fs.readFileSync('build/dx-feedback-11/audit-phase7/material-groups.json'));const result=[];
 for(const r of rows.filter(r=>r.result.reason==='TEV operation or register')){
  const e=groups[r.group].example;const data=JSON.parse(fs.readFileSync(r.source));
  const shape=data.models.flatMap(m=>m.shapes).find(s=>s.name===e.shape&&s.material===e.material);
  const sourceMaterial=shape.sourceMaterial;result.push({...r,sourceMaterial,result:compileRegisterTev(sourceMaterial)});
 }
 const mouse=result.find(r=>r.material==='mat_mouse');
 const material=JSON.parse(JSON.stringify(mouse.sourceMaterial));
 const first=material.gxMaterial.tevStages[0];first.colorRegId=3;first.alphaRegId=0;
 const second=JSON.parse(JSON.stringify(first));second.colorRegId=0;second.alphaRegId=0;
 second.colorInA=15;second.colorInB=6;second.colorInC=8;second.colorInD=15;
 second.alphaInA=7;second.alphaInB=0;second.alphaInC=4;second.alphaInD=7;
 material.gxMaterial.tevStages.push(second);
 const compiled=compileRegisterTev(material);if(!compiled.program)throw Error('split channel mapping: '+JSON.stringify(compiled));
 result.push({group:'12345678',material:'synthetic split channels',sourceMaterial:material,result:compiled});
 const invalid=JSON.parse(JSON.stringify(material));invalid.gxMaterial.tevStages[1].colorInB=0;
 if(compileRegisterTev(invalid).program)throw Error('stale PREV incorrectly reused');
 fs.writeFileSync(process.argv[2],JSON.stringify(result));
 console.log('register candidates',result.length,'compiled',result.filter(r=>r.result.program).length);
}finally{fs.rmSync(dir,{recursive:true,force:true});}
