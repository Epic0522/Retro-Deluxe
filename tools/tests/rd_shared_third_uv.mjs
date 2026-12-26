import fs from 'node:fs';import {pathToFileURL} from 'node:url';
const {compileSharedThirdUv}=await import(pathToFileURL(process.argv[6]));
const rows=JSON.parse(fs.readFileSync(process.argv[2]));const staticIds=new Set(JSON.parse(fs.readFileSync(process.argv[3])).map(r=>r.group));const contexts=JSON.parse(fs.readFileSync(process.argv[4]));const counts={accepted:0,animated:0,otherRejected:0};
for(const row of rows){
 const material=row.sourceMaterial, before=JSON.stringify(material);let context={clr0:[],pat0:[],srt0:row.classification==='animated_equal'?row.srt0:[]};
 if(staticIds.has(row.group)){
  const parts=row.source.split('/'),file=`assets/courses/${parts[2]}/${parts[3]==='sky'?'vrcorn_model.brres':'course_model.brres'}`;const raw=contexts[file];
  if(!raw||!raw.materials.some(m=>JSON.stringify(m)===before))throw Error('raw BRRES material mismatch '+row.material);
  context={clr0:raw.clr0,pat0:raw.pat0,srt0:raw.srt0};row.archive=file;
 }
 const result=compileSharedThirdUv(material,context);if(JSON.stringify(material)!==before)throw Error('mutated source');
 if(staticIds.has(row.group)){
  if(!result.program||result.bindings.length!==3)throw Error('candidate refused '+row.material+' '+JSON.stringify(result));
  counts.accepted++;
 }else if(result.program)throw Error('unsafe group accepted '+row.material);
 else if(result.reason==='material animation present')counts.animated++;else counts.otherRejected++;
 row.result=result;delete row.srt0;
}
if(JSON.stringify(counts)!==JSON.stringify({accepted:25,animated:10,otherRejected:27}))throw Error('unexpected counts '+JSON.stringify(counts));
const base=rows.find(r=>staticIds.has(r.group)).sourceMaterial;const ctx={clr0:[],pat0:[],srt0:[]};
if(compileSharedThirdUv(base).program)throw Error('unknown animation context accepted');
for(const kind of ['clr0','pat0','srt0']){const x=structuredClone(ctx);x[kind]=[{matAnimations:[{materialName:base.name}]}];if(compileSharedThirdUv(base,x).program)throw Error('animated '+kind+' accepted');}
for(const mutate of [m=>{m.gxMaterial.texGens[2].source=1},m=>{m.gxMaterial.texGens[2].postMatrix=64},m=>{m.texSrts[2].srtMtx[12]+=.25},m=>{m.texSrts[2].effectMtx[0]=2},m=>{m.texSrts[2].mapMode=1},m=>{m.texSrts[2].refCamera=2},m=>{m.gxMaterial.tevStages[0].indTexMatrix=1},m=>{m.samplers[0].name='lm_0'}]){let x=structuredClone(base);mutate(x);if(compileSharedThirdUv(x,ctx).program)throw Error('invalid generator/indirect accepted');}
fs.writeFileSync(process.argv[5],JSON.stringify({counts,rows}));console.log('PASS',counts,'unknown, CLR/PAT/SRT, texgen, SRT/effect, indirect and generated-light negatives');
