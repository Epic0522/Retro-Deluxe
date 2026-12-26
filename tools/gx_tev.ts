// Compile bounded GX TEV chains to PICA combiners. Both colour and alpha
// retain each authored intermediate clamp. Unsupported chains stay explicit.
type Value = {source:number, operand:number, fixed?:number[], parameter?:string};
type Equation = {func:number, values:Value[], scale:number, afterAdd?:Value, afterScale?:number};
const same=(a:Value,b:Value)=>JSON.stringify(a)===JSON.stringify(b);
const scalar=(v:number):Value=>({source:14,operand:0,fixed:[v,v,v,v]});
const is=(v:Value,n:number)=>!v.parameter&&!!v.fixed&&v.fixed.every(x=>x===n);
const previous=(alpha:boolean):Value=>({source:15,operand:alpha?2:0});

function konst(material:any,selector:number,alpha:boolean){
 if(selector<=7)return Array(4).fill((8-selector)/8);
 const c=material.colorConstants[(selector-12)%4],v=[c.r,c.g,c.b,c.a];
 if(!alpha&&selector<=15)return v;
 const component=alpha&&selector<=15?3:Math.floor((selector-16)/4);
 return Array(4).fill(v[component]);
}

function equation(values:Value[],scale:number):Equation|null{
 const [a,b,c,d]=values;
 const replace=(v:Value)=>({func:0,values:[v],scale});
 const sum=(x:Value,y:Value)=>is(y,0)?replace(x):is(x,0)?replace(y):{func:2,values:[x,y],scale};
 if(same(a,b)||is(c,0))return sum(a,d);
 if(is(c,1))return sum(b,d);
 if(is(a,0)){
  if(is(b,0))return replace(d);
  return {func:is(d,0)?1:8,values:is(d,0)?[b,c]:[b,c,d],scale};
 }
 if(is(b,0)){
  const inverse={...c,operand:c.operand^1,fixed:c.fixed?.map(v=>1-v)};
  // A fixed complement is represented directly, without applying invert twice.
  if(inverse.fixed)inverse.operand=c.operand;
  return {func:is(d,0)?1:8,values:is(d,0)?[a,inverse]:[a,inverse,d],scale};
 }
 if(is(d,0))return {func:4,values:[b,a,c],scale};
 return {func:4,values:[b,a,c],scale:0,afterAdd:d,afterScale:scale};
}

function bounded(e:Equation){
 // Inputs are normalized. These operations cannot exceed one before scaling.
 return !e.afterAdd&&[0,1,4].includes(e.func)&&e.scale===0;
}

function pack(rgb:Equation,alpha:Equation){
 const constants=rgb.values.filter(v=>v.fixed).map(v=>v.fixed!.slice(0,3));
 // Reserve RGB for a coloured endpoint before allocating scalar constants
 // such as white. Scalars can use a constant channel independently.
 let color=constants.find(v=>v.some(x=>x!==v[0]))??constants.find(v=>v[0]!==0&&v[0]!==1)??constants[0];
 let opacity:number|undefined;
 const component=(value:number,alpha:boolean)=>{
  if(!color)return undefined;
  for(let i=0;i<3;++i){
   if(Math.abs(color[i]-value)<1e-9)return {source:14,operand:alpha?2+i*2:4+i*4};
   if(Math.abs(1-color[i]-value)<1e-9)return {source:14,operand:alpha?3+i*2:5+i*4};
  }
  return undefined;
 };
 const encode=(v:Value,isAlpha:boolean)=>{
  if(!v.fixed)return {source:v.source,operand:isAlpha&&v.operand>=2?v.operand-2:v.operand};
  if(v.fixed.some(x=>!Number.isFinite(x)||x<0||x>1))throw new Error('signed TEV constant');
  if(isAlpha){
   const value=v.fixed[3];
   if(opacity!==undefined&&opacity!==value){
    const channel=component(value,true);if(channel)return channel;
    if(Math.abs(1-opacity-value)<1e-9)return {source:14,operand:1};
    throw new Error('multiple alpha constants');
   }
   opacity=value;return {source:14,operand:0};
  }
  const value=v.fixed.slice(0,3);
  if(!color||color.every((x,i)=>x===value[i])){color=value;return {source:14,operand:0};}
  if(color&&color.every((x,i)=>Math.abs(1-x-value[i])<1e-9))return {source:14,operand:1};
  if(value.every(x=>x===value[0])){
   const channel=component(value[0],false);if(channel)return channel;
   if(opacity===undefined||opacity===value[0]){opacity=value[0];return {source:14,operand:2};}
   if(Math.abs(1-opacity-value[0])<1e-9)return {source:14,operand:3};
  }
  throw new Error('multiple RGB constants');
 };
 // Allocate alpha first so a colour scalar never steals an authored alpha.
 const av=alpha.values.map(v=>encode(v,true)),rv=rgb.values.map(v=>encode(v,false));
 const sources=(values:any[])=>values.reduce((word,v,i)=>word|(v.source<<(i*4)),0);
 const operands=(values:any[])=>values.reduce((word,v,i)=>word|(v.operand<<(i*4)),0);
 const channels=[...(color??[1,1,1]),opacity??1];
 const constant=channels.reduce((word,v,i)=>word|(Math.round(v*255)<<(i*8)),0)>>>0;
 return [sources(rv),sources(av),operands(rv)|(operands(av)<<12),rgb.func,alpha.func,constant,rgb.scale,alpha.scale];
}

export function compileTev(material:any){
 const stages=material.gxMaterial.tevStages,bindings:{map:number,coord:number}[]=[];
 if(!stages.length)return {reason:'empty TEV chain'};
 let projectedIndex=-1,environmentIndex=-1;
 const binding=(stage:any)=>{
  const gen=material.gxMaterial.texGens[stage.texCoordId],sampler=material.samplers[stage.texMap];
  if(!gen||!sampler)throw new Error('invalid texture binding');
  if(sampler.name==='lm_0'||sampler.name==='lm_1')throw new Error('generated light texture');
  const key={map:stage.texMap,coord:stage.texCoordId};let index=bindings.findIndex(b=>b.map===key.map&&b.coord===key.coord);
  if(index<0){index=bindings.length;bindings.push(key);}
  if(index>2)throw new Error('more than three sampled coordinates');
  const srt=material.texSrts[stage.texCoordId];
  const projected=gen.source===0&&gen.type===0&&!gen.normalize&&srt?.mapMode===2&&[-1,0].includes(srt.refCamera)&&
   Array.from({length:16},(_,i)=>srt.effectMtx?.[i]).every((v,i)=>v===(i%5===0?1:0));
  if(projected){
   if(projectedIndex>=0&&projectedIndex!==index)throw new Error('multiple projected coordinates');
   projectedIndex=index;
  }else if(gen.source===1){
   // Renderer EnvCamera normalizes view-space normal and applies one SRT.
   // Nonidentity effect or a different generator needs a separate mapping.
   const identity=Array.from({length:16},(_,i)=>srt?.effectMtx?.[i]).every((v,i)=>v===(i%5===0?1:0));
   if(gen.type!==0||!gen.normalize||gen.matrix!==30+stage.texCoordId*3||gen.postMatrix!==64+stage.texCoordId*3||srt?.mapMode!==1||![-1,0].includes(srt.refCamera)||!identity)throw new Error('unsupported normal coordinate transform');
   if(environmentIndex>=0&&environmentIndex!==index)throw new Error('multiple normal coordinates');
   environmentIndex=index;
  }else if(!(gen.source>=4&&gen.source<=11))throw new Error('texture coordinate generator');
  return 3+index;
 };
 const animated=(value:Value,key:string,channel:string):Value=>{
  const list=material.animatedTevInputs??[];
  const changed=list.includes(key)||list.includes(key+'.'+channel)||
   (channel==='rgb'&&['r','g','b'].some(c=>list.includes(key+'.'+c)))||
   (['r','g','b'].includes(channel)&&list.includes(key+'.rgb'));
  return changed?{...value,parameter:key+'.'+channel}:value;
 };
 const constant=(stage:any,alpha:boolean):Value=>{
  const selector=alpha?stage.konstAlphaSel:stage.konstColorSel;
  const value={source:14,operand:0,fixed:konst(material,selector,alpha)};
  const channel=selector<16?(alpha?'a':'rgb'):['r','g','b','a'][Math.floor((selector-16)/4)];
  return selector>=12?animated(value,'K'+((selector-12)%4),channel):value;
 };
 const argument=(stage:any,arg:number,alpha:boolean,first:boolean):Value=>{
  if(alpha){
   if(arg===7)return scalar(0);
   if(arg===6)return constant(stage,true);
   if(arg===5)return stage.channelId===7?scalar(0):{source:0,operand:2};
   if(arg===4)return {source:binding(stage),operand:2};
   if(arg===0&&!first)return previous(true);
   const c=material.colorRegisters[arg];return animated(scalar(c.a),'R'+arg,'a');
  }
  if(arg===15)return scalar(0);
  if(arg===12)return scalar(1);
  if(arg===13)return scalar(.5);
  if(arg===14)return constant(stage,false);
  if(arg===10||arg===11)return stage.channelId===7?scalar(0):{source:0,operand:arg===11?2:0};
  if(arg===8||arg===9)return {source:binding(stage),operand:arg===9?2:0};
  if(arg<=1&&!first)return previous(!!arg);
  const c=material.colorRegisters[Math.floor(arg/2)];
  return animated(arg&1?scalar(c.a):{source:14,operand:0,fixed:[c.r,c.g,c.b,c.a]},'R'+Math.floor(arg/2),arg&1?'a':'rgb');
 };
 try{
  const program:number[][]=[];
  let bufferRgb=0,bufferAlpha=0;
  for(let i=0;i<stages.length;++i){
   const stage=stages[i];
   if(stage.colorOp!==0||stage.alphaOp!==0||stage.alphaBias||stage.colorRegId||stage.alphaRegId)throw new Error('TEV operation or register');
   // GX ignores a matrix selector whose indirect stage is not present.
   // Coordinate wrapping and accumulation remain active independently.
   if(stage.indTexWrapS||stage.indTexWrapT||stage.indTexAddPrev)throw new Error('indirect coordinate wrap or accumulation');
   if(stage.indTexMatrix&&stage.indTexStage<material.gxMaterial.indTexStages.length)throw new Error('indirect texture matrix');
   if([stage.texSwapTable,stage.rasSwapTable].some(table=>table.some((v:number,i:number)=>v!==i)))throw new Error('swapped components');
   if([stage.colorInA,stage.colorInB,stage.colorInC,stage.colorInD].some(v=>v===10||v===11)||
      [stage.alphaInA,stage.alphaInB,stage.alphaInC,stage.alphaInD].includes(5)){
    if(stage.channelId!==0&&stage.channelId!==7)throw new Error('raster channel');
   }
   // GX applies TevOverflow to A/B/C, including literal and register constants;
   // D is deliberately excluded. Preserve that byte before PICA packs constants.
   const inputs=(alpha:boolean)=>['A','B','C','D'].map((c,index)=>{
    const v=argument(stage,stage[(alpha?'alphaIn':'colorIn')+c],alpha,i===0);
    return index<3&&v.fixed?{...v,fixed:v.fixed.map(x=>(Math.trunc(x*255)&255)/255)}:v;
   });
   let color=equation(inputs(false),stage.colorBias?0:Math.min(stage.colorScale,2));
   let alpha=equation(inputs(true),Math.min(stage.alphaScale,2));
   if(!color||!alpha)throw new Error('four-term TEV sum');
   // A normalized operation can be clamped before adding the GX bias
   // without losing range. Apply the authored scale only after that bias.
   if(stage.colorBias&&(![1,2].includes(stage.colorBias)||!stage.colorClamp||!bounded(color)))throw new Error('unbounded biased intermediate');
   if(!stage.colorClamp&&!bounded(color)||!stage.alphaClamp&&!bounded(alpha))throw new Error('unclamped intermediate');
   // (x+y)/2 stays in range even when x+y does not. Split this sum
   // into x/2 followed by y/2 + x/2 to avoid an early PICA clamp.
   const halfSum=(eq:Equation,enabled:boolean)=>enabled&&eq.func===2&&!eq.afterAdd;
   const colorHalfSum=halfSum(color,stage.colorScale===3),alphaHalfSum=halfSum(alpha,stage.alphaScale===3);
   if(stage.colorScale===3&&!colorHalfSum&&!bounded({...color,scale:0})||stage.alphaScale===3&&!alphaHalfSum&&!bounded({...alpha,scale:0}))throw new Error('half-scale intermediate');
   if((colorHalfSum||alphaHalfSum)&&(stage.colorBias||color.afterAdd||alpha.afterAdd))throw new Error('half-scale combined intermediate');
   const colorHalfSecond=colorHalfSum?color.values[1]:undefined,alphaHalfSecond=alphaHalfSum?alpha.values[1]:undefined;
   if(colorHalfSum)color={func:1,values:[color.values[0],scalar(.5)],scale:0};
   if(alphaHalfSum)alpha={func:1,values:[alpha.values[0],scalar(.5)],scale:0};
   if(stage.colorScale===3)color.scale=0;
   if(stage.alphaScale===3)alpha.scale=0;
   const firstStage=program.length;
   program.push(pack(color,alpha));
   if(stage.colorBias){
    program.push(pack({func:3,values:[previous(false),scalar(stage.colorBias===1?1:0)],
      scale:stage.colorScale===3?0:stage.colorScale},
     {func:0,values:[previous(true)],scale:0}));
   }
   if(color.afterAdd||alpha.afterAdd){
    const finish=(eq:Equation,isAlpha:boolean):Equation=>{
     if(!eq.afterAdd)return {func:0,values:[previous(isAlpha)],scale:0};
     let value=eq.afterAdd;
     if(value.source===15){
      if(firstStage===0)throw new Error('uninitialized TEV buffer');
      if(isAlpha||value.operand===2)bufferAlpha|=1<<(firstStage-1);
      else bufferRgb|=1<<(firstStage-1);
      value={...value,source:13};
     }
     return {func:2,values:[previous(isAlpha),value],scale:eq.afterScale??0};
    };
    program.push(pack(finish(color,false),finish(alpha,true)));
   }
   if(stage.colorScale===3||stage.alphaScale===3){
    const half=(isAlpha:boolean,enabled:boolean,second?:Value):Equation=>{
     if(second?.source===15){
      if(firstStage===0)throw new Error('uninitialized TEV buffer');
      if(isAlpha||second.operand===2)bufferAlpha|=1<<(firstStage-1);
      else bufferRgb|=1<<(firstStage-1);
      second={...second,source:13};
     }
     return second?{func:8,values:[second,scalar(.5),previous(isAlpha)],scale:0}:
      {func:enabled?1:0,values:enabled?[previous(isAlpha),scalar(.5)]:[previous(isAlpha)],scale:0};
    };
    program.push(pack(half(false,stage.colorScale===3,colorHalfSecond),half(true,stage.alphaScale===3,alphaHalfSecond)));
   }
   if(program.length>5)throw new Error('more than five PICA stages');
  }
  let thirdCoordSource:number|undefined;
  if(bindings.length===3){
   if(projectedIndex>=0||environmentIndex>=0)throw new Error('third coordinate conflicts with projection or normal');
   const coord=bindings[2].coord, gen=material.gxMaterial.texGens[coord];
   const source=bindings.slice(0,2).findIndex(b=>b.coord===coord);
   if(source<0||gen.source<4||gen.source>11)throw new Error('independent third coordinate');
   thirdCoordSource=source;
  }
  if(projectedIndex>=0){
   // Projection uses the shared environment uniforms. A simultaneous normal
   // lookup needs a separate coordinate path and cannot share those rows.
   if(bindings.some(b=>material.gxMaterial.texGens[b.coord].source===1))throw new Error('projected and normal coordinates');
   if(projectedIndex===1){
    for(const row of program)for(const channel of [0,1]){
     let swapped=0;
     for(let input=0;input<3;++input){
      const source=(row[channel]>>(input*4))&15;
      swapped|=(source===3?4:source===4?3:source)<<(input*4);
     }
     row[channel]=swapped;
    }
    bindings.reverse();
   }
   return {program,bindings,bufferRgb,bufferAlpha,projection:true};
  }
  return {program,bindings,bufferRgb,bufferAlpha,...(environmentIndex>=0?{environmentIndex}:{}),...(thirdCoordSource!==undefined?{thirdCoordSource}:{})};
 }catch(error){return {reason:(error as Error).message};}
}
