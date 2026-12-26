import assert from 'node:assert/strict';import crypto from 'node:crypto';import fs from 'node:fs';import os from 'node:os';import path from 'node:path';import {execFileSync} from 'node:child_process';import {pathToFileURL} from 'node:url';
const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'rd-clr-identity-'));
try{
 execFileSync('node',['tools/bundle_cooker.mjs','tools/rd_animated_tev.ts'],{env:{...process.env,MKW_EXPORTER_OUTPUT:tmp}});
 const {compileAnimatedTev}=await import(pathToFileURL(path.join(tmp,'rd_animated_tev.mjs')));
 const source=fs.readFileSync('build/export_brres.mjs','utf8');
 const marker='var archive = parse(new ArrayBufferSlice(data.buffer, data.byteOffset, data.byteLength));';
 assert.equal(source.split(marker).length,2);
 const parser=path.join(tmp,'parser.mjs');fs.writeFileSync(parser,source.replace(marker,marker+'\nfs.writeFileSync(process.argv[3],JSON.stringify({clr:archive.clr0,models:archive.mdl0.map(m=>({name:m.name,materials:m.materials}))}));process.exit(0);'));
 const plan=JSON.parse(fs.readFileSync('build/dx-feedback-11/material-batch-plan.json'));const unique=new Map();
 for(const job of plan.jobs)if(['pocha','pochayogan'].includes(job.resource.toLowerCase()))unique.set(job.brres.sha256,job);
 assert.equal(unique.size,8);let hits=0,rejected=0,clips=0;let example;
 for(const [sha,job] of unique){
  assert.equal(crypto.createHash('sha256').update(fs.readFileSync(job.brres.path)).digest('hex'),sha);
  const out=path.join(tmp,sha+'.json');execFileSync('node',[parser,job.brres.path,out],{stdio:['ignore','ignore','ignore']});
  const data=JSON.parse(fs.readFileSync(out));
  for(const clip of data.clr)for(const mat of clip.matAnimations)for(const track of mat.clrAnimations)if(track)track.frames=Uint32Array.from(Object.values(track.frames));
  const model=data.models.find(m=>m.name===job.model);assert(model);
  for(const material of model.materials.filter(m=>m.name.startsWith('efPocha'))){
   const relevant=data.clr.filter(c=>c.matAnimations.some(m=>m.materialName===material.name));assert(relevant.length);clips+=relevant.length;
   const strict=compileAnimatedTev(material,data.clr);assert(!strict.program);
   const result=compileAnimatedTev(material,data.clr,true);
   if(sha.startsWith('6af30f9fe544')){assert(result.program&&result.colorTrack);assert.equal(result.colorTrack.stage,material.name==='efPocha0'?2:0);rejected++;continue;}
   assert(result.program&&result.quantizedEndpointApproximation);assert.deepEqual(result.sourceAnimatedColors,[4]);hits++;example??={material,clip:relevant[0]};
  }
 }
 assert.equal(hits,14);assert.equal(rejected,2);assert.equal(clips,18);
 const m=example.material,base=structuredClone(example.clip);
 const track=base.matAnimations.find(x=>x.materialName===m.name).clrAnimations[4];
 const same=structuredClone(base);same.matAnimations.find(x=>x.materialName===m.name).clrAnimations[4].frames=Uint32Array.from([255,255]);
 assert(compileAnimatedTev(m,[same],true).program);
 const rgb=structuredClone(base);const rgbTrack=rgb.matAnimations.find(x=>x.materialName===m.name).clrAnimations[4];rgbTrack.mask=0;rgbTrack.frames=Uint32Array.from([0]);
 assert.deepEqual(compileAnimatedTev(m,[rgb],true),compileAnimatedTev(m,[rgb]));
 const other=structuredClone(base);other.name='different';other.matAnimations.find(x=>x.materialName===m.name).clrAnimations[4].frames=Uint32Array.from([254]);
 assert(!compileAnimatedTev(m,[base,other],true).program,'nonidentity second clip');
 const unknown=structuredClone(base);unknown.loopMode=9;assert.deepEqual(compileAnimatedTev(m,[unknown],true),compileAnimatedTev(m,[unknown]));
 const malformed=structuredClone(base);malformed.matAnimations.push(structuredClone(malformed.matAnimations.find(x=>x.materialName===m.name)));
 assert.deepEqual(compileAnimatedTev(m,[malformed],true),compileAnimatedTev(m,[malformed]));
 // One constant uses a selective mask that preserves RGB and writes alpha=255.
 assert.equal(track.mask,0xffffff00);assert.equal(track.frames.length,1);assert.equal(track.frames[0],255);
 console.log('PASS 8 pinned BRRES: 14 identity material cases incl 2 clips, 2 nonidentity cases tracked; strict/default, mask, dynamic, unknown/duplicate and multiclips checks');
}finally{fs.rmSync(tmp,{recursive:true,force:true});}
