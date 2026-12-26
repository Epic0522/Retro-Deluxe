// Compose the two static source camera-projected contributions into one
// screen-space RGB texture. The runtime still projects it with the camera.
// Per-fragment indirect displacement and finite-resolution filtering remain
// approximations; this does not touch the BRRES or any other course.
import {compile1191Road} from './rd_1191_road.js';
type Decoded={w:number,h:number,rgba:Float32Array};
export function make1191ProjectedTexture(archive:any,context:any,decode:(name:string)=>Decoded|undefined){
 if(context?.course!=='rd_dx_119_1'||context.brresSha256!=='db30962e29c11d70e6ba70650a5b149d9e9a362335ad866dcecd24ef3ed391e9')return null;
 const materials=archive.mdl0.flatMap((m:any)=>m.materials),names=['rd_pipe.001','rd_road02.001','rd_road02.001#1'];
 const refs=materials.filter((m:any)=>m.samplers.some((s:any)=>s.name==='Texture_14_CMP'));
 if(refs.length!==3||names.some(n=>!refs.some((m:any)=>m.name===n&&compile1191Road(m,context,archive))))throw new Error('1191 projected source/material pin mismatch');
 const material=refs[0],a=decode('Texture_14_CMP'),b=decode('killer_light');
 if(!a||!b||a.w!==256||a.h!==256||b.w!==64||b.h!==64)throw new Error('1191 projected source textures differ');
 const size=256,linear=new Uint8Array(size*size*4),rgbWeight=material.colorRegisters[1].a;
 function sample(image:Decoded,s:number,t:number,ws:number,wt:number){
  const x=s*image.w-.5,y=t*image.h-.5,x0=Math.floor(x),y0=Math.floor(y),fx=x-x0,fy=y-y0;
  function wrap(i:number,n:number,mode:number){if(mode===1)return ((i%n)+n)%n;if(mode===2){let q=((i%(2*n))+2*n)%(2*n);return q<n?q:2*n-1-q;}return Math.max(0,Math.min(n-1,i));}
  const get=(ix:number,iy:number,c:number)=>image.rgba[(wrap(iy,image.h,wt)*image.w+wrap(ix,image.w,ws))*4+c];
  return [0,1,2,3].map(c=>(get(x0,y0,c)*(1-fx)+get(x0+1,y0,c)*fx)*(1-fy)+(get(x0,y0+1,c)*(1-fx)+get(x0+1,y0+1,c)*fx)*fy);
 }
 const A=material.texSrts[2].srtMtx,B=material.texSrts[3].srtMtx,sa=material.samplers[2],sb=material.samplers[3];
 for(let y=0;y<size;y++)for(let x=0;x<size;x++){
  const u=(x+.5)/size,v=(y+.5)/size;
  const aa=sample(a,A[0]*u+A[4]*v+A[12],A[1]*u+A[5]*v+A[13],sa.wrapS,sa.wrapT);
  const bb=sample(b,B[0]*u+B[4]*v+B[12],B[1]*u+B[5]*v+B[13],sb.wrapS,sb.wrapT);
  const o=(y*size+x)*4;for(let c=0;c<3;c++)linear[o+c]=Math.round(255*Math.min(1,Math.max(0,aa[c]*aa[3]+bb[c]*rgbWeight)));linear[o+3]=255;
 }
 // GX RGBA8 4x4 tiles: first AR pairs, then GB pairs.
 const bytes=Buffer.alloc(size*size*4);
 for(let by=0;by<size;by+=4)for(let bx=0;bx<size;bx+=4){const block=((by/4)*(size/4)+bx/4)*64;
  for(let y=0;y<4;y++)for(let x=0;x<4;x++){const i=(y*4+x)*2,o=((by+y)*size+bx+x)*4;
   bytes[block+i]=linear[o+3];bytes[block+i+1]=linear[o];bytes[block+32+i]=linear[o+1];bytes[block+32+i+1]=linear[o+2];}}
 return {name:'Texture_14_CMP',bytes,width:size,height:size,format:6,paletteFormat:null};
}
