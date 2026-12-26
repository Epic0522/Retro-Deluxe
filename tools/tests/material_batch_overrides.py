#!/usr/bin/env python3
"""Exercise registered assets through forced stock reuse in an isolated tree."""
import hashlib,json,struct,sys,tempfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path('tools').resolve()))
import material_batch_overrides as overrides
import reuse_wii_courses as reuse

def sha(b):return hashlib.sha256(b).hexdigest()
def model(texture):
 return struct.pack('<4s5I',b'GMDL',5,0,0,0,1)+texture.encode().ljust(64,b'\0')
with tempfile.TemporaryDirectory() as d:
 root=Path(d);out=root/'sd-card/3ds/rd-3ds';stage=root/'build/dx-feedback-11/material-batch-staging';registry=root/'build/dx-feedback-11/material-batch-overrides.json'
 recipe='a'*64;jobid='b'*64;work=stage/recipe/jobid;source=work/'output'; source.mkdir(parents=True)
 files={'models/obj.gmdl':model('rrbatch_new'),'models/obj.dobj':b'new-bank','textures/rrbatch_new.t3x':b'new-texture'}
 job={'job_id':jobid,'stem':'obj','mesh':'obj','bank':'obj','source_proof':{'method':'test'},'archive':{},'brres':{},'texture_sources':[]}
 rows=[]
 for name,data in files.items():
  p=source/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(data)
  dest=out/name;dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(data)
  rows.append({'path':name,'sha256':sha(data),'bytes':len(data)})
 receipt={'job':job,'signature':sha((recipe+json.dumps(job,sort_keys=True)).encode()),'targetApplied':True,'files':rows}
 staged=work/'staged.json';staged.write_text(json.dumps(receipt));(work.parent/'summary.json').write_text(json.dumps({'recipe':recipe,'applied':True,'receipts':[str(staged)]}))
 stockmodel=model('stock_tex');effect=struct.pack('<4s4I',b'REFX',1,0,0,20)
 stock={'models/base.gmdl':stockmodel,'textures/stock_tex.t3x':b'stock texture','textures/race-effects-00.bin':effect,'textures/map.t3x':b'map','textures/overview.t3x':b'overview'}
 (out/'models').mkdir(parents=True,exist_ok=True);(out/'models/base.list').write_text('base\n');(out/'models/course_00_visuals.list').write_text('itembox\titembox\tobj\tobj\n')
 source_archive=root/'course.szs';source_archive.write_bytes(b'source');manifest={'race_pack_sha256':'a'*64,'courses':[{'id':0,'key':'stock','prefix':'course_00','models':'models/base.list','sky':None,'archive_sha256':sha(b'source'),'archive':'Race/Course/course.szs','effect_roots':[],'map':{'texture':'textures/map.t3x','overview':'textures/overview.t3x'}}]}
 (root/'project').mkdir();(root/'project/wii-stock-assets.json').write_text(json.dumps(manifest));(root/'tools').mkdir();(root/'tools/material_batch_overrides.py').write_text('module');(root/'tools/cook_native_course.py').write_text('native')
 entry={'stock_course':0,'content':'rd_dx_0_0','archive':str(source_archive),'runtime_index':0,'name':'test','key':'dx:0:0'}
 def unpack(source,folder):folder.mkdir(parents=True,exist_ok=True);(folder/'course.kmp').write_bytes(b'fixture')
 with patch.object(overrides,'ROOT',root),patch.object(overrides,'OUT',out),patch.object(overrides,'STAGING',stage),patch.object(overrides,'REGISTRY',registry),patch.object(reuse,'ROOT',root),patch.object(reuse,'OUT',out),patch.object(reuse,'stock_payload',side_effect=lambda name:stock[name]),patch.object(reuse,'unpack',side_effect=unpack),patch.object(reuse,'cook_native_course',return_value={}),patch.object(reuse,'kmp_database',return_value={'STGI':{'records':[{'raw_hex':'03'}]}}):
  bad={**receipt,'targetApplied':False}
  try:overrides.register_outputs(bad,source,recipe);raise AssertionError('unapplied receipt registered')
  except ValueError:pass
  (work.parent/'summary.json').write_text(json.dumps({'recipe':recipe,'applied':False,'receipts':[str(staged)]}))
  try:overrides.register_outputs(receipt,source,recipe);raise AssertionError('unpublished summary registered')
  except ValueError:pass
  (work.parent/'summary.json').write_text(json.dumps({'recipe':recipe,'applied':True,'receipts':[str(staged)]}))
  before=overrides.registry_signature();overrides.register_outputs(receipt,source,recipe);assert before!=overrides.registry_signature()
  assert not overrides.valid_name('../models/obj.gmdl') and not overrides.valid_name('models/obj.json') and not overrides.valid_name('textures/../models/obj.gmdl')
  for name in files:(out/name).write_bytes(b'old')
  result=reuse.reuse_course(entry,force=True)
  for name,data in files.items():assert (out/name).read_bytes()==data,name
  assert (out/'models/base.gmdl').read_bytes()==stockmodel
  assert (out/'textures/stock_tex.t3x').read_bytes()==b'stock texture'
  assert set(result['material_batch_overrides'])==set(files)
  assert 'material-batch overrides applied' in result['limitations'][0]
  (source/'models/obj.gmdl').write_bytes(b'tampered')
  for force in [False,True]:
   try:reuse.reuse_course(entry,force=force);raise AssertionError('tampered staged bytes accepted')
   except ValueError as e:assert 'source changed' in str(e)
 print('PASS published registry, force reuse model/texture/bank, baseline, unapplied rejection, tamper rejection')
