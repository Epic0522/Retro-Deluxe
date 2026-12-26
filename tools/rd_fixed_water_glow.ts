// Fixed source water whose requested projected highlight follows the course's
// world light, an explicit visual approximation; preserve its original TEV.
import {createHash} from 'node:crypto';
export function markSunWater(material:any,context:any,program:any,reflection:any,primaryMap:number,secondaryMap:number){
 if(context?.course!=='rd_dx_60_0'||context.brresSha256!=='61c3caf6894bae6c3fc260183ce4ae61832d428702afb083a45bfce245fc96bb'||
    createHash('sha256').update(JSON.stringify(material)).digest('hex')!=='cf83f4fcd84bb905ca715a44a0b143252de65eb010d37706145211cc3d5213c4')return null;
 const original=[[3,3635,0,0,8,536870912,0,0],[4,244,0,0,1,0,0,0],[3839,14,32,8,0,4291459890,0,0]];
 if(primaryMap!==2||secondaryMap!==0||reflection?.mode!==34||reflection.add!==0||program?.bufferRgb!==0||program?.bufferAlpha!==0||JSON.stringify(program?.stages)!==JSON.stringify(original))throw Error('Sun water source policy contract changed');
 return {...reflection,add:0x53554e31};
}
