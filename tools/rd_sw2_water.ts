// SW2 Cheep Cheep Falls: reuse the existing native projected-water path.
// The source's final GX x2 follows the clamped interpolation plus half glow.
import {createHash} from 'node:crypto';
export function sw2FallsWater(material:any,context:any){
 if(context?.course!=='rd_dx_155_0'||material.name!=='ef_wave1P_Mip')return null;
 if(context.brresSha256!=='2d8b855fd9d2eb19ff84622d9007f31ed77ebb2c8d9fa067a92a999856fc695a'||
    createHash('sha256').update(JSON.stringify(material)).digest('hex')!=='5a779dcf9d4634dc053abd50f95e89f7a31a5dd48987b5a2ed2fec96a0f95532')throw Error('SW2 Falls water source changed');
 const m=material.texSrts[2].srtMtx;
 return {mode:11,constant:0,add:1|2|4|8,uv:[m[0],m[4],m[12],m[1],m[5],m[13]]};
}
