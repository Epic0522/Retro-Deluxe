import fs from 'node:fs';
import {createHash} from 'node:crypto';
import {parse,bindSRT0Animator} from '../vendor/noclip/src/rres/brres.js';
import ArrayBufferSlice from '../vendor/noclip/src/ArrayBufferSlice.js';
import AnimationController from '../vendor/noclip/src/AnimationController.js';
import {mat4} from 'gl-matrix';
import {compileTev} from './gx_tev.js';
const out:any[]=[];
for(const [key,name]of [['rd_dx_71_0','toumei10_v'],['rd_dx_71_2','mat_road']]){
 const data=fs.readFileSync(`assets/courses/${key}/course_model.brres`);const a=parse(new ArrayBufferSlice(data.buffer,data.byteOffset,data.byteLength));const m=a.mdl0.flatMap(x=>x.materials).find(x=>x.name===name)!;
 const ac=new AnimationController(),clip=a.srt0.find(c=>c.matAnimations.some(x=>x.materialName===name))!;
 const frames=[0,1,60,120,300,600].map(f=>{ac.setTimeInFrames(f);return{frame:f,matrices:[0,1,2].map(i=>{const mx=mat4.clone(m.texSrts[i].srtMtx);bindSRT0Animator(ac,clip,name,i)?.calcTexMtx(mx);return[mx[0],mx[4],mx[12],mx[1],mx[5],mx[13]]})};});
 out.push({key,brresSHA256:createHash('sha256').update(data).digest('hex'),material:m,srtDuration:clip.duration,frames,compiled:compileTev(m),scene:a.scn0});
}
console.log(JSON.stringify(out,null,2));
