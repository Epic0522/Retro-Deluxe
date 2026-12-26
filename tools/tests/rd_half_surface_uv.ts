// Independent BRRES vertex/texgen check for the two static output UVs.
import fs from 'node:fs';
import {parse} from '../../vendor/noclip/src/rres/brres.js';
import ArrayBufferSlice from '../../vendor/noclip/src/ArrayBufferSlice.js';
import * as GX from '../../vendor/noclip/src/gx/gx_enum.js';
const data=fs.readFileSync(process.argv[2]);const archive=parse(new ArrayBufferSlice(data.buffer,data.byteOffset,data.byteLength));
const doc=JSON.parse(fs.readFileSync(process.argv[3],'utf8'));const names=new Set(['mr_cliff','mr_roadA','mr_grass']);let total=0;
for(const model of archive.mdl0){
 const result=doc.models.find((m:any)=>m.name===model.name);if(!result)continue;
 const draws=[...model.sceneGraph.drawOpaOps,...model.sceneGraph.drawXluOps];
 for(const op of draws){
  const material=model.materials[op.matId],shape=model.shapes[op.shpId];if(!names.has(material.name)||!model.nodes[op.nodeId]?.visible)continue;
  const target=result.shapes.find((s:any)=>s.name===shape.name&&s.material===material.name);if(!target)throw Error('missing exported shape');
  const loaded=shape.loadedVertexData,layout=shape.loadedVertexLayout,view=new DataView(loaded.vertexBuffers[0]),stride=layout.vertexBufferStrides[0],indices=new Uint16Array(loaded.indexData);
  let n=0;
  for(const draw of loaded.draws)for(let i=draw.indexOffset;i<draw.indexOffset+draw.indexCount;i++){
   const vertex=target.vertices[n++],base=indices[i]*stride;
   for(const [unit,coord] of [[0,1],[1,0]]){
    const gen=material.gxMaterial.texGens[coord],attribute=GX.Attr.TEX0+gen.source-GX.TexGenSrc.TEX0,off=layout.vertexAttributeOffsets[attribute];
    let u=off===undefined?0:view.getFloat32(base+off,true),v=off===undefined?0:view.getFloat32(base+off+4,true);
    if(Number.isNaN(u))u=1;if(Number.isNaN(v))v=1;const m=material.texSrts[coord].srtMtx;
    const expected=[m[0]*u+m[4]*v+m[12],1-(m[1]*u+m[5]*v+m[13])];
    for(let j=0;j<2;j++)if(Math.abs(vertex[6+2*unit+j]-expected[j])>1e-6)throw Error(material.name+' UV mismatch vertex '+(n-1));
   }
  }
  if(n!==target.vertices.length)throw Error('vertex count mismatch');console.log(material.name,n,'both raw BRRES UVs + static SRT pass');total++;
 }
}
if(total!==3)throw Error('expected three static shapes');
