// Regression: road02's unclamped 2*T0 wraps when consumed as a GX A/B/C input.
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {pathToFileURL} from 'node:url';
import esbuild from 'esbuild';
const tmp=fs.mkdtempSync(path.join(os.tmpdir(),'tev-overflow-'));
try {
 const out=path.join(tmp,'compiler.mjs');
 await esbuild.build({entryPoints:['tools/gx_tev.ts'],bundle:true,platform:'node',format:'esm',outfile:out});
 const {compileTev}=await import(pathToFileURL(out).href);
 const rows=JSON.parse(fs.readFileSync('build/dx-feedback-11/tev-followup-compiled.json'));
 const sample=rows.find(r=>r.group==='1e7f867f59b4b5420b2090e5c7590d9080ba09b4dd1fc7c5ebf853aba255061d');
 if(!sample)throw Error('missing road02 evidence');
 const result=compileTev(sample.sourceMaterial);
 if(result.program||result.reason!=='unclamped intermediate')throw Error(JSON.stringify(result));
 const arrow=rows.find(r=>r.group==='d391fcef968722c48f1dfb85a20fc01c6455a81114786cd614bc6518c726020c');
 if(!arrow)throw Error('missing half constant evidence');
 const encoded=compileTev(arrow.sourceMaterial);
 if(!encoded.program || (encoded.program[0][5]&0xffffff)!==0x7f7f7f)
  throw Error('GX half A/B/C must truncate to 127/255: '+JSON.stringify(encoded));
 console.log('PASS road02 unclamped intermediate rejected; GX half constant preserved');
} finally {fs.rmSync(tmp,{recursive:true,force:true});}
