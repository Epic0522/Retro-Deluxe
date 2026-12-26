#!/usr/bin/env python3
"""Source-pinned horizontal SW2 Falls water, with existing route/height guards."""
from pathlib import Path
import hashlib,json,struct,math
from cook_water_surfaces import kmp
ROOT=Path(__file__).resolve().parents[1]
KEY='rd_dx_155_0'
PINS={'course_model.brres':'2d8b855fd9d2eb19ff84622d9007f31ed77ebb2c8d9fa067a92a999856fc695a','course.kmp':'40f62e0439070cc1de71568e190b4a69ad9b8721c1f07888e0e3c068f7fcc291','course.kcl':'ee0cd813c979dfbe3cd060b2515e5ce0d6e89b2c7779374d39a004a96b4fca7b'}
def cook(model_path,output):
 for name,h in PINS.items():
  if hashlib.sha256((ROOT/'assets/courses'/KEY/name).read_bytes()).hexdigest()!=h:raise ValueError('SW2 water source changed: '+name)
 data=json.loads(Path(model_path).read_text());shapes=[s for m in data['models']for s in m['shapes']if s['name']=='Pos15__ef_wave1P_Mip__ef_wave1P_Mip'and s['material']=='ef_wave1P_Mip'];assert len(shapes)==1
 shape=shapes[0];assert data['textures'][shape['texture']]['name']=='yo_wave_tex'and shape['reflection']['mode']==11 and shape['reflection']['add']==15
 points,segments=kmp(ROOT/'assets/courses'/KEY/'course.kmp');triangles=[]
 for i in range(0,len(shape['vertices']),3):
  t=shape['vertices'][i:i+3]
  if min(v[4]for v in t)<.8 or max(v[1]for v in t)-min(v[1]for v in t)>150:continue
  a,b,c=t;den=(b[2]-c[2])*(a[0]-c[0])+(c[0]-b[0])*(a[2]-c[2])
  if abs(den)<1:continue
  if not any(min(v[0]for v in t)-4000<=p[0]<=max(v[0]for v in t)+4000 and min(v[2]for v in t)-4000<=p[2]<=max(v[2]for v in t)+4000 and min(v[1]for v in t)-4100<=p[1]<=max(v[1]for v in t)+1500 for p in points):continue
  triangles.append([v[:3]for v in t])
 assert triangles and len(triangles)<12000
 out=Path(output);out.mkdir(parents=True,exist_ok=True);p=out/(KEY+'_water.bin');raw=struct.pack('<4sII',b'WTR1',len(triangles),len(segments))+b''.join(struct.pack('<9f',*[x for v in t for x in v])for t in triangles)+b''.join(struct.pack('<6f',*a,*b)for a,b in segments);p.write_bytes(raw)
 return dict(content=KEY,path=str(p),triangles=len(triangles),routeSegments=len(segments),metadata_sha256=hashlib.sha256(raw).hexdigest(),course_recipe_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),kmp_sha256=PINS['course.kmp'],kcl_sha256=PINS['course.kcl'],model_json_sha256=hashlib.sha256(Path(model_path).read_bytes()).hexdigest(),policy='Only the pinned actual water material, upward near-horizontal faces near original ENPT; existing runtime depth/route guards remain')
