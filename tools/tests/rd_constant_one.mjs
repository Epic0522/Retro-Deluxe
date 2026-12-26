import fs from 'node:fs';import os from 'node:os';import path from 'node:path';import {pathToFileURL} from 'node:url';import esbuild from 'esbuild';
const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'rd-one-'));
try {
 const out=path.join(tmp,'compiler.mjs');await esbuild.build({entryPoints:['tools/rd_constant_tev.ts'],bundle:true,platform:'node',format:'esm',outfile:out});
 const {compileBinaryEndpointTev}=await import(pathToFileURL(out).href);
 const rows=JSON.parse(fs.readFileSync('build/dx-feedback-11/tev-phase10-three-compiled.json'));
 const groups=JSON.parse(fs.readFileSync('build/dx-feedback-11/audit-phase9-final/material-groups.json'));const selected=[];
 for(const r of rows.filter(r=>r.result.reason==='multiple RGB constants')){
  const e=groups[r.group].example,data=JSON.parse(fs.readFileSync(r.source));
  const shape=data.models.flatMap(m=>m.shapes).find(s=>s.name===e.shape&&s.material===e.material);
  if(!shape)throw Error('missing group '+r.group);
  const mat=shape.sourceMaterial,s=mat.gxMaterial.tevStages[0];
  if([s.colorInA,s.colorInB,s.colorInC,s.colorInD].join(',')!=='14,2,8,15')continue;
  selected.push({...r,sourceMaterial:mat,result:compileBinaryEndpointTev(mat),optin:compileBinaryEndpointTev(mat,true)});
 }
 if(selected.length<21)throw Error('missing expected source candidates: '+selected.length);
 const base=structuredClone(selected[0].sourceMaterial);base.gxMaterial.tevStages=base.gxMaterial.tevStages.slice(0,1);
 const synthetic=[];
 for(const [name,arg,sel,color] of [['gx-one',12,12,[0,0,0,0]],['konst-white',14,12,[1,1,1,0]],['konst-mixed',14,12,[1,0,1,0]],['konst-component',14,20,[0,1,0,0]],['konst-fixed-one',14,0,[0,0,0,0]]]){
  const mat=structuredClone(base),stage=mat.gxMaterial.tevStages[0];stage.colorInA=arg;stage.konstColorSel=sel;
  [mat.colorConstants[0].r,mat.colorConstants[0].g,mat.colorConstants[0].b,mat.colorConstants[0].a]=color;
  const result=compileBinaryEndpointTev(mat);if(!result.program)throw Error(name+' rejected '+JSON.stringify(result));
  synthetic.push({...selected[0],material:name,sourceMaterial:mat,result,synthetic:true});
 }
 const m=synthetic[1].sourceMaterial;
 for(const [field,value] of [['colorOp',1],['colorBias',1],['colorScale',1],['colorClamp',false],['colorRegId',1],['alphaRegId',1],['colorInD',0]]){
  const bad=structuredClone(m);bad.gxMaterial.tevStages[0][field]=value;
  if(compileBinaryEndpointTev(bad).program)throw Error('accepted invalid '+field);
 }
 const bad=structuredClone(m);bad.colorConstants[0].g=.5;
 if(compileBinaryEndpointTev(bad).program)throw Error('accepted nonbinary actual selected KONST');
 const approx=compileBinaryEndpointTev(bad,true);if(!approx.program||!approx.quantizedEndpointApproximation)throw Error('explicit approximation missing');
 const unclamped=structuredClone(bad);unclamped.gxMaterial.tevStages[0].alphaClamp=false;if(compileBinaryEndpointTev(unclamped,true).program)throw Error('accepted unclamped approximation');
 const outOfRange=structuredClone(bad);outOfRange.colorRegisters[1].r=1.1;if(compileBinaryEndpointTev(outOfRange,true).program)throw Error('accepted out of range endpoint');
 const animated=structuredClone(m);animated.animatedTevInputs=['K0'];
 if(compileBinaryEndpointTev(animated).program||compileBinaryEndpointTev(animated,true).program)throw Error('accepted animated KONST');
 const invalid=structuredClone(m);invalid.gxMaterial.tevStages[0].konstColorSel=8;
 if(compileBinaryEndpointTev(invalid).program)throw Error('accepted invalid KONST selector');
 const scaled=structuredClone(m);scaled.gxMaterial.tevStages.push({...structuredClone(scaled.gxMaterial.tevStages[0]),colorScale:1});
 if(compileBinaryEndpointTev(scaled).program)throw Error('accepted later scaled stage');
 const long=structuredClone(m);while(long.gxMaterial.tevStages.length<6)long.gxMaterial.tevStages.push(structuredClone(long.gxMaterial.tevStages.at(-1)));
 if(compileBinaryEndpointTev(long).program)throw Error('accepted more than five compiled stages');
 const reg=structuredClone(m);reg.gxMaterial.tevStages[0].colorInA=4;reg.colorRegisters[2].g=.5;
 if(compileBinaryEndpointTev(reg).program)throw Error('accepted nonbinary register endpoint');
 fs.writeFileSync(process.argv[2],JSON.stringify([...selected,...synthetic]));
} finally {fs.rmSync(tmp,{recursive:true,force:true});}
