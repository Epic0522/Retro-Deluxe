// 3DS Rainbow MK8DX: retain the source mask-derived cyan edge, one scrolling
// emission term and source alpha. Its projected albedo is a derived source-color
// band average with static water-like detail removed; indirect warps are omitted.
import {createHash} from 'node:crypto';
const hash=(x:any)=>createHash('sha256').update(JSON.stringify(x)).digest('hex');
export function compile1192Road(material:any,context:any,archive:any){
 if(context?.course!=='rd_dx_119_2'||context.brresSha256!=='4b18578b2da58aaa5280ca24e45eaebf7517713896c35a6c829b11184b25a4c1'||
    material?.name!=='rd_road02.001'||hash(material)!=='7c2d15aa811b241f2fcaffc4f22aadfb54b7f3f25481dc363ee0983984abfffc')return null;
 if([archive.clr0,archive.pat0].some(xs=>xs.some((c:any)=>c.matAnimations.some((m:any)=>m.materialName===material.name))))return null;
 const clips=archive.srt0.flatMap((c:any)=>c.matAnimations.filter((m:any)=>m.materialName===material.name).map((m:any)=>({c,m})));
 if(clips.length!==1||clips[0].c.duration!==200||clips[0].c.loopMode!==1||hash(clips[0].m)!=='18c9a24bf9db96389f3cf1533f8d2681022312e5d10ffdd4ed43bd2843737793')return null;
 const m=material.texSrts[2].srtMtx;
 return {primaryMap:6,primaryCoord:6,secondaryMap:5,secondaryCoord:5,
  reflection:{mode:33,thirdMap:2,constant:0,add:0,uv:[m[0],m[4],m[12],m[1],m[5],m[13]]},
  bufferRgb:0,bufferAlpha:0,stages:[
   [4|(4<<4),0|(14<<4),2|(2<<4),1,1,0x9fffffff,0,0],
   [15|(14<<4),15,0,1,0,0xffffe800,0,0],
   [3|(14<<4)|(15<<8),15,2<<4,8,0,0x9bffffff,0,0],
   [5|(0<<4)|(15<<8),15,0,8,0,0,0,0],
  ], limitation:'source mask base light and emission5 retained with source alpha; projected albedo uses source band average without water-like detail; emission1 and two indirect warps omitted'};
}
