import {createHash} from 'node:crypto';

export function compileOasisWater(material:any, context:any) {
 if(context?.course!=='rd_dx_152_0'||context.brresSha256!=='0f2824c7cd05767a121612d6235f34507415eff44e3a17618f30fb3e53fca05b')return null;
 const still=material.name==='water';
 if(!still&&material.name!=='taki')return null;
 const expected=still?'82b508c6a8758175fea616ca8cc30b00b55a423e13d3054ec55e9d58bc06213a':'15381669b56dd5fece8a6d14ac265b5dd4b9c5e54fdbb395f1b4437dc838ff8e';
 if(createHash('sha256').update(JSON.stringify(material)).digest('hex')!==expected)throw Error('Faraway Oasis water material changed: '+material.name);
 const [p,w,b]=material.gxMaterial.tevStages;
 const m=material.texSrts[p.texCoordId].srtMtx;
 const [,c0,c1]=material.colorRegisters;
 const half=(c:any)=>[c.r*.5,c.g*.5,c.b*.5];
 const colour=(rgb:number[],a=0)=>[...rgb,a].reduce((k,v,i)=>k|(Math.round(v*255)<<(i*8)),0)>>>0;
 const args=(x:number,y=0,z=0)=>x|(y<<4)|(z<<8);
 const stage=(rgb:number,alpha:number,rgbFn:number,alphaFn=0,k=0,op=0)=>[rgb,alpha,op,rgbFn,alphaFn,k,0,0];
 // Unit 0 is the camera-projected light. Units 1 and 2 retain independent UVs.
 const stages=still?[
  // GX's half-scale projected RGB is represented by half-scaled endpoints.
  stage(args(14,0,3),args(3,0,14),4,8,colour([.25,.25,.25],material.colorConstants[0].a)),
  stage(args(4,14,14),15,8,0,colour([c0.r,c0.g,c0.b]),1<<4),
  stage(args(15,13),15,2),
  stage(args(15,5),15,1)
 ]:[
  stage(args(3,0),args(3,3),1,1),
  stage(args(4,15),args(15,14),1,1,colour([0,0,0],c0.a/8)),
  stage(args(5,14,15),args(15,14),8,2,colour(half(c1),material.colorRegisters[3].a))
 ];
 return {primaryMap:w.texMap,primaryCoord:w.texCoordId,secondaryMap:b.texMap,secondaryCoord:b.texCoordId,
  reflection:{mode:33,thirdMap:p.texMap,constant:0,add:0,uv:[m[0],m[4],m[12],m[1],m[5],m[13]]},
  vertexColor:half(c0),tevProgram:{bufferRgb:still?1:0,bufferAlpha:0,stages}, warpSecondary:!still};
}
