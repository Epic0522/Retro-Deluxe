// Compile each inventory representative independently of the source GX evaluator.
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {pathToFileURL} from 'node:url';
import esbuild from 'esbuild';
const [inventory,output]=process.argv.slice(2);
if(!inventory||!output)throw new Error('Usage: node tools/audit_rd_tev.mjs material-groups.json output.json');
const directory=fs.mkdtempSync(path.join(os.tmpdir(),'rd-tev-'));
try{
 const modulePath=path.join(directory,'compiler.mjs');
 await esbuild.build({entryPoints:['tools/rd_register_tev.ts'],bundle:true,platform:'node',format:'esm',outfile:modulePath});
 const {compileMaterialTev}=await import(pathToFileURL(modulePath).href);
 const groups=JSON.parse(fs.readFileSync(inventory));
 const selected=Object.entries(groups).sort((a,b)=>a[1].example.source.localeCompare(b[1].example.source));
 let previous='',data;
 const records=[];
 for(const [group,info] of selected){
  const filename=path.join(info.example.source,'model.json');
  if(filename!==previous){data=JSON.parse(fs.readFileSync(filename));previous=filename;}
  const shape=data.models.flatMap(model=>model.shapes).find(shape=>shape.name===info.example.shape&&shape.material===info.example.material);
  if(!shape)throw new Error('Missing representative '+group);
  const result=compileMaterialTev(shape.sourceMaterial);
  records.push({group,source:filename,material:shape.material,courses:info.courses,result,
                sourceMaterial:result.program?shape.sourceMaterial:undefined});
 }
 fs.writeFileSync(output,JSON.stringify(records)+'\n');
 console.log('PASS compiled inventory representatives',records.length,'supported',records.filter(row=>row.result.program).length);
}finally{fs.rmSync(directory,{recursive:true,force:true});}
