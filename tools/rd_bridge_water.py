"""Fine ripple layer for source-pinned Bridges, Wuhu and Bangkok water.

Keep each original water material, including Original's world-light highlight.
The added layer reuses Bridge's authored water_wave1mm, tiled every2048 or4096 Wii
units, scrolling with its719-frame period. White ripples have <=64/255 alpha;
this is an explicit visual addition, not original Alt1 GX behaviour.
"""
from pathlib import Path
import copy,hashlib,json

ROOT=Path(__file__).resolve().parents[1]
PINS={
 'rd_dx_60_0':('61c3caf6894bae6c3fc260183ce4ae61832d428702afb083a45bfce245fc96bb','591f681d4226c0c26f9d04be8e2b0f472d8f7a9c4a8df8f438b1636809be3e8d'),
 'rd_dx_60_1':('8315b799dbf3bd323895aa38923edc8f47e2bf3a6d4da0971c686f400623abf5','759216b2c95c8f4099621d0c4d3a02d25edb5efa4505a6beb5c938ede99c35d2'),
}

def add_ripples(data,prefix):
 if prefix=='rd_dx_115_1':
  # Keep the source base/glow pass and give the3DS view a direct ripple pass.
  if hashlib.sha256((ROOT/'assets/courses'/prefix/'course_model.brres').read_bytes()).hexdigest()!='076453899b2fd15f0e84327bb8ec71325703da07d7f0dcff63c7d50cbec7e035':
   raise ValueError('Wuhu water source changed')
  found=[(m,s)for m in data['models']for s in m['shapes']if s['material']in ('mt_water_no_alpha_ncl1_1','mt_water')]
  if not found:raise ValueError('Wuhu water shapes missing')
  model,base=found[0];base=copy.deepcopy(base)
  base['vertices']=[v.copy()for _,shape in found for v in shape['vertices']]
 elif prefix=='rd_dx_170_1':
  from rd_bangkok_feedback import source_policy,water_vertices
  policy=source_policy()
  found=[(m,s)for m in data['models']for s in m['shapes']if s['name']==policy['waterShape']and s['material']==policy['material']]
  if len(found)!=1:raise ValueError('Bangkok river shape changed')
  model,base=found[0]
  if hashlib.sha256(json.dumps(base['sourceMaterial'],sort_keys=True,separators=(',',':')).encode()).hexdigest()!=policy['materialSHA256']:raise ValueError('Bangkok river material changed')
  base=copy.deepcopy(base);base['vertices']=water_vertices(data)
  for vertex in base['vertices']:vertex[1]+=1.
 else:
  if prefix not in PINS:return
  brres,material=PINS[prefix]
  path=ROOT/'assets/courses'/prefix/'course_model.brres'
  if hashlib.sha256(path.read_bytes()).hexdigest()!=brres:raise ValueError('Bridge water BRRES changed')
  found=[(m,s)for m in data['models']for s in m['shapes']if s['name']=='polygon14'and s['material']=='Mushroom_Highwaykakidasi_lambert7_v']
  if len(found)!=1:raise ValueError('Bridge water shape changed')
  model,base=found[0]
  if hashlib.sha256(json.dumps(base['sourceMaterial'],sort_keys=True,separators=(',',':')).encode()).hexdigest()!=material:raise ValueError('Bridge water material changed')
 if any(s['name']=='water_surface_ripples'for m in data['models']for s in m['shapes']):raise ValueError('Bridge water layer duplicated')
 # Keep this visible layer independent of the projected glow/indirect UVs.
 # A small depth separation prevents coplanar loss on the 3DS depth buffer.
 if prefix in ('rd_dx_60_0','rd_dx_115_1'):
  base=copy.deepcopy(base)
  for vertex in base['vertices']:vertex[1]+=2.
 if prefix=='rd_dx_115_1':
  texture=base['texture']
  wave_name=data['textures'][texture]['name']
 else:
  raw=ROOT/'build/rd-courses/rd_dx_60_0/course/tex_27.bin'
  if hashlib.sha256(raw.read_bytes()).hexdigest()!='b9d78e064107ba7de14f7ee745cfdd2d516e1d53097f0e72bebea838eb54dc44':raise ValueError('Bridge authored wave texture changed')
  wave_name='water_wave1mm'
  texture=next((i for i,t in enumerate(data['textures'])if t['name']==wave_name),None)
  if texture is None:
   texture=len(data['textures']);data['textures'].append(dict(name=wave_name,file=str(raw.with_suffix('')),width=128,height=128,format=3,paletteFormat=None,runtimeName='rd_dx_60_0_027'))
 source=copy.deepcopy(base['sourceMaterial']);source['name']='water_surface_ripples';source['index']=-1;source['translucent']=True;source['lightSetIdx']=-1
 gx=source['gxMaterial'];gx['name']=source['name'];gx['indTexStages']=[]
 gx['ropInfo'].update(blendMode=1,blendSrcFactor=4,blendDstFactor=5,depthTest=True,depthFunc=3,depthWrite=False)
 stage=copy.deepcopy(gx['tevStages'][0]);stage.update(colorInA=15,colorInB=15,colorInC=15,colorInD=14,colorScale=0,alphaInA=7,alphaInB=4,alphaInC=6,alphaInD=7,alphaScale=0,texCoordId=0,texMap=0,channelId=7,konstColorSel=12,konstAlphaSel=28,indTexMatrix=0,indTexBiasSel=0,texSwapTable=[0,1,2,0])
 gx['tevStages']=[stage];source['colorConstants'][0]=dict(r=1,g=1,b=1,a=64/255)
 source['samplers']=[dict(name=wave_name,namePalette=None,lodBias=-1.94 if prefix in ('rd_dx_60_0','rd_dx_115_1') else 0,wrapS=1,wrapT=1,minFilter=5,magFilter=1)]
 vertices=[]
 for v in base['vertices']:
  tile=2048. if prefix in ('rd_dx_60_0','rd_dx_115_1') else 4096.
  u,w=v[0]/tile,-v[2]/tile;vertices.append(v[:6]+[u,w,u,w]+[255]*4)
 layer=dict(name='water_surface_ripples',material=source['name'],sourceMaterial=source,primaryMap=0,secondaryMap=-1,texture=texture,secondary=-1,constant=0x40ffffff,lightingMode=0,uvVelocity=[0,1/719.,0,0],animationFrames=719,uvLoop=True,flags=8|2|(1<<8)|(1<<10),vertices=vertices,tevProgram=dict(bufferRgb=0,bufferAlpha=0,stages=[[14,227,8192,0,1,0x40ffffff,0,0]]),tevStages=1,reflection=None,retail=dict(word=3,ambient=0,add=0))
 model['shapes'].append(layer)
 data['limitations'].append(f'Visual addition: source {wave_name} fine scrolling ripples,{tile:g}-unit tile/719 frames, depth read-only; original water retained')
