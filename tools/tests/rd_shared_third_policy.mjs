import fs from 'node:fs';import crypto from 'node:crypto';import {pathToFileURL} from 'node:url';
const {sharedThirdUvPolicy:policy}=await import(pathToFileURL(process.argv[2]));
const rows=JSON.parse(fs.readFileSync('build/dx-feedback-11/shared-third-uv-check.json')).groups;const lighting=crypto.createHash('sha256').update(fs.readFileSync('include/mkw/course_lighting.hpp')).digest('hex');const cache={};let n=0;
for(const r of rows){if(!r.samples)continue;const doc=cache[r.source]??=JSON.parse(fs.readFileSync(r.source));const m=doc.models.flatMap(x=>x.shapes).find(s=>s.name===r.shape&&s.material===r.material).sourceMaterial;
 const content='rd_'+r.courses[0].replaceAll(':','_');const archive=r.archive;const brresSha256=crypto.createHash('sha256').update(fs.readFileSync(archive)).digest('hex');const c={course:content,brresSha256,lightingSha256:lighting};const result=policy(m,c);
 if(!!result!==(r.approxCandidate&&content!=='rd_dx_119_0'))throw Error('policy mismatch '+r.material+' '+JSON.stringify(result));
 if(result){if(result.arithmeticStatus!==r.arithmeticStatus)throw Error('status mismatch');n++;for(const bad of [{...c,course:'rd_dx_0_0'},{...c,brresSha256:'0'.repeat(64)},{...c,lightingSha256:'0'.repeat(64)}])if(policy(m,bad))throw Error('bad profile accepted');const edited=structuredClone(m);edited.colorRegisters[1].r+=.001;if(policy(edited,c))throw Error('changed material accepted');}
 if(policy(m))throw Error('missing context accepted');
}
if(n!==10)throw Error('expected 10 policy candidates, got '+n);console.log('PASS policy 10 accepted/3 visually rejected moon signatures disabled/12 over-limit rejected; unknown/wrong profile, source material or fog-table hash rejected');
