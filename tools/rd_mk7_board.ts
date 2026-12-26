// Source-pinned MK7/Tour board repairs. These preserve source base, raster,
// authored direct alpha and UV animation. Dropped terms are documented per
// case; rd_line intentionally replaces the misbound grayscale normal map.
import {createHash} from 'node:crypto';
import {compileMaterialTev} from './rd_register_tev.js';
import {compileShipGlideboard} from './rd_ship_glideboard.js';
export function compileMk7Board(material:any,context:any,archive:any){
 const ship=compileShipGlideboard(material,context);if(ship)return ship;
 const pins:Record<string,Record<string,[string,string]>>={
  rd_dx_119_0:{
   rd_cat:['4cbcf61a89d5d8f3a0acf8a9d17f5aea2ebbf390a6a38371c5ba8cfb3a8fa36e','d7adc4f2d157013e7440bb7dbd0bb839e41407573afaed39a212f2ccf5324460'],
   ef_dashboard:['4cbcf61a89d5d8f3a0acf8a9d17f5aea2ebbf390a6a38371c5ba8cfb3a8fa36e','8e7065797e5cdba651675ebaa42313c416cd324707dd9af84c641822a0e568cc'],
   ef_glideboard:['4cbcf61a89d5d8f3a0acf8a9d17f5aea2ebbf390a6a38371c5ba8cfb3a8fa36e','a5e33468a6d26d4ea59b57f6cde1d3bdfd067e0bd25e8f92e848d103040e07a4'],
   rd_line:['4cbcf61a89d5d8f3a0acf8a9d17f5aea2ebbf390a6a38371c5ba8cfb3a8fa36e','32ab7badbe623a87c4d6428b0798d07b3adcff9295b748c007226cd06a861cdf']},
  rd_dx_94_1:{halfpipe:['110d73e2171c1e3c55255ec2162c6477d830f66bbb22e00fe094ae09a0061c0b','eee2ae41840897b267389ba2a235a6cfa5700b2007a3d65d1e78c7ecb0e7581a']},
  rd_dx_117_0:{halfpipe:['c5cc04110e6d83ed75e22a01a2f67187d10394ee1dd6320218bc20780ed679b6','18eea415e1963b69b6b6c4b16a954511114899eac777d3a8d3ea9ea38d097d5c']},
  rd_dx_117_2:{halfpipe:['bfd37057bf2b7aab2b4377a48bb99062b97b0296f09e79cfc958878b869cb878','18eea415e1963b69b6b6c4b16a954511114899eac777d3a8d3ea9ea38d097d5c']},
  rd_dx_171_0:{halfpipe:['9567e52d491116f1ca82dc8f62d50ec5ea684de6f3f7edf9945aed3e7b61f4d3','f708a148ade24c462d334dbb8a69f7e597f7aef6fb617e6ea64a8b44783ec4e1']},
  rd_dx_171_1:{halfpipe:['55bccbb51f4d1c4327661986fa3f1638128e4102e98ce07f8860c4bcaac91e9e','f708a148ade24c462d334dbb8a69f7e597f7aef6fb617e6ea64a8b44783ec4e1']},
  rd_dx_171_2:{halfpipe:['6521a2585015740a5c51de13eaff7cbe3711bcaedfeb9392ddba2f9381b595d6','f708a148ade24c462d334dbb8a69f7e597f7aef6fb617e6ea64a8b44783ec4e1']},
  rd_dx_171_3:{halfpipe:['28a95b58055632fb585024d1a68a6f415de21f73a5a3d6bf72d69b5bbcaec0cf','f708a148ade24c462d334dbb8a69f7e597f7aef6fb617e6ea64a8b44783ec4e1']},
  rd_dx_171_4:{halfpipe:['9567e52d491116f1ca82dc8f62d50ec5ea684de6f3f7edf9945aed3e7b61f4d3','f708a148ade24c462d334dbb8a69f7e597f7aef6fb617e6ea64a8b44783ec4e1']},
  rd_dx_177_1:{ef_halfpipe:['57e2f95d5a7a8aa09797d87c2d93023bf253b55bd64992156ac540f53a9bc348','9860203280fec8e6b5e5361918b22ace6768c92d150fada5a87698343584945e']},
 };
 const pin=pins[context?.course]?.[material.name];if(!pin||context.brresSha256!==pin[0]||createHash('sha256').update(JSON.stringify(material)).digest('hex')!==pin[1])return null;
 if([archive.clr0,archive.pat0].some((clips:any[])=>clips.some((c:any)=>c.matAnimations.some((m:any)=>m.materialName===material.name))))return null;
 const copy=structuredClone(material),mode=material.name;
 if(mode==='rd_cat'||(mode==='halfpipe'||mode==='ef_halfpipe'))copy.gxMaterial.tevStages=copy.gxMaterial.tevStages.slice(0,2);
 for(const s of copy.gxMaterial.tevStages)s.indTexMatrix=0;
 const result=compileMaterialTev(copy,true);
 const expected=mode==='rd_cat'?'[{"map":0,"coord":0},{"map":3,"coord":3}]':(mode==='halfpipe'||mode==='ef_halfpipe')?'[{"map":1,"coord":1},{"map":0,"coord":0}]':mode==='rd_line'?'[{"map":0,"coord":0},{"map":1,"coord":1}]':'[{"map":2,"coord":2},{"map":0,"coord":0}]';
 if(!result.program||JSON.stringify(result.bindings)!==expected||result.projection||result.environmentIndex!==undefined)throw Error('MK7 board compiler contract changed '+mode+': '+JSON.stringify(result));
 return {...result,...(mode==='rd_line'?{primaryTextureName:'rd_line.png'}:{}),policy:mode==='rd_line'?'source-mesh-colour-texture-rebind':mode==='rd_cat'||(mode==='halfpipe'||mode==='ef_halfpipe')?'base-and-arrow-retained-extra-layer-omitted':'source-tev-indirect-warp-omitted'};
}
