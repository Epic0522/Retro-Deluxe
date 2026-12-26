import fs from 'node:fs';
import crypto from 'node:crypto';
import {parse,bindCLR0Animator,AnimatableColor} from '../vendor/noclip/src/rres/brres.js';
import ArrayBufferSlice from '../vendor/noclip/src/ArrayBufferSlice.js';
import AnimationController from '../vendor/noclip/src/AnimationController.js';
const source=process.argv[2],output=process.argv[3];
const raw=fs.readFileSync(source);
const archive=parse(new ArrayBufferSlice(raw.buffer,raw.byteOffset,raw.byteLength));
const clip=archive.clr0.find(x=>x.name==='vrcorn');
if(!clip||clip.loopMode!==1)throw new Error('Missing looping vrcorn CLR0');
const model=archive.mdl0.find(x=>x.name==='vrcorn')!;
const names=['a_mat_thunder_a','a_mat_thunder_b','a_mat_thunder_c'];
const clock=new AnimationController();
const frames=clip.duration;
const alpha=names.map(name=>{
 const material=model.materials.find(x=>x.name===name)!;
 const animator=bindCLR0Animator(clock,clip,name,AnimatableColor.C0);
 if(!animator)throw new Error('Missing thunder C0 track '+name);
 const result:number[]=[];
 for(let frame=0;frame<frames;frame++){
  clock.setTimeInFrames(frame);
  const color={r:0,g:0,b:0,a:0};animator.calcColor(color,material.colorRegisters[1]);
  result.push(Math.round(Math.max(0,Math.min(1,color.a))*255));
 }
 return result;
});
const report={source,sha256:crypto.createHash('sha256').update(raw).digest('hex'),clip:'vrcorn',frames,loop:true,register:'C0 alpha',names,alpha};
fs.writeFileSync(output,JSON.stringify(report,null,2)+'\n');
let header='#pragma once\n#include <cstdint>\nnamespace mkw::rdNgcLightning {\ninline constexpr unsigned Frames='+frames+';\ninline constexpr std::uint8_t Alpha[3][Frames]={\n';
for(const row of alpha){header+=' {\n';for(let at=0;at<row.length;at+=24)header+='  '+row.slice(at,at+24).join(',')+',\n';header+=' },\n';}
header+='};\n}\n';fs.writeFileSync('include/mkw/rd_ngc_lightning.hpp',header);
console.log('PASS native CLR0',frames,'frames',alpha.map(row=>[Math.min(...row),Math.max(...row),row.filter(x=>x>0).length]));
