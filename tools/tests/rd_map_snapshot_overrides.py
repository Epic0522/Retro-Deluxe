#!/usr/bin/env python3
"""Exercise captured PVO material overrides through the map triangle renderer."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import numpy as np
from types import SimpleNamespace
from preview_assets import ObjectFrames
from race_map_bake import Frame,draw_triangle

class Texture:
 def __init__(self,mode):self.mode=mode;self.levels=[np.ones((8,8,4))]
 def sample(self,u,v,*args):
  if self.mode=='uv':return np.column_stack((u,v,np.zeros(len(u)),np.ones(len(u))))
  return np.broadcast_to(np.array(self.mode),(len(u),4)).copy()

frame=Frame(0,0,1,1,8,8); p=np.array([[0.,0.,0.],[1.,0.,0.],[0.,0.,1.]])
part=SimpleNamespace(position=p,normal=np.tile([0.,1.,0.],(3,1)),uv=np.tile([.2,.3],(3,1)),uv1=np.tile([.4,.5],(3,1)),color=np.ones((3,4)),reflections=[(0,0,0,1,0,0,0,1,0)],tev_programs=[None],tev_colors={})
sub=(0,3,0,0,-1,0,0,0,0,0,0,0,0,0); textures=[Texture('uv'),Texture([.8,.6,.4,1])]
def render(flags=0,**fields):
 o=np.zeros(1,dtype=ObjectFrames.override_type);o['tint']=1;o['texture']=-1;o['uv'][0]=[1,0,0,0,1,0,1,0,0,0,1,0];o['flags']=flags
 for k,v in fields.items():o[k]=v
 part.overrides=o; colour=np.zeros((8,8,3));depth=np.full((8,8),-np.inf)
 draw_triangle(part,0,sub,np.array([0,1,2]),textures,frame.to_pixels(p),frame,np.full((8,8),np.inf),[],[0],colour,depth,False)
 return colour[1,1]
np.testing.assert_allclose(render(),[.2,.3,0])
np.testing.assert_allclose(render(16,uv=[1,0,.25,0,1,.15,1,0,0,0,1,0]),[.45,.45,0],atol=1e-7)
np.testing.assert_allclose(render(32,texture=[1,-1]),[.8,.6,.4],atol=1e-7)
np.testing.assert_allclose(render(2,tint=[.5,.25,1,1]),[.1,.075,0],atol=1e-7)
np.testing.assert_allclose(render(8,add=0xff1a334d),[.2+77/255,.3+51/255,26/255],atol=1e-7)
sub=(0,3,0,(2<<12),1,0,0,0,0,0,0,0,0,0)
np.testing.assert_allclose(render(1,constant=0x80000000),[.2+.8*128/255,.3+.6*128/255,.4*128/255],atol=1e-7)
sub=(0,3,0,1|(4<<20),-1,0,0,0,0,0,0,0,0,0)
np.testing.assert_allclose(render(4,tint=[1,1,1,.25]),[0,0,0],atol=1e-7)
np.testing.assert_allclose(render(4,tint=[1,1,1,.75]),[.2,.3,0],atol=1e-7)
sub=(0,3,0,0,-1,0,0,0,0,0,0,0,0,0)
part.tev_programs=[(0,0,[(14,14,0,0,0,0xff000000,0,0)])]
np.testing.assert_allclose(render(64,constant=0xff336699),[153/255,102/255,51/255],atol=1e-7)
print('PVO UV, texture, tint, constant, add, alpha, TEV colour overrides: pass')
