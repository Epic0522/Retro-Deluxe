import assert from 'node:assert/strict';import crypto from 'node:crypto';import fs from 'node:fs';import os from 'node:os';import path from 'node:path';import {execFileSync} from 'node:child_process';import {pathToFileURL} from 'node:url';
const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'rd-clr-alpha-'));
try{
 execFileSync('node',['tools/bundle_cooker.mjs','tools/rd_animated_tev.ts'],{env:{...process.env,MKW_EXPORTER_OUTPUT:tmp}});
 const {compileAnimatedTev}=await import(pathToFileURL(path.join(tmp,'rd_animated_tev.mjs')));
 const source=fs.readFileSync('build/export_brres.mjs','utf8');const marker='var archive = parse(new ArrayBufferSlice(data.buffer, data.byteOffset, data.byteLength));';assert.equal(source.split(marker).length,2);
 const parser=path.join(tmp,'parser.mjs');fs.writeFileSync(parser,source.replace(marker,marker+'\nfs.writeFileSync(process.argv[3],JSON.stringify({clr:archive.clr0,models:archive.mdl0.map(m=>({name:m.name,materials:m.materials}))}));process.exit(0);'));
 const plan=JSON.parse(fs.readFileSync('build/dx-feedback-11/material-batch-plan.json'));const job=plan.jobs.find(j=>j.brres.sha256.startsWith('6af30f9fe544'));assert(job);
 assert.equal(crypto.createHash('sha256').update(fs.readFileSync(job.brres.path)).digest('hex'),job.brres.sha256);
 const out=path.join(tmp,'source.json');execFileSync('node',[parser,job.brres.path,out],{stdio:['ignore','ignore','ignore']});const doc=JSON.parse(fs.readFileSync(out));
 for(const clip of doc.clr)for(const mat of clip.matAnimations)for(const tr of mat.clrAnimations)if(tr)tr.frames=Uint32Array.from(Object.values(tr.frames));
 const model=doc.models.find(m=>m.name===job.model);assert(model);const rows=[];
 for(const material of model.materials.filter(m=>['efPocha0','efPocha1'].includes(m.name))){
  assert.equal(material.colorRegisters[1].a,90/255);assert(!compileAnimatedTev(material,doc.clr).program);
  const original=compileAnimatedTev(material,doc.clr,true);assert(original.program&&original.quantizedEndpointApproximation);
  assert.equal(original.colorTrack.stage,material.name==='efPocha0'?2:0);assert.equal(original.colorTrack.samples.length,51);assert.deepEqual(original.sourceAnimatedColors,[4]);
  for(const value of [90/255,0,1/255,254/255,1]){
   const m=structuredClone(material);m.colorRegisters[1].a=value;const compiled=compileAnimatedTev(m,doc.clr,true);assert(compiled.program);
   if(value!==1){assert(compiled.colorTrack);assert.equal(compiled.colorTrack.stage,material.name==='efPocha0'?2:0);assert.equal(compiled.colorTrack.samples.length,51);}
   rows.push({material:m,compiled});
  }
  const changing=structuredClone(doc.clr);const changingTrack=changing[0].matAnimations.find(x=>x.materialName===material.name).clrAnimations[4];changingTrack.frames=Uint32Array.from({length:51},(_,i)=>i===0?0:i===1?1:255);
  const varying=compileAnimatedTev(material,changing,true);assert(varying.program&&varying.colorTrack,'0/1 alpha track must not fold');assert.equal(varying.colorTrack.samples.length,51);
  rows.push({material,compiled:varying,dynamic:true});
  const other=structuredClone(doc.clr[0]);other.name='other';assert(!compileAnimatedTev(material,[...doc.clr,other],true).program);
  const rgb=structuredClone(doc.clr);const t=rgb[0].matAnimations.find(x=>x.materialName===material.name).clrAnimations[4];t.mask=0x00ffff00;t.frames=Uint32Array.of(255);
  assert(!compileAnimatedTev(material,rgb,true).program,'RGB animation must not use approximation');
  const whole=structuredClone(material);whole.animatedTevInputs=['R1'];assert(!compileAnimatedTev(whole,[],true).program,'whole register must remain conservative');
 }
 assert.equal(rows.length,12);fs.writeFileSync(process.argv[2],JSON.stringify(rows));
 console.log('PASS raw BRRES C0 alpha, strict, RGB and multiple-clip rejection, instance track stage and boundaries');
}finally{fs.rmSync(tmp,{recursive:true,force:true});}
