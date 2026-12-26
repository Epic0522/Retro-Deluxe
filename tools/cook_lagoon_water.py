#!/usr/bin/env python3
"""Source-pinned Cheep Cheep Lagoon WTR1, staged only; no OUT or registry writes."""
import argparse,hashlib,json,struct
from pathlib import Path
from cook_water_surfaces import kmp
ROOT=Path(__file__).resolve().parents[1]
PINS={
 'rd_dx_106_0':{'model':'e493c69cf80f4949bb6ab6fedb6b32b035337931e7b19b929ca93548f1805005','kmp':'dac0c71f5692854985c4ff5ccbf085e5c9b6d24c42681bb87a296f7a186f3e1f','kcl':'57620b7736c3a78b8961f4e8263a31141c7201f7990215aa0cc41f4a2581910a','receipt':'5b307a2e0065fd1454b3c8adb9c1c184d7a04d429354d726343a30d482fe66cf','shapes':{'mesh_mr_water':('mr_water','yo_wave_tex'),'mesh_mr_water_alpha':('mr_water_alpha','yo_wave_tex')},'surface':15048.0},
 'rd_dx_106_1':{'model':'69284891ce937fd3930b3724133283e783a9c45096d56072b5c96d3c02ad621d','kmp':'03a0ae3653a6d014baa4d6b4263ee55b6faf0717966fa03170f5d48ebfa071d1','kcl':'82da5ad1b9cf56800591c599e712570cbe9bb5f6664a6a74ec080a7546e2f37c','receipt':'9fbaadae42fc22f5d39fc971bceb974ba3be861e251e3987a14776ca4f006a0a','shapes':{'Water':('mr_water','ef_wave1P_Mip')},'surface':15184.7998046875},
}
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def contains(x,z,a,b,c):
 den=(b[2]-c[2])*(a[0]-c[0])+(c[0]-b[0])*(a[2]-c[2])
 if abs(den)<1:return False
 u=((b[2]-c[2])*(x-c[0])+(c[0]-b[0])*(z-c[2]))/den
 v=((c[2]-a[2])*(x-c[0])+(a[0]-c[0])*(z-c[2]))/den
 return u>=-1e-5 and v>=-1e-5 and u+v<=1+1e-5

def cook(key,out):
 p=PINS[key];base=ROOT/'build/rd-courses'/key;src=ROOT/'assets/courses'/key
 files={'model':base/'course/model.json','kmp':src/'course.kmp','kcl':src/'course.kcl','receipt':base/'receipt.json'}
 for field,path in files.items():
  if sha(path)!=p[field]:raise ValueError(f'{key}: source {field} changed')
 data=json.loads(files['model'].read_text());points,segments=kmp(files['kmp']);triangles=[];seen=set();accepted=[]
 for model in data['models']:
  for s in model['shapes']:
   if s['name'] not in p['shapes']:continue
   if s['name'] in seen:raise ValueError('duplicate pinned shape')
   seen.add(s['name']);material,texture=p['shapes'][s['name']]
   if s['material']!=material or data['textures'][s['texture']]['name']!=texture or texture not in [x.get('name') for x in s['sourceMaterial']['samplers']]:raise ValueError('source water material changed')
   v=s['vertices']
   if len(v)%3:raise ValueError('partial source triangle')
   before=len(triangles)
   for i in range(0,len(v),3):
    t=v[i:i+3]
    if min(q[4] for q in t)<.8 or any(abs(q[1]-p['surface'])>1 for q in t):raise ValueError('source water face changed')
    xyz=[q[:3] for q in t];a,b,c=xyz
    if abs((b[2]-c[2])*(a[0]-c[0])+(c[0]-b[0])*(a[2]-c[2]))>=1:triangles.append(xyz)
   accepted.append({'shape':s['name'],'material':material,'texture':texture,'triangles':len(triangles)-before,'classification':'pinned-lagoon-surface','texture_is_source_sampler':True})
 if seen!=set(p['shapes']):raise ValueError('missing pinned water shape')
 # Keep connected segments whose source path crosses a water face and is
 # within the surface band. The route check remains the runtime layer guard.
 selected=[]
 for a,b in segments:
  if min(a[1],b[1])>p['surface']+1500 or max(a[1],b[1])<p['surface']-8000:continue
  samples=[a,b,tuple((a[i]+b[i])*.5 for i in range(3))]
  if any(contains(q[0],q[2],*tri) for q in samples for tri in triangles):selected.append((a,b))
 if not selected:raise ValueError('no pinned water route segments')
 path=out/'models'/f'{key}_water.bin';path.parent.mkdir(parents=True,exist_ok=True)
 payload=struct.pack('<4sII',b'WTR1',len(triangles),len(selected))
 payload+=b''.join(struct.pack('<9f',*[x for v in tri for x in v]) for tri in triangles)
 payload+=b''.join(struct.pack('<6f',*a,*b) for a,b in selected);path.write_bytes(payload)
 return {'content':key,'triangles':len(triangles),'route_points':len(points),'route_segments':len(selected),'accepted':accepted,'surface':p['surface'],'max_depth':8000,'source_pins':{k:sha(v) for k,v in files.items()},'course_recipe_sha256':sha(Path(__file__)),'metadata_sha256':sha(path),'path':str(path)}
if __name__=='__main__':
 a=argparse.ArgumentParser();a.add_argument('--output',type=Path,required=True);args=a.parse_args();args.output.mkdir(parents=True,exist_ok=True)
 records=[cook(k,args.output) for k in PINS];(args.output/'receipt.json').write_text(json.dumps(records,indent=2)+'\n');print(json.dumps(records,indent=2))
