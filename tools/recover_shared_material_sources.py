#!/usr/bin/env python3
"""Recover shared source only when old-receipt and current archive BRRES agree."""
import hashlib,json,os,subprocess,sys,re
from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parent),str(Path(__file__).resolve().parents[1]/'vendor/gclib')]
from cook_retro_deluxe import ROOT, OUT, entries
from cook_course_objects import mdl0_names
from model_sources import visual_entry
from unpack_szs import unpack
BASE=ROOT/'build/dx-feedback-11/provenance-phase9'
SNAP=ROOT/'build/dx-feedback-11/provenance-phase8/export_brres.snapshot.mjs'
DATA=ROOT/'data/retro-deluxe/6.13.4/RetroDeluxe6'
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def walk(x):
 if isinstance(x,dict):
  if 'key' in x and 'archive' in x:yield x
  for v in x.values():yield from walk(v)
 elif isinstance(x,list):
  for v in x:yield from walk(v)
def main():
 BASE.mkdir(parents=True,exist_ok=True)
 catalog=ROOT/'build/retro-deluxe-6.13.4/catalog.json'; sources=ROOT/'build/retro-deluxe-6.13.4/source-files.json'
 old={e['key']:e for e in walk(json.loads(catalog.read_text()))}; files={v['path']:v['sha256'] for v in json.loads(sources.read_text())['files']}; current={e['key']:e for e in entries()}
 report=json.loads((ROOT/'build/dx-feedback-11/audit-phase8-final/courses.json').read_text()); todo=[(c['key'],i['model']) for c in report for i in c['issues'] if i['kind']=='source-export-unavailable' and not i['model'].startswith('mii_')]
 extracted={}; exports={}; proofs=[]; failures=[]
 def extract(archive,expected,label):
  archive=Path(archive)
  if sha(archive)!=expected:raise ValueError('archive SHA mismatch')
  key=(str(archive),expected)
  if key not in extracted:
   folder=BASE/'inputs'/label;unpack(archive,folder);extracted[key]=folder
  return extracted[key]
 for key,mesh in todo:
  try:
   e=current[key];receipt=ROOT/'build/rd-courses'/e['content']/'receipt.json'; rd=json.loads(receipt.read_text());listing=OUT/'models'/(e['content']+'_visuals.list')
   found=[visual_entry(x) for x in listing.read_text().splitlines() if x.strip() and visual_entry(x)[2]==mesh]
   if len(found)!=1:raise ValueError('no unique current list binding')
   resource,model,_,_=found[0]
   if not any(o['resource']==resource and o['model']==model and o['gmdl']==mesh for o in rd['objects']):raise ValueError('current receipt does not bind object')
   oldreceipt=OUT/'models'/(mesh.rsplit('_',1)[0]+'-receipt.json');oldr=json.loads(oldreceipt.read_text()); src=Path(oldr['source']); parts=src.parts
   if not any(part.get('name') == mesh for part in oldr.get('parts', [])):raise ValueError('old receipt missing mesh')
   n=parts.index('object-exports'); oldname,resdir,moddir=parts[n+1:n+4]
   if not re.fullmatch(r'rd_ct_\d+_\d+',oldname):raise ValueError('not explicit old CT source')
   if resdir!=''.join(ch if ch.isalnum() else '_' for ch in resource.lower()) or moddir!=''.join(ch if ch.isalnum() else '_' for ch in model.lower()):raise ValueError('old source resource/model mismatch')
   _,cat,idx,var=oldname.split('_'); oldentry=old[f'{cat}:{int(idx)}:{int(var)}']; oldpath=oldentry['archive'];oldarchive=DATA/oldpath;oldhash=files[oldpath]
   oldinput=extract(oldarchive,oldhash,'old_'+oldname); path=e['archive']; archive=Path(path) if Path(path).is_absolute() else DATA/path; ahash=e.get('archive_sha256') or files[path]; curinput=extract(archive,ahash,'current_'+e['content']);
   brres=curinput/(resource+'.brres');oldbrres=oldinput/(resource+'.brres')
   if sha(brres)!=sha(oldbrres):raise ValueError('current and original BRRES SHA differ')
   if model not in mdl0_names(brres):raise ValueError('source missing MDL0')
   token=hashlib.sha256((sha(brres)+'/'+model).encode()).hexdigest();folder=BASE/'exports'/token
   if token not in exports:
    folder.mkdir(parents=True,exist_ok=True);env={**os.environ,'MKW_FREEZE_NONLINEAR_UV':'1','MKW_OBJECT_MATERIALS':'1','MKW_RETAIL_LIGHTING':'1'}
    proc=subprocess.run(['node',str(SNAP),str(brres),str(folder),model],env=env,capture_output=True,text=True);(folder/'export.log').write_text(proc.stdout+proc.stderr)
    if proc.returncode:raise ValueError('export failed')
    doc=json.loads((folder/'model.json').read_text())
    if [m['name'] for m in doc['models']]!=[model] or any('sourceMaterial' not in s for m in doc['models'] for s in m['shapes']):raise ValueError('invalid source export')
    exports[token]=folder
   proofs.append(dict(key=key,content=e['content'],mesh=mesh,resource=resource,model=model,archive=str(archive),archive_sha256=ahash,brres=str(brres),brres_sha256=sha(brres),old_archive=str(oldarchive),old_archive_sha256=oldhash,old_brres=str(oldbrres),old_receipt=str(oldreceipt),old_receipt_sha256=sha(oldreceipt),listing=str(listing),listing_sha256=sha(listing),receipt=str(receipt),receipt_sha256=sha(receipt),folder=str(folder),model_json_sha256=sha(folder/'model.json')))
  except Exception as error:failures.append(dict(key=key,mesh=mesh,reason=str(error)))
 index=dict(version=1,exporter_sha256=sha(SNAP),catalog_sha256=sha(catalog),source_files_sha256=sha(sources),proofs=proofs,failures=failures)
 (BASE/'proof-index.json').write_text(json.dumps(index,indent=2)+'\n');print('DONE',len(proofs),'fail',len(failures),flush=True)
if __name__=='__main__':main()
