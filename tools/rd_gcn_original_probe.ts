import fs from 'node:fs';
import * as RARC from '../vendor/noclip/src/Common/JSYSTEM/JKRArchive.js';
import {BMD,BTK} from '../vendor/noclip/src/Common/JSYSTEM/J3D/J3DLoader.js';
import ArrayBufferSlice from '../vendor/noclip/src/ArrayBufferSlice.js';
const b=fs.readFileSync('/tmp/rd-original-gcn-rainbow.arc');const a=RARC.parse(new ArrayBufferSlice(b.buffer,b.byteOffset,b.byteLength));const model=BMD.parse(a.findFileData('rainbow_course.bmd')!);
const anim:any[]=[];for(const f of ['rainbow_course.btk','rainbow_course_02.btk','rainbow_course__03.btk']){const d=a.findFileData(f);if(d)anim.push({file:f,data:BTK.parse(d)});}
for(const index of [4,5,6]){const t=model.tex1.textureDatas[index];const size=Math.ceil(t.width*t.height*({0:.5,1:1,2:1,3:2,4:2,5:2,6:4,8:.5,9:1,10:2,14:.5}as any)[t.format]);fs.writeFileSync('/tmp/rd-original-'+t.name+'.bin',Buffer.from(t.data!.subarray(0,size).copyToBuffer()));}
console.log(JSON.stringify({files:a.files.map(x=>x.name),materials:model.mat3.materialEntries,textures:model.tex1,animations:anim},null,2));
