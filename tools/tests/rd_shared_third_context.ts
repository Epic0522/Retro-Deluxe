// Extract animation names from pinned course BRRES without changing the archive.
import fs from 'node:fs';
import {parse} from '../../vendor/noclip/src/rres/brres.js';
import ArrayBufferSlice from '../../vendor/noclip/src/ArrayBufferSlice.js';
const files=JSON.parse(fs.readFileSync(process.argv[2],'utf8'));const output:any={};
for(const file of files){const data=fs.readFileSync(file);const a=parse(new ArrayBufferSlice(data.buffer,data.byteOffset,data.byteLength));output[file]={materials:a.mdl0.flatMap((m:any)=>m.materials)};for(const k of ['clr0','pat0','srt0'])output[file][k]=(a as any)[k].map((c:any)=>({name:c.name,matAnimations:c.matAnimations.map((m:any)=>({materialName:m.materialName}))}));}
fs.writeFileSync(process.argv[3],JSON.stringify(output));
