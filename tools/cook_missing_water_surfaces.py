from pathlib import Path
import sys,json,re,struct,hashlib
R=Path(__file__).resolve().parents[1];W=Path(sys.argv[1]);sys.path.insert(0,str(R/'tools'))
from cook_retro_deluxe import entries
from cook_water_surfaces import kmp
from pack_rd_shared import index
active=entries();registr=json.loads((R/'project/rd-water-surfaces.json').read_text());rows=[]
for e in active:
 key=e['content']
 if len(sys.argv)>2 and key not in sys.argv[2:]:continue
 if 'stock_course'in e or (key in registr['courses']and len(sys.argv)<=2):continue
 kp=R/'assets/courses'/key/'course.kmp';points,segments=kmp(kp);triangles=[];accepted=[]
 for part in ['course','sky']:
  path=R/'build/rd-courses'/key/part/'model.json'
  if not path.exists():continue
  data=json.loads(path.read_text())
  for m in data['models']:
   for shape in m['shapes']:
    samplers=[s['name']for s in shape['sourceMaterial']['samplers']];label=shape['material']+' '+shape['name'];names=' '.join(samplers)
    if re.search('lava|yogan|waterfall|bottom|under|sky|cloud|soko',label+' '+names,re.I):continue
    identified=(re.search(r'(?<![a-z])(?:water|puddle|sea|river|lake)(?![a-z])',label,re.I)and re.search(r'water|yo_wave|sea|river|lake',names,re.I))or('yo_wave_tex'in samplers and 'yo_wave_warp'in samplers)or samplers==['yo_wave','yo_wave']
    # Donut Plains 3 MK8 names the water plane after the drowning surface.
    # The native colour wave and warp pair distinguish it from water plants.
    if key=='rd_dx_15_2' and shape['material']=='mat_pocha' and samplers==['ef_wave','ef_warp']:
     identified=True
    if not identified:continue
    n=len(triangles)
    for i in range(0,len(shape['vertices']),3):
     t=shape['vertices'][i:i+3]
     if len(t)!=3 or min(v[4]for v in t)<.8:continue
     a,b,c=[v[:3]for v in t]
     if max(v[1]for v in t)-min(v[1]for v in t)>150:continue
     if abs((b[2]-c[2])*(a[0]-c[0])+(c[0]-b[0])*(a[2]-c[2]))<1:continue
     low=min(v[1]for v in t)-4100;high=max(v[1]for v in t)+1500
     if not any(min(a[0],b[0],c[0])-4000<=x<=max(a[0],b[0],c[0])+4000 and min(a[2],b[2],c[2])-4000<=z<=max(a[2],b[2],c[2])+4000 and low<=y<=high for x,y,z in points):continue
     triangles.append([*a,*b,*c])
    if len(triangles)>n:accepted.append(dict(part=part,material=shape['material'],shape=shape['name'],samplers=samplers,triangles=len(triangles)-n))
 if triangles:
  out=W/'water-assets/models'/(key+'_water.bin');out.parent.mkdir(parents=True,exist_ok=True);out.write_bytes(struct.pack('<4sII',b'WTR1',len(triangles),len(segments))+b''.join(struct.pack('<9f',*t)for t in triangles)+b''.join(struct.pack('<6f',*a,*b)for a,b in segments));rows.append(dict(key=key,triangles=len(triangles),segments=len(segments),accepted=accepted,sha256=hashlib.sha256(out.read_bytes()).hexdigest(),path='models/'+out.name));print(key,len(triangles),accepted,flush=True)
(W/'water-staged.json').write_text(json.dumps(rows,indent=2)+'\n')
