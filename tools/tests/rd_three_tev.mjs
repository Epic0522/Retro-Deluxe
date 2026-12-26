import fs from 'node:fs';import os from 'node:os';import path from 'node:path';import {pathToFileURL} from 'node:url';import esbuild from 'esbuild';
const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'rd-three-'));
try{
 const out=path.join(tmp,'c.mjs');await esbuild.build({entryPoints:['tools/gx_tev.ts'],bundle:true,platform:'node',format:'esm',outfile:out});const {compileTev}=await import(pathToFileURL(out).href);
 const rows=JSON.parse(fs.readFileSync('build/dx-feedback-11/tev-phase10-three-compiled.json'));const row=rows.find(r=>r.group==='b205d9252f7768f608c6c07e2a1e3744f860849e3d11f74c64739b74a7c3a3b2');
 if(!row||row.result.thirdCoordSource!==0||row.result.bindings[2].coord!==row.result.bindings[0].coord)throw Error('missing real shared coordinate');
 const m=JSON.parse(JSON.stringify(row.sourceMaterial));m.gxMaterial.tevStages[2].texCoordId=1;
 const second=compileTev(m);if(!second.program||second.thirdCoordSource!==1)throw Error('UV1 sharing lost: '+JSON.stringify(second));
 m.gxMaterial.texGens[2]=JSON.parse(JSON.stringify(m.gxMaterial.texGens[1]));m.texSrts[2]=JSON.parse(JSON.stringify(m.texSrts[1]));m.gxMaterial.tevStages[2].texCoordId=2;
 if(compileTev(m).reason!=='independent third coordinate')throw Error('independent UV was accepted');
 console.log('PASS real UV0 sharing, synthetic UV1 sharing and independent third UV refusal');
}finally{fs.rmSync(tmp,{recursive:true,force:true});}
