import fs from 'node:fs';import os from 'node:os';import path from 'node:path';import {pathToFileURL} from 'node:url';import esbuild from 'esbuild';
const dir=fs.mkdtempSync(path.join(os.tmpdir(),'rd-light-'));
try{const file=path.join(dir,'light.mjs');await esbuild.build({entryPoints:['tools/rd_light_texture.ts'],bundle:true,platform:'node',format:'esm',outfile:file});const {describeRetailLightTexture}=await import(pathToFileURL(file).href);
 const rows=JSON.parse(fs.readFileSync('build/dx-feedback-11/tev-phase8-final-compiled.json')),groups=JSON.parse(fs.readFileSync('build/dx-feedback-11/audit-phase8-final/material-groups.json'));let cache=new Map(),out=[];
 for(const r of rows.filter(x=>x.result.reason==='generated light texture')){const e=groups[r.group].example,f=e.source+'/model.json';if(!cache.has(f))cache.set(f,JSON.parse(fs.readFileSync(f)));const sh=cache.get(f).models.flatMap(m=>m.shapes).find(s=>s.name===e.shape&&s.material===e.material);const m=sh.sourceMaterial,result=describeRetailLightTexture(m);if(result){let bad=structuredClone(m);bad.gxMaterial.tevStages[1].alphaScale=1;if(describeRetailLightTexture(bad))throw Error('alpha mismatch accepted');out.push({...r,sourceMaterial:m,result});}}
 fs.writeFileSync(process.argv[2],JSON.stringify(out));console.log('strict matching groups',out.length);
}finally{fs.rmSync(dir,{recursive:true,force:true});}
