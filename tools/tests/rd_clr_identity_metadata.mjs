import assert from 'node:assert/strict';import crypto from 'node:crypto';import fs from 'node:fs';import os from 'node:os';import path from 'node:path';import {execFileSync} from 'node:child_process';import {stripTypeScriptTypes} from 'node:module';
const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'rd-clr-metadata-'));
try{
 // Reuse the existing parser as a read-only source; no bundle is built.
 const bundle=fs.readFileSync('build/export_brres.mjs','utf8');const marker='var archive = parse(new ArrayBufferSlice(data.buffer, data.byteOffset, data.byteLength));';assert.equal(bundle.split(marker).length,2);
 const parser=path.join(tmp,'parser.mjs');fs.writeFileSync(parser,bundle.replace(marker,marker+'\nfs.writeFileSync(process.argv[3],JSON.stringify({clr:archive.clr0,models:archive.mdl0.map(m=>({name:m.name,materials:m.materials}))}));process.exit(0);'));
 const plan=JSON.parse(fs.readFileSync('build/dx-feedback-11/material-batch-plan.json'));
 function load(prefix){const job=plan.jobs.find(j=>j.brres.sha256.startsWith(prefix));assert(job);assert.equal(crypto.createHash('sha256').update(fs.readFileSync(job.brres.path)).digest('hex'),job.brres.sha256);const out=path.join(tmp,prefix+'.json');execFileSync('node',[parser,job.brres.path,out],{stdio:['ignore','ignore','ignore']});return JSON.parse(fs.readFileSync(out));}
 const src=fs.readFileSync('tools/object_bank.ts','utf8');const a=src.indexOf(' const limitations=new Set<string>();');const b=src.indexOf(' }).filter(Boolean);',a);assert(a>=0&&b>a);
 const code=src.slice(a,b+' }).filter(Boolean);'.length);
 const js=stripTypeScriptTypes('function evaluate(archive,shapes,materialOf,bindCLR0Animator,controller,CLR_REGISTER){'+code+';return {clr,limitations:[...limitations]};}',{mode:'strip'});
 const evaluate=Function(js+';return evaluate;')();const CLR_REGISTER=[-1,-1,-1,-1,1,2,3,-1,-1,-1,-1];
 const bind=(_controller,clip,name,index)=>{const m=clip.matAnimations.find(m=>m.materialName===name),t=m?.clrAnimations[index];if(!t)return null;return {calcColor(dst,orig){Object.assign(dst,orig);dst.a=Object.values(t.frames)[0]/255;}}};
 function run(doc,kind){const model=doc.models.find(m=>m.materials.some(x=>x.name.startsWith('efPocha')));const mats=model.materials.filter(x=>x.name.startsWith('efPocha'));assert.equal(mats.length,2);
  const shapes=mats.map((m,i)=>({tevAnimatedColors:kind==='unhandled'&&i===1?[]:[4],constantRegister:-1,vertexColorRegister:-1,alphaRegister:-1,additiveRegister:-1,additiveFactor:[0,0,0],...(kind==='dynamic'?{tevColorTrack:{clipName:'pochaYogan',stage:m.name==='efPocha0'?2:0,samples:Array(51).fill(m.name==='efPocha0'?4282065968:4284755496)}}:{})}));
  return evaluate({clr0:doc.clr},shapes,i=>mats[i],bind,{setTimeInFrames(){}},CLR_REGISTER);
 }
 const identity=run(load('36cfec7a1e4d'),'identity');assert.equal(identity.clr.length,1);assert.equal(identity.clr[0].name,'pochaYogan');assert.equal(identity.clr[0].count,51);assert.equal(identity.clr[0].loop,0);assert.deepEqual(identity.clr[0].shapes,[]);assert.deepEqual(identity.clr[0].data,[]);
 const unrelated=run(load('36cfec7a1e4d'),'unhandled');assert.equal(unrelated.clr.length,0);assert(unrelated.limitations.length);
 const noMatch=load('36cfec7a1e4d');for(const clip of noMatch.clr)for(const m of clip.matAnimations)m.materialName+='-unrelated';assert.equal(run(noMatch,'identity').clr.length,0);
 const loop=load('36cfec7a1e4d');loop.clr[0].loopMode=1;const looped=run(loop,'identity').clr[0];assert.equal(looped.count,50);assert.equal(looped.loop,1);assert.equal(looped.shapes.length,0);
 const dynamic=run(load('6af30f9fe544'),'dynamic');assert.equal(dynamic.clr.length,1);assert.deepEqual(dynamic.clr[0].shapes,[0,1]);assert.deepEqual(dynamic.clr[0].flags,[80,16]);assert.equal(dynamic.clr[0].data.length,51*2*3);
 const doc=load('7c1c9eab9236'),pair=run(doc,'identity');assert.deepEqual(pair.clr.map(x=>x.name),['pocha','pocha_Or']);assert(pair.clr.every(x=>x.count===51&&x.shapes.length===0));
 // Write minimal DOBJ v1 fixture from actual extracted writer records for host consumer.
 const u32=(...n)=>{const b=Buffer.alloc(4*n.length);n.forEach((v,i)=>b.writeUInt32LE(v>>>0,4*i));return b};const name=s=>{const b=Buffer.alloc(32);b.write(s);return b};
 const all=[...pair.clr,...dynamic.clr];const chunks=[Buffer.from('DOBJ'),u32(1,0,1,2,0,0,1,1,all.length),u32(0,0,0,0)];const matrix=Buffer.alloc(48);[1,1,1].forEach((v,i)=>matrix.writeFloatLE(v,i*20));chunks.push(matrix);
 // Two independent texture-pattern and UV frames exercise mixed CLR use.
 const floats=(a)=>{const b=Buffer.alloc(a.length*4);a.forEach((v,i)=>b.writeFloatLE(v,4*i));return b};
 chunks.push(name('pat'),u32(2,0),u32(2,0xffffffff,0xffffffff,0xffffffff,3,0xffffffff,0xffffffff,0xffffffff));
 chunks.push(name('srt'),u32(2,0,1,1),u32(0),floats([1,0,0,0,1,0,1,0,0,0,1,0,1,0,.25,0,1,0,1,0,0,0,1,0]));
 for(const c of all)chunks.push(name(c.name),u32(c.count,c.loop,c.shapes.length),u32(...c.shapes),u32(...c.flags),u32(...c.data));
 fs.writeFileSync(process.argv[2],Buffer.concat(chunks));console.log('PASS real CLR writer metadata: zero tracks, pocha 2 clips, unhandled rejection, 6af 2 live stage tracks');
}finally{fs.rmSync(tmp,{recursive:true,force:true});}
