// Three identical source-pinned SpaceSun objects. Preserve GX's full TEV,
// texture, alpha, and geometry; make only the authored rainbow vertex RGB
// white per the requested visual policy. The source itself has coloured RGB.
import path from 'node:path';
import {createHash} from 'node:crypto';
import {compileMaterialTev} from './rd_register_tev.js';
export function compile3dsSun(material:any,archive:any,sourcePath:string,sourceSha256:string){
 const source=path.resolve(sourcePath),root=path.resolve('assets/courses');
 if(!['rd_dx_119_0','rd_dx_119_1','rd_dx_119_2'].some(c=>source===path.join(root,c,'SpaceSun.brres'))||
 sourceSha256!=='db447a55b6aca5a19c7f6080f6e8dd27b234d169c4194254b3f02f3805d8350a'||
 createHash('sha256').update(JSON.stringify(material)).digest('hex')!=='98dc904185b479cd824e0414c1a9b9a77db1906d6482c39fa3e2955e02b750b1'||
 archive.mdl0.length!==1||archive.mdl0[0].name!=='SpaceSun')return null;
 if([archive.clr0,archive.pat0,archive.srt0].some((clips:any[])=>clips.some((c:any)=>c.matAnimations.some((m:any)=>m.materialName===material.name))))return null;
 const result=compileMaterialTev(material,true);
 if(JSON.stringify(result.program)!=='[[51,3,32,8,1,4294967295,2,0]]'||JSON.stringify(result.bindings)!=='[{"map":0,"coord":0}]')throw Error('SpaceSun source TEV contract changed');
 return {program:result.program,bufferRgb:result.bufferRgb,bufferAlpha:result.bufferAlpha,vertexColor:[1,1,1]};
}
