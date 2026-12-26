import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {pathToFileURL} from 'node:url';
import esbuild from 'esbuild';
const dir=fs.mkdtempSync(path.join(os.tmpdir(),'rd-raster-'));
try {
 const entry=path.join(dir,'entry.ts'), out=path.join(dir,'bundle.mjs');
 fs.writeFileSync(entry,`export {compileTev} from ${JSON.stringify(path.resolve('tools/gx_tev.ts'))};`);
 await esbuild.build({entryPoints:[entry],bundle:true,platform:'node',format:'esm',outfile:out});
 const {compileTev}=await import(pathToFileURL(out).href);
 const rows=JSON.parse(fs.readFileSync('build/dx-feedback-11/tev-phase6-compiled.json'));
 const groups=JSON.parse(fs.readFileSync('build/dx-feedback-11/audit-all/material-groups.json'));let cache=new Map(), records=[];
 for(const row of rows.filter(r=>r.result.reason==='raster channel')){
  const example=groups[row.group].example, file=example.source+'/model.json';
  if(!cache.has(file))cache.set(file,JSON.parse(fs.readFileSync(file)));
  const shape=cache.get(file).models.flatMap(m=>m.shapes).find(s=>s.name===example.shape&&s.material===example.material);
  const mat=shape.sourceMaterial, before=JSON.stringify(mat), result=compileTev(mat);
  if(JSON.stringify(mat)!==before)throw Error('mutated source');
  if(result?.program){
   const otherChannel=structuredClone(mat);
   for(const stage of otherChannel.gxMaterial.tevStages)if(stage.channelId===7)stage.channelId=1;
   if(compileTev(otherChannel).program)throw Error('COLOR1 compiled as COLOR0');
   records.push({...row,sourceMaterial:mat,result});
  }
 }
 fs.writeFileSync(process.argv[2],JSON.stringify(records));
 console.log('compiled safely:',records.length);
} finally {fs.rmSync(dir,{recursive:true,force:true});}
