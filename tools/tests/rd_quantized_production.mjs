import assert from 'node:assert/strict';
import fs from 'node:fs';import os from 'node:os';import path from 'node:path';
import {execFileSync} from 'node:child_process';import {pathToFileURL} from 'node:url';
const temp=fs.mkdtempSync(path.join(os.tmpdir(),'rd-production-'));
try{
 for(const entry of ['rd_animated_tev','rd_register_tev','rd_soft_road','export_brres'])
  execFileSync('node',['tools/bundle_cooker.mjs',`tools/${entry}.ts`],{env:{...process.env,MKW_EXPORTER_OUTPUT:temp}});
 const {compileAnimatedTev}=await import(pathToFileURL(path.join(temp,'rd_animated_tev.mjs')));
 const {compileMaterialTev}=await import(pathToFileURL(path.join(temp,'rd_register_tev.mjs')));
 const {compileSoftRoad}=await import(pathToFileURL(path.join(temp,'rd_soft_road.mjs')));
 const groups=JSON.parse(fs.readFileSync('build/dx-feedback-11/audit-phase9-final/material-groups.json'));
 const rows=JSON.parse(fs.readFileSync('build/dx-feedback-11/tev-phase12-compiled.json'));let hits=0;
 for(const row of rows.filter(r=>r.result.reason==='multiple RGB constants')){
  const e=groups[row.group].example, doc=JSON.parse(fs.readFileSync(row.source));
  const shape=doc.models.flatMap(m=>m.shapes).find(s=>s.name===e.shape&&s.material===e.material);assert(shape);
  const mat=shape.sourceMaterial,s=mat.gxMaterial.tevStages[0];
  if([s.colorInA,s.colorInB,s.colorInC,s.colorInD].join(',')!=='14,2,8,15')continue;
  assert(!compileMaterialTev(mat).program);assert(!compileAnimatedTev(mat,[]).program);
  const direct=compileMaterialTev(mat,true),result=compileAnimatedTev(mat,[],true);
  assert(direct.program&&direct.quantizedEndpointApproximation&&direct.constantRemapped);
  assert.deepEqual(result,direct);
  const unrelated={matAnimations:[{materialName:mat.name+' unrelated',clrAnimations:[]}],duration:1,loopMode:1};
  assert(compileAnimatedTev(mat,[unrelated],true).quantizedEndpointApproximation);
  const relevant={matAnimations:[{materialName:mat.name,clrAnimations:[]}],duration:1,loopMode:1};
  assert(!compileAnimatedTev(mat,[relevant],true).program,'relevant CLR must stay strict');
  ++hits;
 }
 assert.equal(hits,25);
 for(const key of ['rd_dx_103_1','rd_dx_103_2']){
  const doc=JSON.parse(fs.readFileSync(`build/object-exports/${key}/aurora/aurora/model.json`));
  const m=doc.models.flatMap(x=>x.shapes).find(x=>x.material==='aurora').sourceMaterial;
  assert(compileSoftRoad(m,true)?.reflectionRemoved);
 }
 // Verify the exporter gate is wired to the road policy and explicit metadata.
 // Actual exporter output and rendered scenes are separate integration checks.
 const source=fs.readFileSync('tools/export_brres.ts','utf8');
 assert(source.includes('removedRoadReflection=true;'));
 assert(source.includes('if(!removedRoadReflection&&compiled.program'));
 assert(source.includes('compileAnimatedTev(material,archive.clr0,true)'));
 assert(source.includes('quantized constant/register endpoint approximation; original precision pending'));
 assert(source.includes('quantizedEndpointApproximation:true'));
 console.log('PASS 25 strict/opt-in source groups, unrelated/relevant CLR gate, two road-policy source materials, exporter gate wiring, temporary bundles');
}finally{fs.rmSync(temp,{recursive:true,force:true});}
