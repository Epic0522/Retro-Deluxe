// 3DS Rainbow alt1: bounded camera-projected three-layer approximation.
// Both projected source colour contributions are precombined in screen space;
// indirect coordinate warp and filtering/quantization remain approximate.
import {createHash} from 'node:crypto';
const BRRES='db30962e29c11d70e6ba70650a5b149d9e9a362335ad866dcecd24ef3ed391e9';
const MATERIALS:Record<string,string>={
 'rd_pipe.001':'087f01c5706b52439ffe6302b0b02dc0e2eaea73c267813c6ac7c0e34c15eed2',
 'rd_road02.001':'5fc357d6b1fd3d056281670c019276516aec38fc813c181bb2b3a3fe94f6b22e',
 'rd_road02.001#1':'4f1059c41272dfcb58c5d1ff73a837c3ee5c572ab3cec32130d2a11c1f58d5e6',
};
export function compile1191Road(material:any, context:any, archive:any){
 if(context?.course!=='rd_dx_119_1'||context.brresSha256!==BRRES)return null;
 if(MATERIALS[material?.name]!==createHash('sha256').update(JSON.stringify(material)).digest('hex'))return null;
 if([archive.clr0,archive.srt0,archive.pat0].some(clips=>clips.some((clip:any)=>clip.matAnimations.some((m:any)=>m.materialName===material.name))))return null;
 const c=material.colorRegisters[1];
 const pack=(v:number[])=>v.reduce((n,x,i)=>n|(Math.round(x*255)<<(8*i)),0)>>>0;
 const constant=pack([c.r,c.g,c.b,c.a]);
 return {primaryMap:0,primaryCoord:0,secondaryMap:1,secondaryCoord:1,
  reflection:{mode:33,thirdMap:2,constant:0,add:0,uv:[1,0,0,0,1,0],thirdClamp:true},
  stages:[
   [4|(14<<4),4|(0<<4),0,1,1,constant,0,0],
   [5|(5<<4)|(15<<8),15,2<<4,8,0,0,0,0],
   [3|(3<<4)|(15<<8),15,2<<4,8,0,0,0,0],
  ],
  limitation:'both projected source contributions precombined; indirect coordinate warp and filtering approximated'};
}
