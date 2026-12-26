#!/usr/bin/env python3
"""Stage bounded presentation water metadata from explicitly water-like materials.
No OUT writes: review inventory/unknowns before publishing staged files.
"""
import argparse,concurrent.futures,hashlib,json,math,re,struct,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
WAVE={'yo_wave_tex','ef_wave','ef_wave1p_mip','ef_water01_alb','mt_water','ef_sea'}
WATER=re.compile(r'(?<![a-z])(waterf|water|pocha|river|lake|sea)(?![a-z])',re.I)
REJECT=re.compile(r'(lava|yogan|volcano|magma|fire|flame|waterfall|cascade|back|bottom|under|ura)',re.I)
NONCOLOUR=re.compile(r'(normal|nrm|bump|warp|indirect|distort|noise|mask|glow|spark|foam|caustic|ripple|reflection|shadow|alpha|specular|spec|sky|cloud)',re.I)
DIRECT_WATER=re.compile(r'(?<![a-z])(waterf|water|sea|river|lake)(?![a-z])',re.I)
DIRECT_EXCLUDED=re.compile(r'(kanban|poster|signboard|startline|strtline|water_floor|water_edge|river_edge|sea_edge|(?<![a-z])(ice|frozen|snow)(?![a-z]))',re.I)
def kmp(path):
 b=path.read_bytes();tag,size,n,h=struct.unpack_from('>4sIHH',b);assert tag==b'RKMD' and size==len(b)
 points=[];groups=[]
 for i in range(n):
  p=h+struct.unpack_from('>I',b,16+i*4)[0]
  count=struct.unpack_from('>H',b,p+4)[0]
  if b[p:p+4]==b'ENPT':points=[struct.unpack_from('>3f',b,p+8+20*j) for j in range(count)]
  if b[p:p+4]==b'ENPH':groups=[(b[p+8+16*j],b[p+9+16*j],list(b[p+16+16*j:p+22+16*j])) for j in range(count)]
 segments=[]
 for start,length,nxt in groups:
  assert start+length<=len(points)
  for i in range(start,start+length-1):segments.append((points[i],points[i+1]))
  if length:
   for i in nxt:
    if i!=255 and i<len(groups) and groups[i][1]:segments.append((points[start+length-1],points[groups[i][0]]))
 return points,segments
def process(row,stage_root=None):
 key=row['content']; model=ROOT/'build/rd-courses'/key/'course/model.json'; kp=ROOT/'assets/courses'/key/'course.kmp'
 if not model.exists() or not kp.exists():return {'content':key,'status':'missing-model-or-kmp'}
 try:
  if key == 'rd_dx_106_0':
   from cook_lagoon_water import cook
   result=cook(key,Path(stage_root) if stage_root else ROOT/'build/dx-feedback-14/water-staged')
   path=Path(result['path'])
   try:file=str(path.relative_to(ROOT))
   except ValueError:file=str(path)
   return {'content':key,'status':'staged','model_sha256':result['source_pins']['model'],'kmp_sha256':result['source_pins']['kmp'],'kcl_sha256':result['source_pins']['kcl'],'course_recipe_sha256':result['course_recipe_sha256'],'triangles':result['triangles'],'route_points':result['route_points'],'route_segments':result['route_segments'],'accepted':result['accepted'],'excluded_or_unknown':[],'file':file}
  data=json.loads(model.read_bytes()); route,segments=kmp(kp);tris=[]; accepted=[]; unknown=[]
  for m in data['models']:
   for s in m['shapes']:
    projected=bool(s.get('waterIndirect'))
    texture=data['textures'][s['texture']]['name'] if s.get('texture',-1)>=0 else ''
    name=s['name'];mat=s['material']; label=mat+' '+name
    water_name=bool(WATER.search(label))
    # Direct water requires BOTH a water surface material/shape and an
    # explicitly water-named colour texture which is a real source sampler.
    # Indirect/normal/decoration maps and sky objects are not colour surfaces.
    samplers=[p.get('name','') for p in s.get('sourceMaterial',{}).get('samplers',[])]
    direct=not projected and water_name and bool(DIRECT_WATER.search(texture)) and not NONCOLOUR.search(texture) and not re.search(r'(?:_n|_nor|_nm)(?:\.|\d|$)',texture,re.I) and texture in samplers
    if not projected and not direct:
     if water_name and (DIRECT_WATER.search(texture) or any(DIRECT_WATER.search(n) for n in samplers)):
      unknown.append([name,mat,texture,'direct-unconfirmed-colour-or-binding'])
     continue
    # This source has inconsistent normals on two top faces and a duplicate
    # underside with opposite normals. Its complete source hash pins the fix.
    ds_sha={'rd_dx_84_0':'303d8fedeab15da5b01aceb2ae5dca4da274c67c3ac3b47109fc894aea0804d0','rd_dx_84_2':'11408e39ffd3a6f0ccac4153112a907b5c25c72b45959b7146da112e7879c5e3'}
    ds_top=key in ds_sha and name=='WALL_H_01__ws_NS_roadBelt02.008'
    if key in ds_sha and name=='WALL_H_01__ws_NS_roadBelt02.009':unknown.append([name,mat,texture,'known-underside']);continue
    if ds_top and hashlib.sha256(model.read_bytes()).hexdigest()!=ds_sha[key]:raise ValueError('DS water source changed')
    if direct and DIRECT_EXCLUDED.search(label+' '+texture):unknown.append([name,mat,texture,'direct-nonsurface']);continue
    if REJECT.search(label) or re.search(r'(sky|skydome|cloud)',label,re.I):unknown.append([name,mat,texture,'excluded-name']);continue
    if projected and (texture.lower() not in WAVE or not water_name):unknown.append([name,mat,texture,'ambiguous-water-identity']);continue
    before=len(tris);v=s['vertices']
    for i in range(0,len(v),3):
     a,b,c=v[i:i+3]
     # Normal is the source transformed normal; winding may be reversed by export.
     if not ds_top and min(x[4] for x in (a,b,c))<0.8:continue
     ax,ay,az=a[:3];bx,by,bz=b[:3];cx,cy,cz=c[:3]
     den=(bz-cz)*(ax-cx)+(cx-bx)*(az-cz)
     if abs(den)<1:continue
     # No steep surface or waterfall; limit from actual triangle geometry.
     if max(ay,by,cy)-min(ay,by,cy)>150:continue
     xmin=min(ax,bx,cx)-4000;xmax=max(ax,bx,cx)+4000;zmin=min(az,bz,cz)-4000;zmax=max(az,bz,cz)+4000
     low=min(ay,by,cy)-4100;hi=max(ay,by,cy)+1500
     if not any(xmin<=x<=xmax and zmin<=z<=zmax and low<=y<=hi for x,y,z in route):continue
     tris.append([ax,ay,az,bx,by,bz,cx,cy,cz])
    if len(tris)>before:accepted.append({'shape':name,'material':mat,'texture':texture,'triangles':len(tris)-before,'classification':'projected' if projected else 'direct','texture_is_source_sampler':texture in samplers})
  if len(tris)>12000:raise ValueError('too many triangles')
  out=(Path(stage_root) if stage_root else ROOT/'build/dx-feedback-14/water-staged')/'models'/f'{key}_water.bin'
  if tris:
   out.parent.mkdir(parents=True,exist_ok=True);payload=struct.pack('<4sII',b'WTR1',len(tris),len(segments))
   payload+=b''.join(struct.pack('<9f',*t) for t in tris)+b''.join(struct.pack('<6f',*a,*b) for a,b in segments);out.write_bytes(payload)
  try:file=str(out.relative_to(ROOT))
  except ValueError:file=str(out)
  return {'content':key,'status':'staged' if tris else 'none','model_sha256':hashlib.sha256(model.read_bytes()).hexdigest(),'kmp_sha256':hashlib.sha256(kp.read_bytes()).hexdigest(),'triangles':len(tris),'route_points':len(route),'route_segments':len(segments),'accepted':accepted,'excluded_or_unknown':unknown,'file':file if tris else None}
 except Exception as e:return {'content':key,'status':'error','error':str(e)}
def main():
 a=argparse.ArgumentParser();a.add_argument('--jobs',type=int,default=2);a.add_argument('--verify-registry',action='store_true',help='Rebuild staged candidates independently and write a source-pinned registry');a.add_argument('--stage-root',type=Path);a.add_argument('--inventory-path',type=Path,default=ROOT/'build/dx-feedback-14/water-inventory.json');a.add_argument('--registry-output',type=Path,default=ROOT/'build/dx-feedback-14/water-registry.json');a.add_argument('--delivery-output',type=Path,default=ROOT/'build/dx-feedback-14/water-delivery.json');args=a.parse_args();catalog=json.loads((ROOT/'project/deluxe-official-catalog.json').read_text())
 allrows=[e for c in catalog['categories'] for e in c['entries']]; lookup={'rd_'+e['key'].replace(':','_'):{**e,'content':'rd_'+e['key'].replace(':','_')} for e in allrows if 'stock_course' not in e}
 if args.verify_registry:
  inventory=json.loads(args.inventory_path.read_text())
  old={r['content']:r for r in inventory['results'] if r['status']=='staged'}
  if any(r['status'] not in ('staged','none') for r in inventory['results']):raise ValueError('water inventory contains errors or missing source')
  if not set(old)<=set(lookup):raise ValueError('water candidate is not in current nonstock catalog')
  recipe=hashlib.sha256(Path(__file__).read_bytes()).hexdigest();items={};delivery=[]
  with tempfile.TemporaryDirectory(prefix='water-rebuild-') as temp:
   rows=[lookup[k] for k in sorted(old)]
   with concurrent.futures.ProcessPoolExecutor(max_workers=args.jobs) as pool: rebuilt=list(pool.map(process,rows,[temp]*len(rows)))
   for r in rebuilt:
    key=r['content'];original=old[key]
    if r['status']!='staged' or any(r.get(k)!=original.get(k) for k in ('model_sha256','kmp_sha256','accepted','triangles','route_segments')):raise ValueError('water source or classification changed: '+key)
    generated=ROOT/r['file'];staged=ROOT/original['file']
    generated_sha=hashlib.sha256(generated.read_bytes()).hexdigest();staged_sha=hashlib.sha256(staged.read_bytes()).hexdigest()
    if generated_sha!=staged_sha:raise ValueError('water metadata cannot be reproduced: '+key)
    receipt=ROOT/'build/rd-courses'/key/'receipt.json'
    if not receipt.is_file():raise ValueError('missing geometry receipt: '+key)
    items[key]={'metadata_path':'models/'+key+'_water.bin','metadata_sha256':generated_sha,'model_json_sha256':r['model_sha256'],'kmp_sha256':r['kmp_sha256'],'geometry_receipt_sha256':hashlib.sha256(receipt.read_bytes()).hexdigest(),'recipe_sha256':recipe}
    if key == 'rd_dx_106_0':
     items[key].update(course_recipe_path='tools/cook_lagoon_water.py',course_recipe_sha256=r['course_recipe_sha256'],kcl_sha256=r['kcl_sha256'])
    delivery.append({'content':key,'path':'models/'+key+'_water.bin','staged':original['file'],'bytes':staged.stat().st_size,'sha256':generated_sha})
  registry={'version':1,'recipe_path':'tools/cook_water_surfaces.py','recipe_sha256':recipe,'courses':items}
  delivery_path=args.delivery_output;delivery_path.parent.mkdir(parents=True,exist_ok=True);tmp=delivery_path.with_suffix('.tmp');tmp.write_text(json.dumps(delivery,indent=2)+'\n');tmp.replace(delivery_path)
  path=args.registry_output;path.parent.mkdir(parents=True,exist_ok=True);tmp=path.with_suffix('.tmp');tmp.write_text(json.dumps(registry,indent=2,sort_keys=True)+'\n');tmp.replace(path)
  print('registry verified',len(items),'recipe',recipe);return
 paths=list((ROOT/'build/rd-courses').glob('*/course/model.json'))
 names=[p.parent.parent.name for p in paths];rows=[lookup[n] for n in names if n in lookup]
 with concurrent.futures.ProcessPoolExecutor(max_workers=args.jobs) as pool: result=list(pool.map(process,rows,[args.stage_root]*len(rows)))
 report={'policy':'projected: known wave texture plus water semantics; direct: source-bound water-named colour texture plus water surface semantics; near-horizontal/upward normals and near ENPT; no sky/lava/falls; native wet wins per kart','models_scanned':len(paths),'candidates':len(rows),'results':result}
 p=args.inventory_path;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(json.dumps(report,indent=2)+'\n');print('processed',len(rows),'staged',sum(r['status']=='staged' for r in result),'triangles',sum(r.get('triangles',0) for r in result),'errors',[r for r in result if r['status']=='error'])
if __name__=='__main__':main()
