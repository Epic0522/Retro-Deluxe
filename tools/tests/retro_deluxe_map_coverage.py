import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import numpy as np
from types import SimpleNamespace
from race_map_bake import Frame,render

frame=Frame(-1,-1,1,1,32,32)
ceiling=np.full((32,32),np.inf)
background=np.array([.1,.1,.1])
def plane(y,color,alpha,blend):
 positions=np.array([[-1,y,-1],[1,y,-1],[-1,y,1],[1,y,1]],float)
 return SimpleNamespace(position=positions,normal=np.tile([0,1,0],(4,1)),color=np.tile([*color,alpha],(4,1)),uv=np.zeros((4,2)),uv1=np.zeros((4,2)),indices=np.array([0,1,2,1,3,2]),submeshes=[(0,6,-1,2 if blend else 0,-1,0xffffffff,0,0,1,1,0,0,0,0)],textures=[],reflections=[(0,0,0,1,0,0,0,1,0)],tev_programs=[None],tev_colors={})
# A translucent road contributes coverage without becoming an occluder.
color,depth=render([plane(0,[1,0,0],.5,True)],frame,ceiling,[],[],background)
assert np.isfinite(depth).sum()>900
assert np.allclose(color[16,16],[.55,.05,.05])
# Original opaque depth still hides a translucent surface behind it.
color,depth=render([plane(1,[0,1,0],1,False),plane(0,[1,0,0],.5,True)],frame,ceiling,[],[],background)
assert np.allclose(color[16,16],[0,1,0]) and depth[16,16]==1
# Two visible layers retain source alpha order. The lower one remains visible.
color,depth=render([plane(0,[0,0,1],.5,True),plane(1,[1,0,0],.5,True)],frame,ceiling,[],[],background)
assert np.allclose(color[16,16],[.525,.025,.275]) and depth[16,16]==1
# Completely transparent geometry leaves the surround empty.
color,depth=render([plane(0,[1,0,0],0,True)],frame,ceiling,[],[],background)
assert not np.isfinite(depth).any() and np.allclose(color[16,16],background)
# KCL limits coverage to the driving surface, leaving decorative planes outside it.
road=np.full((32,32),-np.inf);road[8:24,8:24]=0
color,depth=render([plane(0,[1,0,0],.5,True)],frame,ceiling,[],[],background,road)
assert np.isfinite(depth).sum()==256
color,depth=render([plane(1000,[1,0,0],.5,True)],frame,ceiling,[],[],background,road)
assert not np.isfinite(depth).any()
print('PASS translucent map coverage, opaque occlusion, alpha layer ordering and zero-alpha background')
