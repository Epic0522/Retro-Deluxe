import fs from 'node:fs';import os from 'node:os';import path from 'node:path';import {pathToFileURL} from 'node:url';import esbuild from 'esbuild';
const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'rd-half-surface-'));
try{
 const bundle=path.join(tmp,'compiler.mjs');await esbuild.build({entryPoints:['tools/rd_half_surface.ts'],bundle:true,platform:'node',format:'esm',outfile:bundle});
 const {compileHalfSurface:compile}=await import(pathToFileURL(bundle));
 const doc=JSON.parse(fs.readFileSync('build/rd-courses/rd_dx_106_0/course/model.json'));const shapes=doc.models.flatMap(m=>m.shapes);
 const names=['mr_cliff','mr_roadA','mr_coral01','mr_grass'];const rows=[];const staticOpts={allowApproximation:true,hasAnimation:false,hasMultipleSrtAnimations:false};
 for(const name of names){
  const shape=shapes.find(s=>s.material===name);if(!shape)throw Error('missing '+name);
  const result=compile(shape.sourceMaterial,staticOpts);if(result.program?.length!==4)throw Error(name+': '+JSON.stringify(result));
  const actual=compile(shape.sourceMaterial,{...staticOpts,hasAnimation:!!shape.animationFrames||!!shape.uvSamples});
  if(name==='mr_coral01'&&actual.program)throw Error('animated coral accepted');
  if(name!=='mr_coral01'&&!actual.program)throw Error('static source rejected: '+name);
  rows.push({material:name,shape:shape.name,sourceMaterial:shape.sourceMaterial,result,actualStaticEligibility:!!actual.program,animationFrames:shape.animationFrames||0,uvSamples:!!shape.uvSamples});
 }
 const m=rows[0].sourceMaterial;
 if(compile(m).program||compile(m,{allowApproximation:true}).program)throw Error('unsafe default accepted');
 for(const mutate of [
  x=>{x.gxMaterial.tevStages[0].texSwapTable=[1,0,2,3]},x=>{x.gxMaterial.tevStages[1].rasSwapTable=[1,0,2,3]},
  x=>{x.gxMaterial.tevStages[0].indTexMatrix=1},x=>{x.gxMaterial.indTexStages=[{}]},
  x=>{x.gxMaterial.tevStages[0].colorClamp=false},x=>{x.gxMaterial.tevStages[1].alphaClamp=false},
  x=>{x.gxMaterial.texGens[1].source=1},x=>{x.gxMaterial.tevStages[1].texCoordId=1},
  x=>{x.gxMaterial.tevStages[0].colorScale=0},x=>{x.animatedTevInputs=['R1']},
 ]){const bad=structuredClone(m);mutate(bad);if(compile(bad,staticOpts).program)throw Error('unsafe mutation accepted');}
 for(const bad of [{...staticOpts,hasAnimation:true},{...staticOpts,hasMultipleSrtAnimations:true}])if(compile(m,bad).program)throw Error('animated context accepted');
 fs.writeFileSync(process.argv[2],JSON.stringify(rows));
}finally{fs.rmSync(tmp,{recursive:true,force:true})}
