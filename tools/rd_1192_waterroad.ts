// rd_cat is the source 119:2 moving-water road, not the unrelated arrow panels.
import {createHash} from 'node:crypto';
const hash=(x:any)=>createHash('sha256').update(JSON.stringify(x)).digest('hex');
export function compile1192WaterRoad(material:any,context:any,archive:any){
 if(context?.course!=='rd_dx_119_2'||context.brresSha256!=='4b18578b2da58aaa5280ca24e45eaebf7517713896c35a6c829b11184b25a4c1'||material?.name!=='rd_cat.001'||hash(material)!=='6f5064f5733b9ba919baf45b553c9fba40bc2e8ef36fb6244a14f3452de3965f')return null;
 if([archive.clr0,archive.pat0].some(xs=>xs.some((c:any)=>c.matAnimations.some((m:any)=>m.materialName===material.name))))return null;
 const clips=archive.srt0.flatMap((c:any)=>c.matAnimations.filter((m:any)=>m.materialName===material.name).map((m:any)=>({c,m})));
 if(clips.length!==1||clips[0].c.duration!==200||clips[0].c.loopMode!==1||hash(clips[0].m)!=='7f0f3016deffbad818faf8fd4d29658d17dffe00ee4d0dc1053b3d175b82a815')return null;
 return {primaryMap:2,primaryCoord:2,secondaryMap:0,secondaryCoord:0,
  reflection:null,bufferRgb:0,bufferAlpha:0,
  stages:[[3,3|(0<<4),0,0,1,0,1,0],[4|(0<<4)|(15<<8),15,0,8,0,0,0,0]],
  limitation:'water road source rainbow and moving arrow retained; final gray modulation omitted'};
}
