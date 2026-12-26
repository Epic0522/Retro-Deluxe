"""Draw temporary real mode36 meshes, checking both UV choices and texture 2."""
import sys
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[2];sys.path.insert(0,str(ROOT/'tools'))
from course_preview_gpu import SceneryRenderer
base=Path(sys.argv[1])
for name in ['rd_dx_119_0','rd_dx_140_0']:
 r=SceneryRenderer(base/'cooked'/name,400,240);mesh=r.mesh(name+'_000');idx=next(i for i,x in enumerate(mesh.part.reflections) if x[0]==36);sub=mesh.part.submeshes[idx];ix=mesh.part.indices[sub[0]:sub[0]+sub[1]];xyz=mesh.part.position[ix];lo=xyz.min(axis=0);hi=xyz.max(axis=0);center=(lo+hi)/2;span=max(float(np.max(hi-lo)),100);normal=mesh.part.normal[ix].mean(axis=0);normal=normal/max(float(np.linalg.norm(normal)),1e-8);eye=center+normal*span*1.3+np.array([0,span*.2,0]);camera=[*eye,*center,55];r.lights=[(0,0,[0,0,-1],0)]*8;r.ambients=[0xffffffff];r.draws=[(mesh,-1,True)];orig=r.draw_submesh
 def only(mesh_,index,sub_,*args,**kwargs):
  if index==idx:return orig(mesh_,index,sub_,*args,**kwargs)
 r.draw_submesh=only
 class Proxy:
  def __init__(self,v):self.v=v;self.override=False
  def render(self,*a,**kw):
   if self.override:white.use(3)
   return self.v.render(*a,**kw)
 white=r.context.sampler(texture=r.white,repeat_x=False,repeat_y=False,filter=(9728,9728));proxy=Proxy(mesh.vao);mesh.vao=proxy
 def render():return np.asarray(r.render(camera,np.empty((0,3,4)),0)).copy()
 image=render();proxy.override=True;without=render();proxy.override=False
 ref=mesh.part.reflections[idx];mesh.part.reflections[idx]=(ref[0],ref[1],1-ref[2],*ref[3:]);wrong_uv=render();mesh.part.reflections[idx]=ref
 contribution=int(np.any(image!=without,axis=2).sum());difference=int(np.any(image!=wrong_uv,axis=2).sum());visible=int(np.any(image!=0,axis=2).sum())
 assert visible>0 and contribution>0 and difference>0,(name,visible,contribution,difference)
 print(name,'uv',ref[2],'visible',visible,'third texture changed pixels',contribution,'wrong UV changed pixels',difference)
 mesh.vao=proxy.v;white.release();r.clear_scene()
