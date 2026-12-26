// Compare both routed UVs in independent exporter output to raw BRRES vertices.
import fs from 'node:fs';import {parse} from '../../vendor/noclip/src/rres/brres.js';import ArrayBufferSlice from '../../vendor/noclip/src/ArrayBufferSlice.js';import * as GX from '../../vendor/noclip/src/gx/gx_enum.js';
const data=fs.readFileSync(process.argv[2]);const archive=parse(new ArrayBufferSlice(data.buffer,data.byteOffset,data.byteLength));const doc=JSON.parse(fs.readFileSync(process.argv[3],'utf8'));let checked=0;
for(const model of archive.mdl0){const result=doc.models.find((m:any)=>m.name===model.name);if(!result)continue;
 for(const op of [...model.sceneGraph.drawOpaOps,...model.sceneGraph.drawXluOps]){
  const material=model.materials[op.matId],shape=model.shapes[op.shpId];if(!model.nodes[op.nodeId]?.visible)continue;
  const target=result.shapes.find((s:any)=>s.name===shape.name&&s.material===material.name);if(target?.reflection?.mode!==36)continue;
  const bindings=target.tevProgram.sharedThirdUvBindings;const ld=shape.loadedVertexData,layout=shape.loadedVertexLayout,view=new DataView(ld.vertexBuffers[0]),stride=layout.vertexBufferStrides[0],indices=new Uint16Array(ld.indexData);let n=0;
  for(const draw of ld.draws)for(let i=draw.indexOffset;i<draw.indexOffset+draw.indexCount;i++){
   const vertex=target.vertices[n++],base=indices[i]*stride;
   for(let unit=0;unit<2;unit++){
    const coord=bindings[unit].coord,gen=material.gxMaterial.texGens[coord],attribute=GX.Attr.TEX0+gen.source-GX.TexGenSrc.TEX0,off=layout.vertexAttributeOffsets[attribute];
    let u=off===undefined?0:view.getFloat32(base+off,true),v=off===undefined?0:view.getFloat32(base+off+4,true);if(Number.isNaN(u))u=1;if(Number.isNaN(v))v=1;
    const m=material.texSrts[coord].srtMtx,expected=[m[0]*u+m[4]*v+m[12],1-(m[1]*u+m[5]*v+m[13])];
    for(let j=0;j<2;j++)if(Math.abs(vertex[6+2*unit+j]-expected[j])>1e-6)throw Error(material.name+' UV mismatch '+(n-1));
   }
  }
  if(n!==target.vertices.length)throw Error('vertex count mismatch');console.log(material.name,n,'both raw BRRES UVs and SRT pass');checked++;
 }
}
if(!checked)throw Error('no mode36 shapes');
