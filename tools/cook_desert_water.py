"""Bounded MK8 Dry Dry Desert pool; leave geysers and the original course alone."""
from pathlib import Path
import hashlib,json,struct
from cook_water_surfaces import kmp
ROOT=Path(__file__).resolve().parents[1]
KEY='rd_dx_59_0'
PINS={
 "build/rd-courses/rd_dx_59_0/course/model.json": "3fc6f4ef9cb496f8d1577c736bded5e4365e857f932306753aabebd8512a7ab5",
 "assets/courses/rd_dx_59_0/course.kmp": "5df93145e3438730959e9fd92030d24d8abe9b23ff5ea004ce99c98217b8427e",
 "assets/courses/rd_dx_59_0/course.kcl": "1f3a26c26f57ca41722f7fed56decd2dc91542c7d19267489dd4cc01c2232494",
 "assets/courses/rd_dx_59_0/course_model.brres": "a7e88147ed4097d425f37f1e12a72b7739b35a46adf1be91ffb022e2bf62b528"
}

def cook(output):
 for relative,expected in PINS.items():
  assert hashlib.sha256((ROOT/relative).read_bytes()).hexdigest()==expected,relative
 data=json.loads((ROOT/f'build/rd-courses/{KEY}/course/model.json').read_text());triangles=[];accepted=[]
 for model in data['models']:
  for shape in model['shapes']:
   if shape['material']not in {'ef_sea','ef_water'}:continue
   before=len(triangles)
   for i in range(0,len(shape['vertices']),3):
    tri=shape['vertices'][i:i+3]
    assert min(v[4]for v in tri)>.99 and max(v[1]for v in tri)-min(v[1]for v in tri)<.1
    triangles.append([v[:3]for v in tri])
   accepted.append(dict(material=shape['material'],triangles=len(triangles)-before))
 assert len(triangles)==200
 points,segments=kmp(ROOT/f'assets/courses/{KEY}/course.kmp')
 raw=struct.pack('<4sII',b'WTR1',len(triangles),len(segments))+b''.join(struct.pack('<9f',*[x for v in tri for x in v])for tri in triangles)+b''.join(struct.pack('<6f',*a,*b)for a,b in segments)
 path=Path(output)/'models'/f'{KEY}_water.bin';path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(raw)
 return dict(content=KEY,path=str(path),triangles=len(triangles),routeSegments=len(segments),accepted=accepted,metadata_sha256=hashlib.sha256(raw).hexdigest(),course_recipe_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
