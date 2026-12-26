// Requested removal of Cheep Cheep Lagoon's fixed projected water highlight.
// Original: P=C0+(1-C0)*glow; RGB=lerp(C0,P,wave)+P, alpha=K0.a.
// Keep the authored scrolling wave as a visible layer after removing its
// projected endpoint: RGB=clamp(lerp(C0,ONE,wave)+C0), alpha=K0.a.
// This is the requested visual simplification, not the original GX equation.
// The independent mt_water_edge material remains untouched.
import {createHash} from 'node:crypto';
export function lagoonWaterWithoutGlow(material:any,context:any){
 if(context?.course!=='rd_dx_106_1'||material.name!=='mr_water')return null;
 if(context.brresSha256!=='88410a041a118f082f31b93ad5305a054b952539ceec945d8f07a56e235fe1f8'||
    createHash('sha256').update(JSON.stringify(material)).digest('hex')!=='9d4126b77b1b4365a771c7d3f9816cd64f28d414ada094392cb577a8bb29e5bb')
  throw Error('Lagoon water highlight source changed');
 const c=material.colorRegisters[1],alpha=material.colorConstants[0].a;
 const packed=[c.r,c.g,c.b,alpha].reduce((word,v,i)=>
  word|(Math.round(Math.max(0,Math.min(1,v))*255)<<(8*i)),0)>>>0;
 // First stage computes (1-C0)*wave+C0. The second adds the source C0
 // baseline. No output depends on ef_prj_glow or a projected coordinate.
 return {bufferRgb:0,bufferAlpha:0,stages:[
  [14|(3<<4)|(14<<8),14,1,8,0,packed,0,0],
  [15|(14<<4),14,0,2,0,packed,0,0],
 ]};
}
