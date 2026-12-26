#!/usr/bin/env python3
"""Stage fixed-tick scene maps; never publish, pack, or alter source maps."""
import argparse, concurrent.futures, hashlib, json, os, struct, subprocess, time, traceback
from pathlib import Path
from PIL import Image
from cook_retro_deluxe import entries, ROOT, OUT
from cook_race_map import TEX3DS
from preview_assets import ObjectFrames
from model_sources import visual_entry
import race_map_bake as rb

WORK = ROOT/'build/dx-feedback-14/map-bake/staging'
SAMPLER = ROOT/'build/course-preview-host/preview-scene'
ESCALATOR = Path('build/standalone-romfs/models/coconut_escalator_000.gmdl')
RECIPES = ['tools/stage_rd_map_snapshots.py','tools/race_map_bake.py','tools/preview_assets.py','tools/preview-host/scene_objects.cpp','tools/preview-host/scene_objects.hpp','tools/course_preview_scene.cpp','tools/gx_material.py','tools/gx_tev_reference.py','tools/cook_race_map.py','tools/rd_map_photo.py','project/rd-map-photo-policy.json']

def digest(path):
 h=hashlib.sha256()
 with path.open('rb') as f:
  while block:=f.read(1024*1024):h.update(block)
 return h.hexdigest()

def pins(paths):
 return {str(p):digest(p) for p in sorted(set(Path(p) for p in paths))}

def sampler_sources():
 receipt=json.loads((ROOT/'build/rd-entry/compile-receipt.json').read_text())
 sources=[name for name in receipt['source_sha256'] if name.startswith('vendor/kinoko/')]
 sources+=['src/cpu_ai.cpp','src/race_grid.cpp','src/race_intro.cpp','src/intro_clearance.cpp','src/course_object_kinds.cpp','src/course_object_movers.cpp','src/object_bank.cpp','src/race_items.cpp','src/item_native.cpp','src/item_world.cpp','src/shell_guidance.cpp','tools/preview-host/scene_objects.cpp','tools/course_preview_scene.cpp']
 headers=[p for folder in ['include','vendor/kinoko','tools/preview-host'] for p in (ROOT/folder).rglob('*') if p.suffix in ['.h','.hh','.hpp','.inc'] and not p.name.startswith('._')]
 signature=hashlib.sha256(b''.join(p.read_bytes() for p in sorted(headers))).digest()
 for name in sources:
  stamp=(ROOT/'build/course-preview-host'/(name.replace('/','_')+'.o')).with_suffix('.sha256')
  expected=hashlib.sha256(signature+(ROOT/name).read_bytes()).hexdigest()
  if not stamp.is_file() or stamp.read_text()!=expected:raise RuntimeError('sampler source requires rebuild: '+name)
 return pins([*[ROOT/name for name in sources],*headers])

def baked_format(path):
 with path.open('rb') as f: header=f.read(5)
 if len(header)!=5:raise ValueError('truncated texture header '+str(path))
 code=struct.unpack('<HBBB',header)[2]
 try:return {3:'rgb565',12:'etc1'}[code]
 except KeyError:raise ValueError('unsupported map texture format '+str(code)+' '+str(path))

def build_inputs(e, info):
 key=e['content']; asset=e.get('asset_key',key)
 files=[ROOT/'build/rd-maps'/(key+'.json'), ROOT/'assets/courses'/asset/'course.kcl', ROOT/'assets/courses'/asset/'course.kmp', OUT/'Race/Course'/(key+'.szs'),OUT/'models'/(key+'.list'),OUT/'models'/(key+'_visuals.list')]
 if 'stock_course' in e:
  original=Path('assets/courses')/asset
  for filename in ('course.kcl','course.kmp'):
   source=ROOT/'assets/courses'/asset/filename;reference=original/filename
   if digest(source)!=digest(reference):raise ValueError('stock source differs from accepted original: '+str(source))
   files.append(reference)
  source_archive=Path(e['archive'])
  if digest(source_archive)!=e['archive_sha256']:raise ValueError('stock archive differs from catalog source: '+key)
  files.append(source_archive)
 files.extend(ROOT/'build/rd-maps'/info[field] for field in ('texture','overview'))
 light=ROOT/'assets/courses'/asset/'posteffect/posteffect.blight'
 if 'stock_course' in e:
  reference_light=original/'posteffect/posteffect.blight'
  if light.is_file()!=reference_light.is_file() or light.is_file() and digest(light)!=digest(reference_light):raise ValueError('stock lighting source mismatch: '+key)
  if reference_light.is_file():files.append(reference_light)
 if light.is_file():files.append(light)
 from rd_map_photo import extra_models, input_paths
 files.extend(input_paths(key))
 names=set((OUT/'models'/(key+'.list')).read_text().split())
 names.update(extra_models(key))
 if extra_models(key):files.append(OUT/'models'/(key+'_sky.list'))
 for line in (OUT/'models'/(key+'_visuals.list')).read_text().splitlines():
  if not line.strip():continue
  _,_,model,bank=visual_entry(line);names.add(model)
  if bank!='-':files.append(rb.course_path('models/'+bank+'.dobj'))
 if e['native_slot']==5:names.add('coconut_escalator_000')
 for name in names:
  if name=='coconut_escalator_000':
   path=ESCALATOR; folder=ESCALATOR.parents[2]/'coconut-exports/coconut_escalator';files.extend([folder/'model.json',folder/'tex_0.bin'])
  else:path=rb.course_path('models/'+name+'.gmdl')
  files.append(path);part=rb.Part(path)
  for tex in part.textures:
   if name=='coconut_escalator_000':continue
   files.append(rb.course_path('textures/'+tex+'.t3x'))
 return pins(files)

def one(e):
 global FRAMES
 os.environ['MKW_MAP_ESCALATOR_MODEL']=str(ESCALATOR)
 key=e['content']; asset=e.get('asset_key',key);dest=WORK/'courses'/key;dest.mkdir(parents=True,exist_ok=True)
 result={'key':e['key'],'content':key,'index':e['runtime_index']};start=time.monotonic()
 try:
  info=json.loads((ROOT/'build/rd-maps'/(key+'.json')).read_text())
  if info['index']!=e['asset_index']: raise ValueError('metadata asset identity mismatch')
  source_pins=build_inputs(e,info)
  pvo=dest/'snapshot.pvo';env={**os.environ,'MKW_MAP_ESCALATOR_MODEL':str(ESCALATOR)}
  cmd=[str(SAMPLER),'Race/Course/'+key+'.szs',str(e['native_slot']),str(ROOT/'assets/courses'/asset/'course.kmp'),str(pvo),'1','--map-snapshot']
  r=subprocess.run(cmd,cwd=OUT,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,timeout=120)
  (dest/'sample.log').write_text(r.stdout)
  if r.returncode:raise RuntimeError('sampler exit '+str(r.returncode))
  FRAMES=ObjectFrames(pvo);frames=list(FRAMES)
  if len(frames)!=1:raise ValueError('expected exactly one snapshot')
  rb.Texture.cache.clear()
  image,stats=rb.bake(asset,key,'Race/Course/'+asset+'.szs',info['frame'],info['size'],object_snapshot=pvo,lighting_asset=asset if 'stock_course' in e else None)
  if image.size!=tuple(info['size']):raise ValueError('map size changed')
  artifacts=[]
  for field,im in [('texture',image),('overview',image.resize(tuple(info['overviewSize']),Image.Resampling.LANCZOS))]:
   name=Path(info[field]);
   if name.is_absolute() or '..' in name.parts:raise ValueError('invalid asset path')
   fmt=baked_format(ROOT/'build/rd-maps'/name)
   if info.get('textureFormat') and info['textureFormat']!=fmt:raise ValueError('map format disagrees with metadata')
   png=dest/name.with_suffix('.png'); png.parent.mkdir(parents=True,exist_ok=True);im.save(png);out=dest/name
   subprocess.run([str(TEX3DS),'-f',fmt,'-q','high','-z','none','-o',str(out),str(png)],check=True,stdout=subprocess.DEVNULL)
   if baked_format(out)!=fmt:raise ValueError('generated map format mismatch')
   artifacts.append({'field':field,'name':str(name),'format':fmt,'size':list(im.size),'sha256':digest(out),'png_sha256':digest(png),'bytes':out.stat().st_size})
  if source_pins!=pins(source_pins):raise RuntimeError('source changed during bake')
  override_counts={str(bit):sum(bool(int(o['flags'])&bit) for record in frames[0] for o in record[3]) for bit in (1,2,4,8,16,32,64)}
  snapshot_sha=digest(pvo)
  info['staticObjectSnapshot']={'tick':0,'assetKey':asset,'snapshotSha256':snapshot_sha,'samplerSha256':digest(SAMPLER)}
  info['stats']=stats;info['t3xBytes']=sum(a['bytes'] for a in artifacts)
  metadata=dest/(key+'.json');metadata.write_text(json.dumps(info,indent=2)+'\n')
  result.update(success=True,seconds=round(time.monotonic()-start,3),assetKey=asset,frame=info['frame'],size=info['size'],overviewSize=info['overviewSize'],draws=len(frames[0]),override_counts=override_counts,snapshot_sha256=snapshot_sha,metadata_sha256=digest(metadata),sources=source_pins,artifacts=artifacts,stats=stats)
 except Exception as ex:
  result.update(success=False,seconds=round(time.monotonic()-start,3),error=str(ex),traceback=traceback.format_exc())
 (dest/'receipt.json').write_text(json.dumps(result,indent=2)+'\n')
 return result

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--jobs',type=int,default=4);p.add_argument('--keys',nargs='*');args=p.parse_args()
 if not 1<=args.jobs<=4:p.error('jobs must be 1..4')
 all_entries=entries(); selected=[e for e in all_entries if not args.keys or e['key'] in args.keys]
 if args.keys and set(args.keys)!={e['key'] for e in selected}:p.error('unknown keys')
 WORK.mkdir(parents=True,exist_ok=True)
 sampler_pins=sampler_sources()
 global_pins=pins([SAMPLER,Path(TEX3DS),ESCALATOR,OUT/'Race/Common.szs',ROOT/'project/deluxe-official-catalog.json',*[ROOT/p for p in RECIPES]])
 (WORK/'preflight.json').write_text(json.dumps({'global_pins':global_pins,'sampler_source_pins':sampler_pins,'keys':[e['key'] for e in selected]},indent=2)+'\n')
 print('Staging',len(selected),'maps; jobs',args.jobs,flush=True)
 with concurrent.futures.ProcessPoolExecutor(max_workers=args.jobs) as pool:
  rows=[]
  for row in pool.map(one,selected):
   rows.append(row);print(('PASS ' if row['success'] else 'FAIL ')+row['key']+' '+str(row['seconds'])+'s '+row.get('error',''),flush=True)
 changed=[name for name,old in {**global_pins,**sampler_pins}.items() if not Path(name).is_file() or digest(Path(name))!=old]
 try:sampler_sources()
 except RuntimeError as ex:changed.append(str(ex))
 summary={'tick':0,'jobs':args.jobs,'global_pins':global_pins,'sampler_source_pins':sampler_pins,'changed':changed,'requested':len(selected),'passed':sum(r['success'] for r in rows),'failed':[r for r in rows if not r['success']],'receipts':[str(WORK/'courses'/r['content']/'receipt.json') for r in rows]}
 (WORK/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
 if changed:raise RuntimeError('recipe or sampler source changed during batch: '+str(changed))
 if summary['failed']:raise SystemExit(1)
if __name__=='__main__':main()
