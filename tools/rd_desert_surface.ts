// Original Dry Dry Desert direct stages stay in [0,1] despite GX clamp=false.
// Keep the source material intact and make that proven bound explicit only
// on the compiler input. Preserve both authored samplers and their SRTs.
import {createHash} from 'node:crypto';
import {compileMaterialTev} from './rd_register_tev.js';
import {compileTev} from './gx_tev.js';
import path from 'node:path';
const materials:Record<string,string>={
 "m12test01_lambert25_v": "f1fef2f676cee34b0bbadf41b0ba5e0f42c2f98b7dc1e1641e3d5bae25b10942",
 "m2lambert11_v": "294448900586977c1d4dabac65fda82c9a3504ddcddb3a6e5648b874f395759a",
 "m6test00_test00_test00_test_lambert13_v": "e1a9bb40bbc83cd7f3e4979d5c5fa85c978864108684d235743ba8a58049a66e",
 "m8test00_test01_lambert25_v": "6f9dc18c37897c4d895df22c42476adb130a757143abeb9dada8d799b02176ae",
 "m9test00_test01_lambert26_v": "576194a120182cd095c578b1d8db21987314b429f19f1cbe1952b187a8e9451c",
 "m10test011_lambert4_v_x": "f81de2e95d0db5866ec034d29c766e775cdd80a45d16e4e324e11f956f32429b",
 "m14test01_test00_test01_lambert27_v_x": "814054886f4826b894be0717c94e5c6b7c7c1aaf2e3f2876f6912851ede18d3a"
};
export function compileDesertSurface(material:any,context:any,archive:any){
 if(context?.course!=='rd_dx_59_1'||!materials[material.name])return null;
 if(context.brresSha256!=='927a4863a0cbdb3b8862b919839af30ece0feedd0982c4f8729f1675e0c566a1'||
    createHash('sha256').update(JSON.stringify(material)).digest('hex')!==materials[material.name])
  throw Error('Dry Dry Desert material source changed '+material.name);
 if([archive.clr0,archive.pat0].some((clips:any[])=>clips.some(c=>c.matAnimations.some((m:any)=>m.materialName===material.name))))
  throw Error('Unexpected animated desert colour input');
 const copy=structuredClone(material),stages=copy.gxMaterial.tevStages;
 const inputs=(stage:any)=>['A','B','C','D'].map(k=>stage['colorIn'+k]).join(',');
 const black=material.colorRegisters[1];
 if(stages.length!==2||inputs(stages[0])!=='15,8,10,2'||inputs(stages[1])!=='15,8,0,15'||
    black.r!==0||black.g!==0||black.b!==0||
    stages.some((s:any)=>s.colorOp||s.colorBias||s.colorScale||s.alphaOp||s.alphaBias||s.alphaScale))
  throw Error('Unproved desert intermediate range');
 for(const stage of stages){stage.colorClamp=true;stage.alphaClamp=true;}
 const compiled=compileMaterialTev(copy);
 if(!compiled.program||compiled.bindings.length!==2||compiled.projection||compiled.environmentIndex!==undefined)
  throw Error('Desert direct layers failed '+JSON.stringify(compiled));
 return compiled;
}

// The replacement tornado interpolates authored sand-colour registers, not
// a grayscale texture alone. Its inner layer needs two endpoint splits.
export function compileDesertTornado(material:any,archive:any,input:string,brresSha256:string){
 const pins:Record<string,string>={
  m0mat_inIN:'adf74512322c5d415d4539786a4e46015213a88485dec014863d7a8db8e3844b',
  m1mat_outIN:'367b6a1dfc35c6292843fc87711122c83871723a51343294345b1c9236436c17',
  m2mat_outOUT:'bf74ef7c3525b4b002bc68d69c196d8319204495bc839096912ae1da1bdb2e21'
 };
 if(!/[/\\]assets[/\\]courses[/\\]rd_dx_59_1[/\\]castleballoon1\.brres$/.test(path.resolve(input))||!pins[material.name])return null;
 if(brresSha256!=='876d4b2ed05e760618b27dba2542a3c3f74047785fcd42cc199b7cc902ce83e1'||
    createHash('sha256').update(JSON.stringify(material)).digest('hex')!==pins[material.name])
  throw Error('Desert tornado source changed '+material.name);
 if([archive.clr0,archive.pat0].some((clips:any[])=>clips.some(c=>c.matAnimations.some((m:any)=>m.materialName===material.name))))
  throw Error('Unexpected tornado colour/texture animation');
 let result=compileMaterialTev(material,true);
 if(material.name==='m0mat_inIN'){
  const copy=structuredClone(material),[first,last]=copy.gxMaterial.tevStages;
  const a={...first,colorInB:15};
  const b={...first,colorInA:15,colorInD:0,
   alphaInA:7,alphaInB:7,alphaInC:7,alphaInD:0,alphaScale:0};
  const c={...last,colorInB:15,colorScale:0};
  const d={...last,colorInA:15,colorInD:0,
   alphaInA:7,alphaInB:7,alphaInC:7,alphaInD:0,alphaScale:0};
  copy.gxMaterial.tevStages=[a,b,c,d];
  result=compileTev(copy);
  if(!result.program||result.program.length!==4||result.program[3][0]!==0xffe||result.program[3][3]!==8)
   throw Error('Tornado endpoint split changed '+JSON.stringify(result));
  // At stage3, the multiplicand is the complete stage1 interpolation.
  // PICA's buffer update is delayed one stage. Keep stage2's first term
  // in PREVIOUS and retrieve the saved interpolation from PREVIOUS_BUFFER.
  result.program[3][0]=0xfde;
  result={...result,bufferRgb:result.bufferRgb|2,quantizedEndpointApproximation:true};
 }
 if(!result.program||result.bindings?.length!==2||result.projection||result.environmentIndex!==undefined)
  throw Error('Desert tornado direct stages failed '+JSON.stringify(result));
 return result;
}
