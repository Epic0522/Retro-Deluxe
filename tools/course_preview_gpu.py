"""Headless OpenGL drawing of the port's scenery assets for menu films."""
from pathlib import Path
import math
import struct
import json

import moderngl
import numpy as np
from PIL import Image
from preview_assets import AnimationBank, PreviewPart, texture_rgba
from race_map_bake import rgba_const, unit as color_unit
from course_preview_light import GeneratedLightMaps

_FEEDBACK=json.loads((Path(__file__).resolve().parents[1]/'project/rd-static-water-omissions.json').read_text())
_NO_GLOW=set(_FEEDBACK['courses'])
_OMIT_WATER_OBJECTS={(r['content'],r['resource'],r['model'])for r in _FEEDBACK['objects']}
_OMIT_WATER_MESHES={(r['content'],r['mesh'])for r in _FEEDBACK['objects']}

VERTEX = '''#version 330
in vec3 position; in vec3 normal; in vec2 uv; in vec2 uv1; in vec4 color; in float bone;
uniform mat4 projection, view, model;
uniform sampler2D palette;
uniform vec4 ambient, diffuse;
uniform vec4 tint;
uniform float absoluteAlpha;
uniform vec3 toward;
uniform int diffuseFunction, channel, reflection, projectedWater, primaryEnvironment;
uniform vec3 projectRows[2], environmentRows[2];
uniform vec4 scroll;
uniform vec3 uvRows[4];
out vec4 raster; out vec2 texcoord, texcoord1, thirdUV;out vec3 projectcoord;
void main(){
 vec4 p=vec4(position,1); vec3 n=normal;thirdUV=normal.xy;
 if(bone>=0){
  int b=int(bone);vec4 r0=texelFetch(palette,ivec2(0,b),0),r1=texelFetch(palette,ivec2(1,b),0),r2=texelFetch(palette,ivec2(2,b),0);
  p=vec4(dot(r0,p),dot(r1,p),dot(r2,p),1);
  mat3 linear=transpose(mat3(r0.xyz,r1.xyz,r2.xyz));
  n=transpose(inverse(linear))*n;
 }
 vec4 world=model*p;vec3 nv=normalize(transpose(inverse(mat3(view*model)))*n);
 float df=diffuseFunction==0?1:diffuseFunction==1?dot(nv,toward):max(dot(nv,toward),0);
 raster=(channel==0?color:color*min(ambient+diffuse*df,vec4(1)))*tint;
 if(absoluteAlpha>=0)raster.a=absoluteAlpha;
 vec3 t=vec3(uv+scroll.xy,1),t1=vec3(uv1+scroll.zw,1);
 texcoord=vec2(dot(uvRows[0],t),dot(uvRows[1],t));
 texcoord1=vec2(dot(uvRows[2],t1),dot(uvRows[3],t1));
 if(reflection!=0){vec3 e=vec3(.5+.5*nv.x,.5-.5*nv.y,1);vec3 b=vec3(dot(environmentRows[0],e),1-dot(environmentRows[1],e),1);if(primaryEnvironment!=0)texcoord=vec2(dot(uvRows[0],b),dot(uvRows[1],b));else texcoord1=vec2(dot(uvRows[2],b),dot(uvRows[3],b));}
 gl_Position=projection*view*world;
 vec3 q=vec3(.5*(gl_Position.x+gl_Position.w),.5*(gl_Position.w-gl_Position.y),gl_Position.w);
 projectcoord=vec3(dot(projectRows[0],q),q.z-dot(projectRows[1],q),q.z);
}
'''
FRAGMENT = '''#version 330
uniform sampler2D tex0,tex1,tex2;
uniform uint flags, animation;
uniform vec4 constantColor, albedoAdd;
uniform ivec4 tevSource[5];uniform ivec4 tevOperation[5];uniform vec4 tevConstant[5];
uniform int stages, bufferRgb, bufferAlpha, reflectionMode, reflectionBits, reflectionControl;
uniform ivec2 textureWrap[3];
uniform vec3 textureLodBias;
uniform vec4 reflectionConstant,reflectionAddColor;
in vec4 raster;in vec2 texcoord,texcoord1,thirdUV;in vec3 projectcoord;out vec4 result;
vec4 source(int code,vec4 p,vec4 b,vec4 k,vec4 a,vec4 c,vec4 d){
 if(code==0)return raster;if(code==3)return a;if(code==4)return c;if(code==5)return d;if(code==13)return b;if(code==14)return k;return p;
}
vec3 rgbOperand(vec4 x,int code){vec3 v=code<2?x.rgb:vec3(x[code<4?3:code/4-1]);return (code&1)!=0?1-v:v;}
float alphaOperand(vec4 x,int code){float v=x[code<2?3:code/2-1];return (code&1)!=0?1-v:v;}
vec3 operation(vec3 a,vec3 b,vec3 c,int op){if(op==0)return a;if(op==1)return a*b;if(op==2)return a+b;if(op==3)return a+b-0.5;if(op==4)return mix(b,a,c);return a*b+c;}
float operationA(float a,float b,float c,int op){if(op==0)return a;if(op==1)return a*b;if(op==2)return a+b;if(op==3)return a+b-0.5;if(op==4)return mix(b,a,c);return a*b+c;}
bool compareAlpha(int op,float a,float b){if(op==0)return false;if(op==1)return a<b;if(op==2)return a==b;if(op==3)return a<=b;if(op==4)return a>b;if(op==5)return a!=b;if(op==6)return a>=b;return true;}
vec4 sampleWrapped(sampler2D image,vec2 uv,ivec2 wrap,float bias){
 vec2 coordinate=uv;
 if(wrap.x==2)coordinate.x=1-abs(mod(uv.x,2)-1);
 if(wrap.y==2)coordinate.y=1-abs(mod(uv.y,2)-1);
 return textureGrad(image,coordinate,dFdx(uv)*exp2(bias),dFdy(uv)*exp2(bias));
}
void main(){
 vec4 a=sampleWrapped(tex0,texcoord,textureWrap[0],textureLodBias[0]),c=sampleWrapped(tex1,texcoord1,textureWrap[1],textureLodBias[1]),d=vec4(1),v=raster,k=constantColor,p=vec4(0),b=vec4(0),history[5];
 if(reflectionMode==35){c=sampleWrapped(tex1,texcoord1,ivec2(0),0);d=sampleWrapped(tex2,texcoord1,ivec2(0),0);}
 if(reflectionMode==36)d=sampleWrapped(tex2,reflectionBits==0?texcoord:reflectionBits==2?thirdUV:texcoord1,textureWrap[2],textureLodBias[2]);
 if(reflectionMode==33){d=c;c=a;a=sampleWrapped(tex2,projectcoord.xy/projectcoord.z,textureWrap[2],textureLodBias[2]);}
 if(reflectionMode==34){c=a;a=sampleWrapped(tex1,projectcoord.xy/projectcoord.z,textureWrap[1],textureLodBias[1]);}
 if(reflectionMode==11||reflectionMode==22)c=sampleWrapped(tex1,projectcoord.xy/projectcoord.z,textureWrap[1],textureLodBias[1]);
 if(stages>0){
  for(int i=0;i<5;i++){
   if(i>=stages)break;
   if(i>=2){if((bufferRgb&(1<<(i-2)))!=0)b.rgb=history[i-2].rgb;if((bufferAlpha&(1<<(i-2)))!=0)b.a=history[i-2].a;}
   ivec4 s=tevSource[i],o=tevOperation[i];vec3 rgb[3];float alpha[3];
   for(int n=0;n<3;n++){
    rgb[n]=rgbOperand(source((s.x>>(n*4))&15,p,b,tevConstant[i],a,c,d),(s.z>>(n*4))&15);
    alpha[n]=alphaOperand(source((s.y>>(n*4))&15,p,b,tevConstant[i],a,c,d),(s.z>>(12+n*4))&15);
   }
   p=clamp(vec4(operation(rgb[0],rgb[1],rgb[2],o.x)*exp2(float(o.z)),operationA(alpha[0],alpha[1],alpha[2],o.y)*exp2(float(o.w))),0,1);
   history[i]=p;
  }
 }else{
  int mode=int(flags>>12u)&3;bool special=(flags&(1u<<25u))!=0u;
  float scale0=exp2(float(min(int(flags>>4u)&3,2))),scale1=exp2(float(min(int(flags>>14u)&3,2)));
  p=vec4(a.rgb*v.rgb*scale0,a.a*v.a);
  if(special&&mode==0)p.rgb=mix(k.rgb,v.rgb,a.rgb);
  if(special&&(mode==1||mode==2)){p.rgb=mix(k.rgb,a.rgb,v.rgb);if(mode==1)p.rgb+=a.rgb*v.rgb;}
  else if(mode==1){p.rgb=clamp(mix(k.rgb,v.rgb,c.rgb)*scale1,0,1)*a.rgb*scale0;p.a=c.a;}
  else if(mode==2)p.rgb=clamp(p.rgb,0,1)+c.rgb*k.a;
  else if(special&&mode==3)p.rgb=clamp(clamp(a.rgb*k.rgb,0,1)+c.rgb-.5,0,1)*v.rgb;
  else if(mode==3){p.rgb=clamp(c.rgb*k.rgb,0,1)+a.rgb;p.a=c.a*v.a+a.a;}
  uint extension=(animation>>16u)&255u;
  if((flags&1u)==0u){
   if((flags&(1u<<29u))!=0u)p.rgb=vec3(64,90,136)/255;
   if(extension==1u)p.rgb=a.rgb+c.rgb*a.a;
   if(extension==2u)p.rgb=p.rgb+c.rgb*(1-p.rgb);
   if(extension==3u)p.rgb=a.rgb+v.rgb;
  }
  int am=int(flags>>20u)&7;
  if(am==1)p.a=a.a*v.a;else if(am==2)p.a=c.a*v.a;else if(am==3||am==6)p.a=clamp(a.a*c.a*(am==6?2:1),0,1)*v.a;else if(am==4)p.a=v.a;else if(am==5)p.a=mix(c.a,a.a,k.a);else if(am==7)p.a=clamp(c.a*v.a+k.a,0,1);
  if(reflectionMode==12){
   vec3 ramp=mix(k.rgb,v.rgb,a.rgb);
   if((reflectionControl&1)!=0)ramp=(ramp-.5)*2;
   p.rgb=clamp(ramp,0,1)+a.a*c.rgb;
  }
  if(reflectionMode==14)p.rgb=mix(k.rgb,v.rgb,a.rgb)+
      ((reflectionControl&1)!=0?vec3(v.a):c.rgb)*reflectionAddColor.rgb;
  if(reflectionMode==11){
   vec3 glow=mix(k.rgb,vec3((reflectionBits&4)!=0?.5:1),c.rgb);
   if((reflectionBits&2)!=0)glow*=.5;
   p.rgb=(uint(reflectionBits)&0x40000000u)!=0u?
       clamp(mix(k.rgb,reflectionAddColor.rgb,a.rgb),0,1)+reflectionAddColor.rgb:
       (uint(reflectionBits)&0x80000000u)!=0u?
       clamp(mix(k.rgb,v.rgb,a.rgb),0,1)+k.rgb*((reflectionBits&2)!=0?.5:1):
       clamp(mix(k.rgb,(reflectionBits&1)!=0?v.rgb:glow,a.rgb),0,1)+glow;
   if((reflectionBits&8)!=0)p.rgb*=2;
   if(am!=7)p.a=((uint(reflectionBits)&0x40000000u)!=0u?61.0/255.0:c.a)*v.a;
  }
  if(reflectionMode==22)p.rgb=clamp(2*a.rgb*k.rgb,0,1)+c.rgb*reflectionAddColor.rgb;
  if(reflectionMode==23)p.rgb=2*v.rgb*mix(a.rgb,c.rgb,a.a*v.a);
  if(reflectionMode==25)p.rgb=k.rgb;
  if(reflectionMode==24)p.rgb=mix(reflectionConstant.rgb,v.rgb,a.rgb)+a.rgb;
 }
 p.rgb+=albedoAdd.rgb;
 if((flags&1u)!=0u){
  float reference=128;int op=4;
  if((flags&(1u<<31u))!=0u){uint ref=(animation>>16u)&255u;reference=ref!=0u?float(ref):float(int[4](0,128,165,255)[int(flags>>29u)&3]);op=int(flags>>26u)&7;}
  if(!compareAlpha(op,floor(clamp(p.a,0,1)*255+.5),reference))discard;
 }
 result=clamp(p,0,1);
}
'''


def matrix_bytes(matrix):
    return np.asarray(matrix, np.float32).T.tobytes()


def camera_matrix(camera, aspect):
    eye=np.array(camera[:3]);target=np.array(camera[3:6]);back=eye-target;back/=np.linalg.norm(back)
    right=np.cross([0,1,0],back);right/=max(np.linalg.norm(right),1e-10);up=np.cross(back,right)
    view=np.eye(4);view[:3,:3]=[right,up,back];view[:3,3]=-view[:3,:3]@eye
    f=aspect/(5/3)/math.tan(math.radians(max(5,min(150,camera[6])))*.5);near,far=100,2000000
    projection=np.zeros((4,4));projection[0,0]=f/aspect;projection[1,1]=f
    projection[2,2]=(far+near)/(near-far);projection[2,3]=2*far*near/(near-far);projection[3,2]=-1
    return view,projection


class Mesh:
    def __init__(self, renderer, path, bank_path=None, resource='', name=''):
        self.bank=AnimationBank(bank_path) if bank_path else None
        self.part=PreviewPart(path,self.bank);self.resource=resource;self.name=name
        content=getattr(renderer,'content','')
        self.omitted=(content,resource,name) in _OMIT_WATER_OBJECTS or (content,Path(path).stem) in _OMIT_WATER_MESHES
        if content in _NO_GLOW and Path(path).stem.startswith(content+'_') and not Path(path).stem.startswith(content+'_sky'):
            self.part.reflections=[(m,k,b|0x80000000,*uv)if m==11 else(m,k,b,*uv)for m,k,b,*uv in self.part.reflections]
            if content=='rd_dx_113_1':
                for i,(m,k,b,*uv) in enumerate(self.part.reflections):
                    sub=self.part.submeshes[i]
                    if m==11 and sub[2]==7 and sub[4]==5 and sub[5]&0xffffff==0x261a00:
                        self.part.reflections[i]=(m,k,0x40000000|0x5a513d,*uv)
        self.clip=self.bank.clip_name(name,resource) if self.bank else None
        self.palette=None
        ctx=renderer.context
        if self.bank and len(self.bank.vertices):
            self.palette=ctx.texture((3,self.bank.matrices),4,dtype='f4')
            self.palette.filter=(moderngl.NEAREST,moderngl.NEAREST)
        vertices=np.concatenate([self.part.position,self.part.normal,self.part.uv,self.part.uv1,self.part.color,self.part.bone[:,None]],axis=1).astype('f4')
        self.vbo=ctx.buffer(vertices.tobytes());self.ibo=ctx.buffer(self.part.indices.astype('u2').tobytes())
        self.vertex_data=vertices
        self.vao=ctx.vertex_array(renderer.program,[(self.vbo,'3f 3f 2f 2f 4f 1f','position','normal','uv','uv1','color','bone')],self.ibo,index_element_size=2)
        self.textures=[renderer.texture(p)for p in self.part.textures]
        self.last_pose=None

    def prepare(self,frame,palette=None,geometry=None):
        if geometry is not None and len(geometry):
            self.vertex_data[:,:6]=geometry;self.vertex_data[:,-1]=-1
            self.vbo.write(self.vertex_data.tobytes())
            return
        if self.palette:
            if palette is not None:
                self.palette.write(np.ascontiguousarray(palette,np.float32).tobytes());self.last_pose=None
            elif self.last_pose!=frame:
                self.palette.write(np.ascontiguousarray(self.bank.pose(self.clip,frame),np.float32).tobytes());self.last_pose=frame
            self.palette.use(2)

    def release(self):
        for obj in [self.vao,self.vbo,self.ibo,self.palette]:
            if obj:obj.release()


class SceneryRenderer:
    def __init__(self,root,width=256,height=144):
        self.root=Path(root);self.width=width;self.height=height
        self.ngc_lightning=json.loads((Path(__file__).resolve().parents[1]/"project/rd-ngc-lightning.json").read_text())
        self.context=moderngl.create_standalone_context(require=330)
        self.program=self.context.program(vertex_shader=VERTEX,fragment_shader=FRAGMENT)
        self.program['tex0']=0;self.program['tex1']=1;self.program['palette']=2;self.program['tex2']=3
        self.framebuffer=self.context.simple_framebuffer((width,height));self.framebuffer.use()
        self.context.front_face='cw';self.context.depth_func='<='
        self.textures={};self.samplers={};self.white=self.context.texture((1,1),4,bytes([255]*4));self.white.use(0);self.white.use(1)
        self.white.filter=(moderngl.NEAREST,moderngl.NEAREST)
        self.white.use(2)
        self.white.use(3)
        self.meshes=[];self.draws=[];self.lights=[];self.ambients=[]
        self.light_archive=None;self.generated_light=None;self.generated_textures=[];self.generated_samplers=[]

    def texture(self,name):
        if name not in self.textures:
            rgba=texture_rgba(str(self.root/'textures'/(name+'.t3x')))
            tex=self.context.texture((rgba.shape[1],rgba.shape[0]),4,np.ascontiguousarray(rgba[::-1]).tobytes())
            tex.build_mipmaps();tex.filter=(moderngl.LINEAR_MIPMAP_LINEAR,moderngl.LINEAR);self.textures[name]=tex
        return self.textures[name]

    def clear_scene(self):
        if self.generated_light:self.generated_light.close()
        self.generated_light=None
        for sampler in self.generated_samplers:sampler.release()
        self.generated_samplers=[]
        for texture in self.generated_textures:texture.release()
        self.generated_textures=[];self.light_archive=None
        for sampler in self.samplers.values():sampler.release()
        self.samplers={}
        for mesh in self.meshes:mesh.release()
        for tex in self.textures.values():tex.release()
        # Released palettes and third textures can leave their units unbound.
        # Both shader samplers remain active even when a draw does not use them.
        self.white.use(2)
        self.white.use(3)
        self.meshes=[];self.draws=[];self.textures={};texture_rgba.cache_clear()

    def mesh(self,model,bank=None,resource='',name=''):
        mesh=Mesh(self,self.root/'models'/(model+'.gmdl'),self.root/'models'/(bank+'.dobj')if bank and bank!='-'else None,resource,name)
        self.meshes.append(mesh);return mesh

    def render(self,camera,matrices,tick,objects=()):
        ctx=self.context;program=self.program
        view,projection=camera_matrix(camera,self.width/self.height)
        if any(reflection[0]==35 for mesh in self.meshes for reflection in mesh.part.reflections):
            if self.generated_light is None:
                if not self.light_archive:raise ValueError('Generated-light preview requires its course profile')
                self.generated_light=GeneratedLightMaps(self.light_archive)
                self.generated_textures=[ctx.texture((32,32),4) for _ in range(2)]
                for texture in self.generated_textures:
                    texture.filter=(moderngl.LINEAR,moderngl.LINEAR)
                    texture.repeat_x=False;texture.repeat_y=False
                self.generated_samplers=[ctx.sampler(texture=texture,repeat_x=False,repeat_y=False,filter=(moderngl.LINEAR,moderngl.LINEAR)) for texture in self.generated_textures]
            pair=self.generated_light.sample(view,tick)
            for index,texture in enumerate(self.generated_textures):texture.write(np.ascontiguousarray(pair[index,::-1]).tobytes())

        program['view'].write(matrix_bytes(view));program['projection'].write(matrix_bytes(projection))
        self.framebuffer.depth_mask=True
        self.framebuffer.clear(0,0,0,1,depth=1)
        scene=[(mesh,np.eye(4)if placement<0 else np.vstack([matrices[placement],[0,0,0,1]]),sky,None,None,None)for mesh,placement,sky in self.draws]
        scene += [(mesh,np.vstack([matrix,[0,0,0,1]]),False,palette,overrides,geometry)for mesh,matrix,palette,overrides,geometry in objects]
        for transparent in [False,True]:
            for mesh,matrix,sky,palette,overrides,geometry in scene:
                program['model'].write(matrix_bytes(matrix));mesh.prepare(tick,palette,geometry)
                part=mesh.part
                for index,sub in enumerate(part.submeshes):
                    first,count,tex,flags,secondary,constant,*_=sub
                    if sub[11]&(1<<31):continue
                    if bool(flags&2)!=transparent:continue
                    self.draw_submesh(mesh,index,sub,matrix,view,tick,sky,overrides[index]if overrides is not None else None)
        return Image.frombytes('RGB',(self.width,self.height),self.framebuffer.read(components=3)).transpose(Image.Transpose.FLIP_TOP_BOTTOM)

    def draw_submesh(self,mesh,index,sub,matrix,view,tick,sky,override=None):
        if mesh.omitted:return
        ctx=self.context;p=self.program;part=mesh.part
        first,count,tex,flags,secondary,constant,u0,v0,u1,v1,animation,lighting,ambient,add=sub
        textures=[tex,secondary]
        uvrows=np.array([[1,0,0],[0,1,0],[1,0,0],[0,1,0]],np.float32)
        bank=mesh.bank
        if bank and override is None:
            names=[mesh.name,mesh.resource,'wait']
            for name in names:
                if name in bank.patterns:
                    loop,values=bank.patterns[name];frame=int(tick)%len(values)if loop else min(int(tick),len(values)-1)
                    for unit in range(2):
                        value=int(values[frame,index,unit])
                        if value>=0:textures[unit]=value
                    break
            for name in names:
                if name in bank.srts:
                    frames,loop,step,ids,values=bank.srts[name]
                    selected=np.flatnonzero(ids==index)
                    if len(selected):
                        a,b,w=bank.sample(frames,loop,step,tick);uvrows=(values[a,selected[0]]*(1-w)+values[b,selected[0]]*w).reshape(4,3)
                    break
        override_flags=int(override['flags'])if override is not None else 0
        if override_flags&1:constant=int(override['constant'])
        if override_flags&16:uvrows=override['uv'].reshape(4,3)
        if override_flags&32:
            for unit,value in enumerate(override['texture']):
                if value>=0:textures[unit]=int(value)
        p['tint'].value=tuple(override['tint'])if override_flags&2 else (1,1,1,1)
        p['absoluteAlpha']=float(override['tint'][3])if override_flags&4 else -1
        if sky and self.content=='rd_dx_70_0' and len(part.submeshes)==4 and index in (1,2,3):
            p['absoluteAlpha']=self.ngc_lightning['alpha'][index-1][int(tick)%self.ngc_lightning['frames']]/255
        for texture_unit,texture_index in enumerate(textures):
            texture=mesh.textures[texture_index]if texture_index>=0 else self.white
            wrap_s=(flags>>(8 if texture_unit==0 else 16))&3
            wrap_t=(flags>>(10 if texture_unit==0 else 18))&3
            sampler=part.samplers[index][texture_unit]
            min_filter=sampler[1]if sampler[3]else 5
            mag_filter=sampler[2]if sampler[3]else 1
            filters=[moderngl.NEAREST,moderngl.LINEAR,moderngl.NEAREST_MIPMAP_NEAREST,
                     moderngl.LINEAR_MIPMAP_NEAREST,moderngl.NEAREST_MIPMAP_LINEAR,moderngl.LINEAR_MIPMAP_LINEAR]
            key=(texture.glo,wrap_s,wrap_t,min_filter,mag_filter)
            if key not in self.samplers:
                self.samplers[key]=ctx.sampler(texture=texture,repeat_x=wrap_s==1,repeat_y=wrap_t==1,
                    filter=(moderngl.NEAREST,moderngl.NEAREST)if texture is self.white else (filters[min_filter],filters[mag_filter]))
            self.samplers[key].use(texture_unit)
        wraps=np.array([[(flags>>8)&3,(flags>>10)&3],[(flags>>16)&3,(flags>>18)&3],[0,0]],np.int32)
        p['textureWrap'].write(wraps.tobytes())
        p['textureLodBias'].value=tuple(row[0]if row[3]else 0 for row in part.samplers[index])
        channel=(lighting>>2)&3 if lighting&1 else 0
        light=self.lights[(lighting>>4)&7];amb=self.ambients[0]
        direction=np.array(light[2],np.float32);space=light[1]
        if space==0:direction=view[:3,:3]@direction
        elif space==3:direction=np.array([0,0,-1])
        elif space==4:direction=np.array([0,0,1])
        direction=-direction/max(np.linalg.norm(direction),1e-8)
        p['toward'].value=tuple(direction);p['channel']=channel;p['diffuseFunction']=int((lighting>>8)&3)
        p['ambient'].value=tuple(color_unit(amb,i)*color_unit(ambient,i)if i<3 or lighting&128 else 1 for i in range(4))
        on=(light[0]&0x41)==0x41
        p['diffuse'].value=tuple(color_unit(light[3],i)if on and light[0]&(0x200 if i<3 else 0x400)and(i<3 or lighting&128)else 0 for i in range(4))
        p['constantColor'].value=tuple(rgba_const(constant));p['albedoAdd'].value=tuple(rgba_const(int(override['add'])))if override_flags&8 else tuple(color_unit(add,i)for i in range(4))
        p['flags']=flags;p['animation']=animation
        period=animation&65535;p['scroll'].value=tuple(x*(tick%period if period and not override_flags&16 else 0)for x in (u0,v0,u1,v1));p['uvRows'].write(uvrows.tobytes())
        mode,reflection_constant,reflection_bits,*_=part.reflections[index];p['reflectionMode']=mode
        p['reflectionControl']=reflection_constant if reflection_constant<0x80000000 else reflection_constant-0x100000000
        p['reflectionAddColor'].value=tuple(rgba_const(reflection_bits))
        p['reflectionBits']=reflection_bits if reflection_bits<0x80000000 else reflection_bits-0x100000000;p['reflectionConstant'].value=tuple(rgba_const(reflection_constant))
        p['primaryEnvironment']=int(bool(lighting&(1<<22)))
        p['reflection']=int(bool(lighting&(1<<22))or mode not in [0,3,4,7,11,12,13,14,15,19,21,22,23,24,25,33,34,36]and not(mode in [10,20]and reflection_constant&512))
        reflected=np.array(part.reflections[index][3:],np.float32).reshape(2,3)
        if mode==34 or (mode==11 and reflection_bits==0x100):
            flip=np.array([[1,0,0],[0,-1,1],[0,0,1]],np.float32)
            base=np.vstack([reflected,[0,0,1]]);delta=np.vstack([uvrows[2:],[0,0,1]])
            reflected=(flip@delta@flip@base)[:2].astype(np.float32)
        p['projectRows'].write(reflected.tobytes());p['environmentRows'].write(reflected.tobytes())
        if mode==35:
            if not self.generated_textures:raise ValueError('Generated light maps were not prepared')
            self.generated_samplers[0].use(1)
            self.generated_samplers[1].use(3)
        if mode==36:
            third=mesh.textures[(reflection_constant&65535)-1]
            wrap_s=(reflection_constant>>16)&3;wrap_t=(reflection_constant>>18)&3
            sampler=part.samplers[index][2];min_filter=sampler[1] if sampler[3] else 5;mag_filter=sampler[2] if sampler[3] else 1
            filters=[moderngl.NEAREST,moderngl.LINEAR,moderngl.NEAREST_MIPMAP_NEAREST,moderngl.LINEAR_MIPMAP_NEAREST,moderngl.NEAREST_MIPMAP_LINEAR,moderngl.LINEAR_MIPMAP_LINEAR]
            key=(third.glo,wrap_s,wrap_t,min_filter,mag_filter)
            if key not in self.samplers:self.samplers[key]=ctx.sampler(texture=third,repeat_x=wrap_s==1,repeat_y=wrap_t==1,filter=(filters[min_filter],filters[mag_filter]))
            self.samplers[key].use(3)
            wraps[2]=[wrap_s,wrap_t];p['textureWrap'].write(wraps.tobytes())
        if mode==33:
            mask=mesh.textures[(reflection_constant&65535)-1]
            mask.repeat_x=bool((reflection_constant>>16)&3);mask.repeat_y=bool((reflection_constant>>18)&3);mask.use(3)
        program=part.tev_programs[index]
        sources=np.zeros((5,4),np.int32);operations=np.zeros((5,4),np.int32);constants=np.zeros((5,4),np.float32)
        p['stages']=len(program[2])if program else 0;p['bufferRgb']=program[0]if program else 0;p['bufferAlpha']=program[1]if program else 0
        for i,row in enumerate(program[2]if program else []):
            sources[i,:3]=row[:3];operations[i]=[row[3],row[4],row[6],row[7]];constants[i]=rgba_const(row[5])
        if index in part.tev_colors:
            stage,loop,colors=part.tev_colors[index]
            constants[stage]=rgba_const(int(colors[int(tick)%len(colors) if loop else min(max(int(tick),0),len(colors)-1)]))
        if override_flags&64:
            stage=(override_flags>>8)&7
            if program and stage<len(program[2]):constants[stage]=rgba_const(int(override['constant']))
        p['tevSource'].write(sources.tobytes());p['tevOperation'].write(operations.tobytes());p['tevConstant'].write(constants.tobytes())
        source=bool(flags&(1<<31));depth=bool(flags&(1<<23))if source else not sky
        ctx.enable(moderngl.DEPTH_TEST)if depth else ctx.disable(moderngl.DEPTH_TEST)
        self.framebuffer.depth_mask=bool(flags&(1<<24))if source else not(sky or flags&2)
        if flags&4 or sky:ctx.disable(moderngl.CULL_FACE)
        else:
            ctx.enable(moderngl.CULL_FACE);ctx.cull_face='front'if lighting&(1<<30)else'back'
        if flags&2:
            factors=[moderngl.ZERO,moderngl.ONE,moderngl.SRC_COLOR,moderngl.ONE_MINUS_SRC_COLOR,moderngl.DST_COLOR,moderngl.ONE_MINUS_DST_COLOR,moderngl.SRC_ALPHA,moderngl.ONE_MINUS_SRC_ALPHA,moderngl.DST_ALPHA,moderngl.ONE_MINUS_DST_ALPHA]
            extended=animation>>16 if source else 0
            src=((extended>>8)&15)-1;dst=((extended>>12)&15)-1
            ctx.enable(moderngl.BLEND);ctx.blend_func=(factors[src]if src>=0 else moderngl.ONE if flags&128 else moderngl.SRC_ALPHA,factors[dst]if dst>=0 else moderngl.ONE if flags&64 else moderngl.ONE_MINUS_SRC_ALPHA)
        else:ctx.disable(moderngl.BLEND)
        mesh.vao.render(moderngl.TRIANGLES,vertices=count,first=first)
