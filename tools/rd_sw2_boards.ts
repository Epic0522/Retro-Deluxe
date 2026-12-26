// SW2 feedback scope. Retain direct GX stages and both source SRT bindings.
// Indirect textures remain coordinate inputs in the source, never visible colour.
import {createHash} from 'node:crypto';
import {compileMaterialTev} from './rd_register_tev.js';
type SourcePin={brres:string,materials:Record<string,string>};
const pins:Record<string,SourcePin>={
 "rd_dx_148_0": {
  "brres": "0fb6751e812f861a314a60159c39aead779d12758f248ecc2093a436e6441f63",
  "materials": {
   "cdu_rainbow02": "20874538b42914f9c0da344d1d544b456d5dbae05870f274993c9861b2d3d1f6"
  }
 },
 "rd_dx_149_0": {
  "brres": "39541b13893356c7bce28877fe3090fbb2cb41a09685b0911a5b0da7eeccbaef",
  "materials": {
   "Glider": "f684d9848e769ef9de2548fde2e2078fdf5071f1de7d31c35f0782b2a9ff7df0",
   "boost": "463ca3dd76080ef3e9a8bc32fe540bbc6d98b41f86bd53c3d78efc073a8c10cf"
  }
 },
 "rd_dx_150_0": {
  "brres": "0bf4fef7427d3a2827ae7bf72cffce8278502997c0f4ff4486b56f6990f188f2",
  "materials": {
   "Road_Boost": "d1d9e1b307f27bc3007e024587877e941b61dc41e97b1ccd7843094ecca97116",
   "Road_HalfPipe": "6ca5ecb711ebd4fecd7458b9195d8ea69ad1ef613b2c368437aa3ffde8da6e47"
  }
 },
 "rd_dx_152_0": {
  "brres": "0f2824c7cd05767a121612d6235f34507415eff44e3a17618f30fb3e53fca05b",
  "materials": {
   "boost": "0723e88db944cbb54a1bdf3c04a6dba855ea16a717d2d47cbf36dc1467600111"
  }
 },
 "rd_dx_154_0": {
  "brres": "812173e07fa56d091df25cdafe7d56d7e20a69bcee82b2c013f530b740b70dc3",
  "materials": {
   "Material": "bd46a764ea0025e03a54048269dd58baf586c1bd81b92b0838cb15731d78c5db"
  }
 },
 "rd_dx_157_0": {
  "brres": "e1bef0a61fd36103cd5ace0025d5002df0313843e85e4417b71c97925b8495e6",
  "materials": {
   "boostG": "4c8552421aca4d561c3428768fb61d7441953930cddc161b1f218e938986fc4d",
   "boost": "3ab6c0823ff2a896ec9710ae9e67e9b8355c947987f60af432bc8a44e08e5589",
   "lava3": "6906eb38e95fb668af1d682eb002306381d77d5ba34d3473ef4e12c9761cc4d7",
   "lava": "0912cf3ec0e50b085812196fec62f2fbb7554cde1eb20990a145db5afcd21f49",
   "lava2": "26e3a75dddbc5366764a9247e87f263506e8a70f107b0d61eacad5ffbc102375"
  }
 },
 "rd_dx_158_0": {
  "brres": "2f18b97a2051f3e009f59e3cfa9f8cb54e6a46e2821301fb175a5e9792031e20",
  "materials": {
   "boost": "9d607668b9c8566572b537c9a799a0f036934468517bff6c99ee5895494d069a"
  }
 },
 "rd_dx_159_0": {
  "brres": "e1d48c99cc169ef3030d3571d4099efe6f7b3e8d5f74d71bf59b61c55489af6e",
  "materials": {
   "boost": "d13378c7ca8dfaad724cd237d2bd9a83196eb77151e93cd5587fc2d10412fa6c",
   "glider": "5cec2f3284cb360f80f8321c88453f2da28a3008f26c56ff97617d97b32cedeb",
   "half_pipes": "cb3095f3a3f1175d1264bea93fc26f3eed3dba50565c1af11ea696a967d1ab45"
  }
 }
};
const crownCity:SourcePin={
 "brres": "52c1469cf80768d9b2f9e6e419fb92ccdb4c8f3732c89ae76f5911e5f8fb933c",
 "materials": {
  "boost": "2cd02608cc5681a16b0c4f9cbebb9a6daf2e1438b5160e5aeeebad07c54b1a46",
  "Glider": "1e8a181b9446a9cdc3b268b7a1f98400d3bac22a6a75a7ebe1f411259a2a87f4"
 }
};
const currentPins:Record<string,SourcePin>={
 "rd_dx_149_3": {
  "brres": "af54856779d2881b86df32a88d9c26246fe926adc66f6c046c213f8442e369e7",
  "materials": {
   "boost": "2cd02608cc5681a16b0c4f9cbebb9a6daf2e1438b5160e5aeeebad07c54b1a46",
   "Glider": "1e8a181b9446a9cdc3b268b7a1f98400d3bac22a6a75a7ebe1f411259a2a87f4"
  }
 },
 "rd_dx_149_4": {
  "brres": "23c6fc0b5a6a6dc8b4e00d29b0f2514e891138d332de233602361c16a6ab8bd4",
  "materials": {
   "Glider": "a3782d1257900b66d0b11d8b32996df2d03a17f7300af32ad4abb2a1a408a8d4",
   "boost": "3a0814f5a89a31a0ed12baaa7c4fffec68cf17cad70cca3bc58fc33b93162ee7"
  }
 },
 "rd_dx_159_0": {
  "brres": "ee9831c583db779438c746e7a34542ce93d1b8a37c612c02b2aa2f22d1a4ab41",
  "materials": {
   "blue": "a23c133c0186900d0a49753fc7d60f01d52512da54777d60e1acd248c1c2351a",
   "red": "ca4c609aedd0409cdaeabea8ae1dfc868f40bc1ce84c4c88a44f37c907ad9ad8",
   "rainbow": "55be9709bed4e5983cfc97442467ed6e9ba186a1a8b9fe2b8b718b59dee61b1d",
   "green": "e911a6cfda188d2670eccc8a63e70c099a722b01ceab47fe8eced8a4e697ea23",
   "pink": "2888266fa1679058f31a51819d9c6dea59deac7a3e7e9e533812d0a507079d8c",
   "yellow": "13d8cc0296e020717dde37db07e6d8bb46549be9969b6f6a75bf9071af60fb22",
   "water": "f68a056d858a1c1ce760eee55d98d3d4a2fe2306d8c7dc81f73c124686ca86c1",
   "waterfalls": "220c8e5487658b42405b7b67b1425a8a358220efd14889f493c298504bf85dc1",
   "boost": "23322461530ff88b5d11002b63daacef7f48f6517c517ed255ff8056d97e70f6",
   "glider": "a19896fdd30b21c260348d9e01a374b9ef30fb0380b1bac75c7f1c7d6d768330",
   "half_pipes": "cb3095f3a3f1175d1264bea93fc26f3eed3dba50565c1af11ea696a967d1ab45"
  }
 },
 "rd_dx_204_0": {
  "brres": "522ac798d8861075dd4196cce02e556ab346c9d3cb1083a0ae9058bd17bf81e5",
  "materials": {
   "ef_Blue": "0d02a6d30e7bd742664e2277cd61d9df04ac8d6fffea217cb5b2f5239d8cb66a",
   "ef_red": "3933feaeb4790b8b6ee95d92016c9a2482acfe0b6a4642d8e12f1e887b7b9833",
   "WT_Vtaki": "ce75b0454c4661cb0f912d7c1944d9e6f7a2a059c876897cff289ebf451b85ec"
  }
 },
 "rd_dx_205_0": {
  "brres": "a835e5350b6a2b463cba9393a2750a469d2d473293dd115f1a8950c0aa0bd649",
  "materials": {
   "boost": "3167b199e6e18ce17f222fff000b95bee16e3cbcd06327ed23ad8e57e9f59618",
   "water": "f73d766b17c99d088d760b3d18d321f414e87bb69e5dc3c752381e5544179fda"
  }
 },
 "rd_dx_206_0": {
  "brres": "957d1d6b291d1b177accdb56d589ee09c067b60190e167f624be957fbe50548d",
  "materials": {
   "boost": "b2454c44ad887d1c6d151b8bbd357bc995139b9a42e6baecd1d972c29b88ac50",
   "glider": "0c029659ec6eab4ac6457a048259dbbe01bb798a6cd68121bf721d106140c16c",
   "lava": "4088531d19c6f45e4a00b43b90f0e200d2a245511c8021e59430f4f60f7b2754",
   "lavafalls": "35057f0474c284c50aff5d23642d87708784469af4e1a51bf9cdd4fae86677c0"
  }
 },
 "rd_dx_207_0": {
  "brres": "942169f0564ee4b18ccf7bd2089f064c52ddd98c0b9a053bdfc8db65ae9fc9cb",
  "materials": {
   "boost": "358a43ef364f3b9a01c98381579264c5f2a1fb3294066e2ce8d7744bf17e951c",
   "glider": "3dd90ba361ab9d747adbbb36a06c344cecf3e17d343d1ddf7a1af90dface837d",
   "water": "e76a54b79bfece74d7aa9e6c3add410f5d1c230f6ddd10029d51ed58be48f131",
   "glider2": "44c48940421dec2196d0c73a3d2332c14b5f9fbec06cd56e74810fc6843b4351"
  }
 },
 "rd_dx_208_0": {
  "brres": "8761a207aadb3ef2a9bef2d3766b622c6b966b23c0de8baa564bb4d6ca7c8de2",
  "materials": {
   "Dash": "d1e4c0dfb43230ed3066bb22f30da21da4a5af50c70cd21aedf4c9a7c5b69d14"
  }
 },
 "rd_dx_208_1": {
  "brres": "2999da8e8984dce6f909cbd4a2ea4a76078f8f800f6646e277c331f0d76fa177",
  "materials": {
   "Dash": "d1e4c0dfb43230ed3066bb22f30da21da4a5af50c70cd21aedf4c9a7c5b69d14"
  }
 },
 "rd_dx_158_0": {
  "brres": "3ad29024b1451ade9c1c8d447358df3ef74a35a73e697e4fa9090ceeb30c1a5e",
  "materials": {
   "boost": "fde7e0c87b11b3267cb00b5d7e3ca0c80b1fbf78e072e5e68564a01a84eefdee"
  }
 },
 "rd_dx_149_0":crownCity,
 "rd_dx_149_1":crownCity,
 "rd_dx_149_2":crownCity
};
const rainbowRoad=new Set(["blue","red","rainbow","green","pink","yellow"]);

export function compileSw2Layers(material:any,context:any,archive:any){
 const latest=currentPins[context?.course];
 const pin=latest?.brres===context?.brresSha256&&latest?latest:pins[context?.course]??latest;
 const expected=pin?.materials[material.name];
 if(!expected)return null;
 if(context.brresSha256!==pin.brres||createHash('sha256').update(JSON.stringify(material)).digest('hex')!==expected)
  throw Error('SW2 material source changed '+material.name);
 if([archive.clr0,archive.pat0].some((clips:any[])=>clips.some(c=>c.matAnimations.some((m:any)=>m.materialName===material.name))))
  throw Error('Unexpected SW2 colour/texture animation '+material.name);
 const copy=structuredClone(material);
 for(const stage of copy.gxMaterial.tevStages)stage.indTexMatrix=0;
 let alphaComparisonPending=false;
 if(material.name==='lava2'){
  // Preserve the preceding port's vertex coverage while repairing RGB.
  // GX A8_GT needs a separate fragment comparison implementation.
  Object.assign(copy.gxMaterial.tevStages[0],{alphaOp:0,alphaBias:0,alphaScale:0,
   alphaInA:7,alphaInB:7,alphaInC:7,alphaInD:5});
  Object.assign(copy.gxMaterial.tevStages[1],{alphaInA:7,alphaInB:7,alphaInC:7,alphaInD:0});
  alphaComparisonPending=true;
 }
 if(material.name==='half_pipes'){
  // Reuse the delivered MK7 two-layer path. The independently animated
  // third mask requires a third coordinate stream and stays explicit.
  copy.gxMaterial.tevStages=copy.gxMaterial.tevStages.slice(0,2);
 }
 const newestRainbow=pin===currentPins.rd_dx_159_0;
 if(newestRainbow&&rainbowRoad.has(material.name)){
  // In the authored road, the static mask and emission share a mesh UV,
  // while the colored base has its own 300-frame scroll.
  const stages=copy.gxMaterial.tevStages;
  const [emission,mask]=material.gxMaterial.texGens;
  const srt0=archive.srt0.flatMap((clip:any)=>clip.matAnimations.filter((m:any)=>m.materialName===material.name));
  const equivalent=JSON.stringify({...emission,postMatrix:mask.postMatrix})===JSON.stringify(mask)&&
   JSON.stringify(material.texSrts[0])===JSON.stringify(material.texSrts[1])&&
   srt0.every((track:any)=>!track.texAnimations[0]&&!track.texAnimations[1]);
  if(!equivalent||stages.length!==3||stages[2].texMap!==0||stages[2].texCoordId!==0)
   throw new Error('SW2 Rainbow road mask/emission coordinate changed: '+material.name);
  stages[2].texCoordId=1;
 }
 if(newestRainbow&&material.name==='water'){
  // The authored layer is K0*(1-T) + C1*T + T. The intermediate
  // nonnegative terms can saturate early without altering final saturation.
  const [stage]=copy.gxMaterial.tevStages;
  const passAlpha={alphaInA:7,alphaInB:7,alphaInC:7,alphaInD:0};
  copy.gxMaterial.tevStages=[
   {...stage,colorInB:15,colorInD:15},
   {...stage,...passAlpha,colorInA:15,colorInD:0},
   {...stage,...passAlpha,colorInA:15,colorInB:0,colorInC:12,colorInD:8}
  ];
 }
 const result=compileMaterialTev(copy,true);
 if(!result.program||result.projection||result.environmentIndex!==undefined||
    result.thirdCoordSource!==undefined&&(!newestRainbow||!rainbowRoad.has(material.name)||result.thirdCoordSource!==1))
  throw Error('SW2 layer compiler failed '+material.name+': '+JSON.stringify(result));
 const indirect=material.gxMaterial.tevStages.some((stage:any)=>stage.indTexMatrix);
 return {...result,alphaComparisonPending,
  policy:'direct colour layers and source SRT retained'+(indirect?'; indirect UV warp pending':'')+
   (alphaComparisonPending?'; lava2 GX alpha comparison retains previous vertex coverage':'')+
   (material.name==='half_pipes'?'; independent third mask pending':'')};
}


// Starview's finish approach uses the stock Aurora deformation with its own
// dash material. Keep each visible source layer on its authored SRT track.
export function compileStarviewAuroraBoard(material: any, archive: any, brresSha256: string) {
 if (brresSha256 !== '34dfbda72f1073ed614e562c066bb4b5efb1a236cd5652367f8a2190b09ada80' ||
     material.name !== 'ef_dushBoard') return null;
 const copy=structuredClone(material);
 for (const stage of copy.gxMaterial.tevStages) stage.indTexMatrix=0;
 const result=compileMaterialTev(copy,true);
 const [arrow,base]=result.bindings??[];
 const loop=archive.srt0.find((clip: any)=>clip.name==='aurora');
 if (!result.program || result.projection || result.environmentIndex!==undefined ||
     result.bindings.length!==2 || arrow.map!==0 || arrow.coord!==0 ||
     base.map!==2 || base.coord!==2 || loop?.duration!==200 || !loop.loopMode ||
     !loop.matAnimations.some((track: any)=>track.materialName===material.name &&
         track.texAnimations[0]?.translationS && track.texAnimations[2]?.translationT))
  throw Error('Starview Aurora dash material or SRT changed');
 return result;
}
