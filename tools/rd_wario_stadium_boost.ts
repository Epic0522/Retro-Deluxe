// N64 Wario Stadium's DX Remake boost decal samples the same scrolling
// arrow twice, plus its animated normal-generated rainbow map.
import {createHash} from 'node:crypto';
import {compileTev} from './gx_tev.js';
const hash=(value:any)=>createHash('sha256').update(JSON.stringify(value)).digest('hex');
export function compileWarioStadiumBoost(material:any,context:any,archive:any){
 if(context?.course!=='rd_dx_28_2'||context.brresSha256!=='a17554a256ce9ba2be65a7d258f29ef2a44f1b052c2c290443dd2e023a0a9f8d'||material?.name!=='boost')return null;
 if(hash(material)!=='1f4e2c7734a2727563b3f8c142ff43de6a77600cc8924ec950f87b3ecb7be864')throw new Error('Wario boost material changed');
 const tracks=archive.srt0.flatMap((clip:any)=>clip.matAnimations.filter((row:any)=>row.materialName==='boost').map((row:any)=>({clip,row})));
 if(tracks.length!==1||hash(tracks[0].row)!=='53134bb7d797879c63790a3d63e35b2daa05e16330103566f1bfae11e367cb72'||tracks[0].clip.duration!==200||tracks[0].clip.loopMode!==1||
    JSON.stringify(tracks[0].row.texAnimations[1])!==JSON.stringify(tracks[0].row.texAnimations[2])||
    JSON.stringify(material.texSrts[1])!==JSON.stringify(material.texSrts[2])||
    material.samplers[1]?.name!=='ef_arrowGradS'||material.samplers[2]?.name!=='ef_arrowGradS'||material.samplers[0]?.name!=='ef_rainbowRed2')throw new Error('Wario boost source bindings changed');
 const copy=JSON.parse(JSON.stringify(material));
 const stages=copy.gxMaterial.tevStages;
 if(stages.length!==3||stages[0].texMap!==2||stages[1].texMap!==0||stages[2].texMap!==1)throw new Error('Wario boost source chain changed');
 // The two arrow coordinates and their complete SRT tracks are identical.
 // Reuse one sample while keeping all three colour/alpha clamp boundaries.
 stages[2].texMap=2;stages[2].texCoordId=2;
 // Retain the port's existing indirect-coordinate approximation. This only
 // restores the omitted rainbow input, not the Wii indirect warp.
 stages[1].indTexMatrix=0;
 const compiled=compileTev(copy);
 if(!compiled.program||compiled.environmentIndex!==1||JSON.stringify(compiled.bindings)!=='[{"map":2,"coord":2},{"map":0,"coord":0}]')throw new Error('Wario boost compiler: '+compiled.reason);
 return {...compiled,primaryMap:2,primaryCoord:2,secondaryMap:0,secondaryCoord:0,
  reflection:{mode:17,constant:0,add:0,uv:[1,0,0,0,1,0]},
  limitation:'original rainbow/arrow colour and alpha clamps; existing indirect warp approximation retained',sourceMaterialHash:hash(material)};
}
