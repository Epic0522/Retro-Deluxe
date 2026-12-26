import fs from 'node:fs';import os from 'node:os';import path from 'node:path';import {pathToFileURL} from 'node:url';import esbuild from 'esbuild';
const dir=fs.mkdtempSync(path.join(os.tmpdir(),'rd-light-variants-'));
try{
 const file=path.join(dir,'light.mjs');await esbuild.build({entryPoints:['tools/rd_light_texture.ts'],bundle:true,platform:'node',format:'esm',outfile:file});const {describeRetailLightTexture:compile,staticLightAnimationContext:staticContext}=await import(pathToFileURL(file).href);
 const registerFile=path.join(dir,'register.mjs');await esbuild.build({entryPoints:['tools/rd_register_tev.ts'],bundle:true,platform:'node',format:'esm',outfile:registerFile});const {compileMaterialTev}=await import(pathToFileURL(registerFile).href);
 const data=JSON.parse(fs.readFileSync('build/dx-feedback-11/production-material-dispositions.json'));const out=[];
 for(const group of data.groups){
  if(group.strictReason.reason!=='generated light texture')continue;
  const observation=group.observations.find(o=>o.classifications.includes('fallback'));if(!observation)continue;
  const receipt=JSON.parse(fs.readFileSync(observation.sourceReceipt));const shape=receipt.materials.find(s=>s.material===observation.material&&s.name===observation.shape);if(!shape)throw Error('receipt shape missing');const material=shape.sourceMaterial;
  const valid={clr0:[],pat0:[],srt0:[]};if(!staticContext(material,valid)||!staticContext(material,{...valid,chr0:[{anything:'allowed'}]}))throw Error('empty static context rejected');
  for(const kind of ['clr0','pat0','srt0']){
   if(staticContext(material,{...valid,[kind]:[{matAnimations:[{materialName:material.name}]}]}))throw Error('active '+kind+' accepted');
   if(staticContext(material,{...valid,[kind]:[{matAnimations:[{}]}]}))throw Error('unknown '+kind+' accepted');
   if(staticContext(material,{...valid,[kind]:[{}]}))throw Error('malformed '+kind+' accepted');
   if(staticContext(material,{...valid,[kind]:undefined}))throw Error('missing '+kind+' accepted');
  }
  if(!staticContext(material,{...valid,clr0:[{matAnimations:[{materialName:'unrelated'}]}]}))throw Error('unrelated clip rejected');
  if(compile(material)||compileMaterialTev(material).program)throw Error('missing animation proof accepted '+group.group);
  material.retailLightStaticAnimationProof=true;const result=compile(material);if(!result)continue;
  const compiled=compileMaterialTev(material);if(!compiled.program||compiled.generatedLight!==1||compiled.bindings.length!==3)throw Error('generated route mismatch '+group.group);
  for(const mutate of [m=>delete m.retailLightStaticAnimationProof,m=>m.animatedTevInputs=['K2'],m=>m.animatedTevInputs=['R2'],m=>m.colorConstants[2].a=.5,
   m=>m.gxMaterial.tevStages[0].konstAlphaSel=31,m=>m.gxMaterial.tevStages[2].alphaInA=6,
   m=>m.gxMaterial.tevStages[1].alphaScale=1,m=>m.gxMaterial.texGens[m.gxMaterial.tevStages[0].texCoordId].normalize=false,m=>m.gxMaterial.tevStages[0].colorClamp=false]){
   const bad=structuredClone(material);mutate(bad);if(compile(bad))throw Error('unsafe variant accepted '+group.group);
  }
  out.push({group:group.group,course:observation.course,material:observation.material,sourceReceipt:observation.sourceReceipt,sourceMaterial:material,result});
 }
 fs.writeFileSync(process.argv[2],JSON.stringify(out));console.log('current fallback groups newly matching',out.length,out.map(x=>x.material).join(','));
}finally{fs.rmSync(dir,{recursive:true,force:true});}
