// Direct GX layers for the independently published Optimized course inputs.
const sources:Record<string,{hash:string, names:string[]}> = {
 rd_dx_125_2:{hash:'c150c04ee1fdff83a0f990df403a8dce75909513321ac5c262f97e0784c1edcf',names:['pocha']},
 rd_dx_144_2:{hash:'d24602bff8445af8af087fc65475d1a26717530678b9e5213fd9e457d05dd8b3',names:['pocha']},
 rd_dx_150_1:{hash:'a3986f43215c114badbaddddcb667f60e00bccf76154c440e3d4129153e8ff76',names:['half_pipes']},
 rd_dx_121_1:{hash:'add2eea5814ce42369cb8c581cefa317f6ca78da43e9c59dcaf9e1dfd5b70d5e',names:['Water_OUT.001','Water_In.001']},
 rd_dx_128_1:{hash:'e265a9262c69ea532af25a5fe8e9db364448402ab79078dec41084c7f4dfb050',names:['Water']},
 rd_dx_131_2:{hash:'71f40aa2dc203b80734119ec1524d011943689acb44865dc581a57ff37be6c42',names:['WT_river03']},
};
const [raster, tex0, tex1, tex2, buffered, constant, previous] = [0, 3, 4, 5, 13, 14, 15];
const [replace, multiply, add, interpolate, multiplyAdd] = [0, 1, 2, 4, 8];
const inputs = (a:number, b=0, c=0) => a | (b << 4) | (c << 8);
const color = (rgb:number[]) => rgb.reduce((value, channel, index) =>
    value | (Math.round(channel * 255) << (8 * index)), 0) >>> 0;
const row = (rgb:number, alpha:number, rgbOp:number, alphaOp=replace,
             k=0, operands=0, scale=0) => [rgb, alpha, operands, rgbOp, alphaOp, k, scale, 0];
const binding = (a:any,b:any) => ({primaryMap:a.texMap,primaryCoord:a.texCoordId,
 secondaryMap:b.texMap,secondaryCoord:b.texCoordId});
const third = (t:any) => ({mode:36,thirdMap:t.texMap,thirdCoord:t.texCoordId,constant:0,add:2,uv:[1,0,0,0,1,0]});
const rgb = (value:any) => [value.r,value.g,value.b];
const projectedTexture = (t:any,material:any) => {
 const m=material.texSrts[t.texCoordId].srtMtx;
 return {mode:33,thirdMap:t.texMap,constant:0,add:0,uv:[m[0],m[4],m[12],m[1],m[5],m[13]]};
};

export function compileOptimizedCourseMaterial(material:any, context:any, archive:any) {
 const source=sources[context?.course];
 if(!source?.names.includes(material.name))return null;
 if (context.brresSha256 !== source.hash)
  throw new Error('Optimized material source changed: '+context.course+' '+material.name);

 const [a,b,c] = material.gxMaterial.tevStages;
 const [, c0, c1, c2] = material.colorRegisters;
 const indirectPending='; indirect coordinate warp pending';
 const suffix='; indirect warp interpolated on the 3DS mesh';
 if (material.name==='pocha') {
  // The projected glow lerps from C0 to white. The warped wave adds
  // lerp(C0,C2,wave). GX then multiplies the entire sum by the baked light.
  const waveDelta = rgb(c2).map((value, i) => value - rgb(c0)[i]);
  return {
   ...binding(b,c), reflection:projectedTexture(a,material),
   vertexColor: rgb(c0), warpMesh:true, warpSecondary: false,
   tevProgram: {bufferRgb:0, bufferAlpha:0, stages:[
    row(inputs(constant,raster,tex0),inputs(tex0,raster),interpolate,multiply,0xffffffff),
    row(inputs(tex1,constant,previous),previous,multiplyAdd,replace,color(waveDelta)),
    row(inputs(previous,raster),previous,add),
    row(inputs(previous,tex2),previous,multiply),
   ]},
   policy: 'projected glow and baked light restored'+suffix,
  };
 }

 if(context.course==='rd_dx_128_1'){
  // L=T3*raster. The next GX stage adds L to lerp(C1,L,wave).
  // The last stage adds the camera-projected alpha times the water tint.
  return {...binding(b,a),reflection:projectedTexture(c,material),vertexColor:undefined,
   tevProgram:{bufferRgb:1,bufferAlpha:0,stages:[
    row(inputs(tex2,raster),inputs(tex2,raster),multiply,multiply),
    row(inputs(previous,constant,tex1),previous,interpolate,replace,color(rgb(c1))),
    row(inputs(previous,buffered),previous,add),
    row(inputs(tex0,constant,previous),previous,multiplyAdd,replace,color(rgb(c0)),2)
   ]},policy:'baked light, animated wave and projected glow restored'+indirectPending};
 }
 if(context.course==='rd_dx_131_2'){
  return {...binding(a,b),reflection:null,vertexColor:undefined,
   tevProgram:{bufferRgb:0,bufferAlpha:0,stages:[
    row(inputs(tex0,raster),inputs(tex0,raster),multiply,multiply),
    row(inputs(tex1,previous,constant),previous,multiplyAdd,replace,color(rgb(material.colorConstants[0]))),
   ]},policy:'two river layers and source blend restored'+indirectPending};
 }
 const track = archive.srt0.flatMap((clip:any) =>
     clip.matAnimations.filter((entry:any) => entry.materialName === material.name));
 if(context.course==='rd_dx_121_1'){
  // Caustics and wave scroll independently. Keep the static first UV as
  // the third input to preserve both source colour and transparent water.
  if(track[0]?.texAnimations[a.texCoordId])throw new Error('Water Park static sampler changed');
  const tint=color(rgb(c1));
  return {...binding(b,c),reflection:third(a),vertexColor:undefined,
   tevProgram:{bufferRgb:0,bufferAlpha:0,stages:[
    row(inputs(tex2,constant),inputs(tex2,raster),multiply,multiply,tint),
    row(inputs(tex0,constant,previous),inputs(tex0,raster,previous),multiplyAdd,multiplyAdd,tint,0,1),
    row(inputs(tex1,constant,previous),inputs(tex1,raster,previous),multiplyAdd,multiplyAdd,tint),
   ]},policy:'water tint, caustics, waves and alpha mix restored'+indirectPending};
 }
 // Course SRT selection uses the first matching clip, as for the two
 // ordinary coordinate streams.
 if (track[0]?.texAnimations[c.texCoordId])
  throw new Error('Optimized halfpipe mask now needs a third animation track');
 // Arrow and blue base retain separate SRTs. The static third UV applies
 // the smooth_halfpipe alpha to the blend with the original cyan register.
 return {
  ...binding(a,b),reflection:third(c),vertexColor:undefined,
  tevProgram: {bufferRgb:0, bufferAlpha:0, stages:[
   row(inputs(tex0,constant),inputs(tex0,raster),multiply,multiply,color([.5,.5,.5])),
   row(inputs(tex1,previous),inputs(tex1,previous),add,add),
   row(inputs(constant,previous,tex2),previous,interpolate,replace,color(rgb(c1)),2<<8,1),
  ]},
  policy: 'blue base, scroll and independent mask restored'+indirectPending,
 };
}
