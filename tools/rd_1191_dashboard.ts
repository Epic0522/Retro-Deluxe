// 3DS Rainbow alt1: restore both source dashboard layers and its moving SRT0.
import {createHash} from 'node:crypto';
const BRRES='db30962e29c11d70e6ba70650a5b149d9e9a362335ad866dcecd24ef3ed391e9';
const pinned:Record<string,[string,string]>={
 'ef_dashboard.001':['3c1021fa4a5e01b032dff5fa28c2560a6d491294048b8d7cf0943a8e510602e5','397d262a4af4a354bc50e9cb99a166568b0f9d7b1ca68edbf10729a8dee99eda'],
 'ef_dashboard.001#1':['794e7596eb61c79a4a1bc3514c594d0b1a592fab14ea7d2895ddf82c4292b022','531bd673cfcf6bfdc03a7f3805d0710d5eec8ea221fe54777cef255ea23a592b'],
 'ef_dashboard.001#2':['68deeacac4675c0779559780812862f32669472e4bcb424319def7b197d027c4','c4d6a1754aaa8d264c6f5db1ad721ec7b041eed87dd82ea676375fb71a3af40f'],
};
const hash=(x:any)=>createHash('sha256').update(JSON.stringify(x)).digest('hex');
export function compile1191Dashboard(material:any,context:any,archive:any){
 if(context?.course!=='rd_dx_119_1'||context.brresSha256!==BRRES)return null;
 const expected=pinned[material?.name];if(!expected||hash(material)!==expected[0])return null;
 if([archive.clr0,archive.pat0].some(clips=>clips.some((c:any)=>c.matAnimations.some((m:any)=>m.materialName===material.name))))return null;
 const clips=archive.srt0.flatMap((c:any)=>c.matAnimations.filter((m:any)=>m.materialName===material.name).map((m:any)=>({c,m})));
 if(clips.length!==1||clips[0].c.duration!==200||clips[0].c.loopMode!==1||hash(clips[0].m)!==expected[1])return null;
 const halfAlpha=material.name.endsWith('#2');
 const stages=halfAlpha?[
   [3|(0<<4),3|(0<<4),0,1,1,0,0,0],
   [4|(0<<4),4|(0<<4),0,1,1,0,0,0],
   [15|(13<<4),15|(14<<4),0,3,1,0x80000000,0,0],
   [15,13|(14<<4)|(15<<8),0,0,8,0x80000000,0,0],
  ]:[
   [3|(0<<4),3|(0<<4),0,1,1,0,0,0],
   [4|(0<<4),4|(0<<4)|(15<<8),0,1,8,0,0,0],
   [15|(13<<4),15,0,3,0,0,0,0],
  ];
 return {primaryMap:0,primaryCoord:0,secondaryMap:1,secondaryCoord:1,bufferRgb:1,bufferAlpha:halfAlpha?1:0,
  stages};
}
