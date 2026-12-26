// 3DS Rainbow Remake alt3: preserve both visible GX layers and their blend.
// Its animated indirect texture is not a visible colour layer and is not
// substituted into colour; the unavailable indirect warp remains explicit.
import {createHash} from 'node:crypto';
const hash=(x:any)=>createHash('sha256').update(JSON.stringify(x)).digest('hex');
export function compile1193Road(material:any,context:any,archive:any){
 if(context?.course!=='rd_dx_119_3'||context.brresSha256!=='37f8f181f52ac74a706d59fb56892b39af34c852afa2459a911b2c73770d885a'||
    material?.name!=='road'||hash(material)!=='02df4d754e4f049fe2e2e5d08c6444614e2ccf5391d6dfbb76a64d30423002eb')return null;
 if([archive.clr0,archive.pat0].some(xs=>xs.some((c:any)=>c.matAnimations.some((m:any)=>m.materialName===material.name))))return null;
 const clips=archive.srt0.flatMap((c:any)=>c.matAnimations.filter((m:any)=>m.materialName===material.name).map((m:any)=>({c,m})));
 const expected=['50bc5ac27bae586b53bcd09e77f07df703456e6b4468bce742a3e0dedb705849','f6baaff01c4207b53de8e2f63d2ef3ebd588a6897087d0376038457a6f834fed'];
 if(clips.length!==2||clips.some((x:any,i:number)=>x.c.duration!==1199||hash(x.m)!==expected[i]))return null;
 const m=material.texSrts[2].srtMtx;
 return {primaryMap:0,primaryCoord:0,secondaryMap:2,secondaryCoord:2,
  reflection:{mode:34,constant:0,add:0,uv:[m[0],m[4],m[12],m[1],m[5],m[13]]},
  bufferRgb:0,bufferAlpha:0,stages:[
   [3|(14<<4),3|(0<<4)|(14<<8),0,1,8,0x96404040,0,0],
   [4|(15<<4),15,0,2,0,0,0,0],
  ], limitation:'two original visible layers and alpha retained; animated indirect warp omitted and two-clip binding unresolved'};
}
