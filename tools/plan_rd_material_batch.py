#!/usr/bin/env python3
"""Plan provenance-checked endpoint material recooks, without reading runtime payloads."""
import hashlib, io, json, os, struct, sys, subprocess, tempfile
from pathlib import Path
from functools import lru_cache
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'vendor/gclib'))
from gclib.yaz0_yay0 import Yaz0
from cook_retro_deluxe import ROOT, OUT, entries
from cook_course_objects import mdl0_names
from model_sources import visual_entry
from audit_rd_compatibility import (exported_materials, source_folder, load_stock_proofs,
    load_shared_proofs, proven_stock_folder, proven_shared_folder, file_sha)

BASE=ROOT/'build/dx-feedback-11'
INPUTS=BASE/'material-batch-inputs'
RECOVERY='--recover-pre-stock' in sys.argv
TARGET=BASE/('material-batch-recovered-plan.json' if RECOVERY else 'material-batch-plan-after-publish.json')
RECOVERY_MESHES={'obj1032_sun__sun_000','obj1088_itembox__itembox_000','obj1091_sun__sun_000','obj1085_sun__sun_000','obj1094_itembox__itembox_000'}
CANDIDATES=BASE/'register-phase14-candidates.json'
RESOURCES={'itembox','pocha','pochayogan','sun'}

def digest_value(value):
    return hashlib.sha256(json.dumps(value,sort_keys=True,separators=(',',':')).encode()).hexdigest()

def identity(path):
    return {'path':str(path),'sha256':file_sha(path)}

def stable_job_id(job):
    stable={k:job[k] for k in ('mesh','bank','stem','texture_prefix','resource','model','source_export','archive','brres','texture_sources','owner','shared')}
    stable['source_model_sha256']=job['source_proof']['source_model']['sha256']
    stable['raw_textures']=[(t['name'],t['suffix'],t['sha256']) for t in job['source_proof']['raw_textures']]
    stable['adapter']=job['source_proof']['adapter']
    return digest_value(stable)

def old_catalog_entry(content):
    _, category, index, variant = content.split('_')
    key=f'{category}:{int(index)}:{int(variant)}'
    def walk(value):
        if isinstance(value,dict):
            if value.get('key')==key and 'archive' in value: yield value
            for child in value.values():yield from walk(child)
        elif isinstance(value,list):
            for child in value:yield from walk(child)
    matches=list(walk(json.loads((ROOT/'build/retro-deluxe-6.13.4/catalog.json').read_text())))
    if len(matches)!=1:raise ValueError('old owner catalog key not unique')
    return matches[0]

def archive_inputs(path, expected):
    path=Path(path)
    if file_sha(path)!=expected: raise ValueError('archive SHA mismatch')
    if len(expected)!=64 or any(c not in '0123456789abcdef' for c in expected):raise ValueError('invalid archive SHA')
    directory=INPUTS/expected;index=directory/'index.json'
    try:
        cached=json.loads(index.read_text()); files=cached['files']
        if cached.get('version')!=1 or cached.get('parserVersion')!='u8-root-brres-v1' or cached.get('archive_sha256')!=expected or not isinstance(files,dict):raise ValueError('cache schema mismatch')
        for name,sha in files.items():
            if not isinstance(name,str) or name in ('.','..') or '/' in name or '\\' in name or not name.lower().endswith('.brres') or not isinstance(sha,str) or len(sha)!=64 or any(c not in '0123456789abcdef' for c in sha):raise ValueError('unsafe cached entry')
            p=directory/name
            if p.is_symlink() or not p.is_file() or file_sha(p)!=sha:raise ValueError('cached BRRES changed')
        return {name:directory/name for name in files}
    except (OSError,ValueError,TypeError,KeyError):pass
    data=path.read_bytes()
    if data[:4]==b'Yaz0': data=Yaz0.decompress(io.BytesIO(data)).getvalue()
    if data[:4]!=b'U\xaa8-': raise ValueError('invalid source U8')
    root=struct.unpack_from('>I',data,4)[0];count=struct.unpack_from('>I',data,root+8)[0];strings=root+count*12
    stack=[(Path(),count)];found={}
    for i in range(1,count):
        while i>=stack[-1][1]:stack.pop()
        info,offset,size=struct.unpack_from('>III',data,root+i*12);pos=strings+(info&0xffffff)
        name=data[pos:data.index(0,pos)].decode()
        if '/' in name or '\\' in name or name=='..' or (name=='.' and not info>>24):raise ValueError('unsafe U8 name')
        relative=stack[-1][0]/name
        if info>>24:stack.append((relative,size));continue
        if offset+size>len(data):raise ValueError('truncated U8')
        if len(relative.parts)!=1 or not name.lower().endswith('.brres'):continue
        if name in found:raise ValueError('duplicate root BRRES')
        raw=data[offset:offset+size];target=directory/name
        if not target.is_file() or hashlib.sha256(raw).hexdigest()!=file_sha(target):
            directory.mkdir(parents=True,exist_ok=True);tmp=target.with_suffix(target.suffix+'.tmp');tmp.write_bytes(raw);os.replace(tmp,target)
        found[name]=target
    directory.mkdir(parents=True,exist_ok=True)
    record={'version':1,'parserVersion':'u8-root-brres-v1','archive_sha256':expected,'files':{n:file_sha(p) for n,p in sorted(found.items())}}
    pending=index.with_suffix('.tmp');pending.write_text(json.dumps(record,sort_keys=True)+'\n');os.replace(pending,index)
    return found

@lru_cache(maxsize=None)
def materials(folder):return exported_materials(Path(folder))

def main():
    candidates=json.loads(CANDIDATES.read_text()); wanted={x['group'] for x in candidates if x['result'].get('program')}
    catalog=entries();bycontent={x['content']:x for x in catalog};stock=load_stock_proofs();shared_proofs=load_shared_proofs()
    grouped={};failures=[];pins={str(CANDIDATES):file_sha(CANDIDATES)}
    for entry in catalog:
        content=entry['content'];listing=OUT/'models'/(content+'_visuals.list');receipt=ROOT/'build/rd-courses'/content/'receipt.json'
        try:
            rd=json.loads(receipt.read_text()); rows=[visual_entry(x) for x in listing.read_text().splitlines() if x.strip()]
            pins[str(listing)]=file_sha(listing);pins[str(receipt)]=file_sha(receipt)
        except Exception as exc:
            failures.append({'key':entry['key'],'reason':'listing/receipt: '+str(exc)});continue
        for resource,model,mesh,bank in rows:
            if RECOVERY and mesh not in RECOVERY_MESHES:continue
            if resource.lower() not in RESOURCES:continue
            ref={'key':entry['key'],'content':content}
            try:
                if not any((x.get('resource'),x.get('model'),x.get('gmdl'),x.get('bank'))==(resource,model,mesh,bank) for x in rd.get('objects',[])):
                    raise ValueError('visual row has no exact receipt object/bank')
                folder=source_folder(mesh,entry,stock,shared_proofs)
                if not folder:raise ValueError('no source export/proof')
                hits=[x for x in materials(str(folder)) if x['group'] in wanted]
                producer=OUT/'models'/(mesh.rsplit('_',1)[0]+'-receipt.json')
                saved=json.loads(producer.read_text()).get('material_batch_source') if producer.is_file() else None
                if not hits and saved:
                    hits=[x for x in materials(saved['source_export']) if x['group'] in wanted]
                if not hits:continue
                spec=(mesh,bank,resource,model);old=grouped.setdefault(spec,{'source':str(folder),'hits':hits,'refs':[]})
                if old['source']!=str(folder):
                    # Multiple sources may represent the same mesh only with identical candidate semantics.
                    if {(x['group'],x['shape'],x['material']) for x in old['hits']}!={(x['group'],x['shape'],x['material']) for x in hits}:
                        raise ValueError('shared mesh has conflicting source semantics')
                old['refs'].append(ref)
            except Exception as exc:failures.append({**ref,'mesh':mesh,'bank':bank,'resource':resource,'model':model,'reason':str(exc)})
    jobs=[]
    for (mesh,bank,resource,model),item in grouped.items():
      try:
        source=Path(item['source']);sourcejson=source/'model.json';doc=json.loads(sourcejson.read_text());pins[str(sourcejson)]=file_sha(sourcejson)
        receipt=OUT/'models'/(mesh.rsplit('_',1)[0]+'-receipt.json')
        mr=json.loads(receipt.read_text()) if receipt.is_file() else None
        if mr:
            pins[str(receipt)]=file_sha(receipt)
            if not any(x.get('name')==mesh for x in mr.get('parts',[])):raise ValueError('mesh absent from cook receipt')
        previous=mr.get('material_batch_source') if mr else None
        if previous:
            if any(previous.get(k)!=v for k,v in [('mesh',mesh),('bank',bank),('resource',resource),('model',model)]):
                raise ValueError('saved producer identity mismatch')
            if previous.get('job_id')!=stable_job_id(previous):raise ValueError('saved producer job id mismatch')
            for record in [previous['archive'],previous['brres'],*previous['texture_sources'],previous['source_proof']['source_model'],*previous['source_proof']['raw_textures']]:
                if file_sha(Path(record['path']))!=record['sha256']:raise ValueError('saved producer source SHA mismatch: '+record['path'])
            original=Path(previous['source_export'])
            olddoc=json.loads((original/'model.json').read_text())
            def shape_map(data):
                return {(s['name'],s['material']):s['sourceMaterial'] for m in data['models'] for s in m['shapes']}
            oldshapes=shape_map(olddoc);newshapes=shape_map(doc)
            for hit in previous['source_proof']['shape_candidates']:
                key=(hit['shape'],hit['material'])
                if key not in oldshapes or oldshapes[key]!=newshapes.get(key):raise ValueError('saved original source candidate mismatch')
            job=dict(previous);job['references']=sorted(item['refs'],key=lambda x:x['key']);jobs.append(job)
            continue
        proofrow=None; proofkind=None
        for ref in item['refs']:
            entry=next(x for x in catalog if x['key']==ref['key'])
            if proven_shared_folder(entry,mesh,shared_proofs):
                proofrow=shared_proofs[(ref['key'],mesh)];proofkind='shared-phase9';break
            if proven_stock_folder(entry,mesh,stock):
                proofrow=stock[(ref['key'],mesh)];proofkind='stock-phase8-13';break
        owner_path=Path(mr['source']) if mr else None
        owner_content=None
        if owner_path and 'object-exports' in owner_path.parts:
            owner_content=owner_path.parts[owner_path.parts.index('object-exports')+1]
        owner_receipt=None
        if owner_content in bycontent and owner_path==source:
            owner=bycontent[owner_content];owner_receipt=ROOT/'build/rd-courses'/owner_content/'receipt.json';od=json.loads(owner_receipt.read_text());pins[str(owner_receipt)]=file_sha(owner_receipt)
            use_deluxe=bool(owner.get('stock_course') is not None and owner.get('deluxe_archive') and owner.get('deluxe_archive_sha256'))
            if RECOVERY or use_deluxe:
                if not owner.get('deluxe_archive') or not owner.get('deluxe_archive_sha256') or any(od.get(k)!=owner[k] for k in ('deluxe_archive','deluxe_archive_sha256')) or od.get('key')!=owner['key']:
                    raise ValueError('missing/mismatched pre-stock Deluxe archive pins')
                archive=Path(owner['deluxe_archive']);expected=owner['deluxe_archive_sha256']
            else:
                archive=Path(owner['archive']);archive=archive if archive.is_absolute() else ROOT/'data/retro-deluxe/6.13.4/RetroDeluxe6'/archive
                known={x['path']:x['sha256'] for x in json.loads((ROOT/'build/retro-deluxe-6.13.4/source-files.json').read_text())['files']}
                expected=owner.get('archive_sha256') or known.get(owner['archive'])
                if not expected or (od.get('archive_sha256') is not None and od['archive_sha256']!=expected) or od.get('key')!=owner['key'] or od.get('archive')!=owner['archive']:
                    raise ValueError('owner catalog/receipt archive identity missing')
            extracted=archive_inputs(str(archive),expected);brres=extracted.get(resource+'.brres')
            if not brres:raise ValueError('owner archive lacks exact BRRES')
            local=ROOT/'assets/courses'/owner_content/(resource+'.brres')
            if not local.is_file() or file_sha(local)!=file_sha(brres):raise ValueError('owner local BRRES differs from archive')
            sources=[extracted[n] for n in ('course_model.brres','vrcorn_model.brres') if n in extracted]
            for p in sources:
                local_tex=ROOT/'assets/courses'/owner_content/p.name
                if not local_tex.is_file() or file_sha(local_tex)!=file_sha(p):raise ValueError('external source BRRES differs from archive')
            owner_name=owner['name']; proofkind='pre-stock Deluxe archive pin' if (RECOVERY or use_deluxe) else 'active-owner'; shared=True
        elif proofrow and proofkind=='shared-phase9':
            if not mr or not owner_content or not owner_content.startswith('rd_ct_'):raise ValueError('missing old CT owner receipt')
            archive=Path(proofrow['archive']);brres=Path(proofrow['brres'])
            if (proofrow['resource'],proofrow['model'])!=(resource,model):raise ValueError('shared proof identity mismatch')
            sources=[brres.parent/n for n in ('course_model.brres','vrcorn_model.brres') if (brres.parent/n).is_file()]
            owner_name=old_catalog_entry(owner_content)['name'];shared=True
        elif proofrow and proofkind=='stock-phase8-13':
            archive=Path(proofrow['archive']);brres=Path(proofrow['brres'])
            if (proofrow['resource'],proofrow['model'])!=(resource+'.brres',model):raise ValueError('stock proof identity mismatch')
            owner_content=proofrow['content'];owner_name=proofrow['asset_key'];shared=False
            sources=[Path(p) for p in proofrow['texture_sources']]
        else:raise ValueError('missing verified phase9/stock source proof')
        if owner_content=='rd_dx_79_1' and resource.lower()=='sun':raise ValueError('sun 79 owner adapter requires special context')
        if model not in mdl0_names(brres):raise ValueError('named MDL0 missing')
        # Fresh named export from pinned BRRES, using the production texture
        # lookup order. Compare by texture identity, never by substring.
        env={**os.environ,'MKW_OBJECT_MATERIALS':'1','MKW_FREEZE_NONLINEAR_UV':'1','MKW_RETAIL_LIGHTING':'1',
             'MKW_TEXTURE_SOURCES':os.pathsep.join(map(str,sources))}
        snapshot=BASE/'provenance-phase8/export_brres.snapshot.mjs'
        with tempfile.TemporaryDirectory(prefix='rd-material-proof-') as tmp:
            run=subprocess.run(['node',str(snapshot),str(brres),tmp,model],env=env,capture_output=True,text=True)
            if run.returncode:raise ValueError('source exporter failed: '+run.stderr[-400:])
            fresh=json.loads((Path(tmp)/'model.json').read_text()); byname={t['name']:t for t in fresh['textures']}
            texture_pins=[]
            for t in doc['textures']:
                match=byname.get(t['name'])
                if not match or any(t.get(k)!=match.get(k) for k in ('width','height','format','paletteFormat')):raise ValueError('named source texture metadata mismatch: '+t['name'])
                for ext in ('.bin','.pal'):
                    old=source/(t['file']+ext);new=Path(tmp)/(match['file']+ext)
                    if old.is_file() and not new.is_file():raise ValueError('named source payload missing: '+t['name']+ext)
                    if new.is_file():
                        if old.is_file() and file_sha(old)!=file_sha(new):raise ValueError('named texture bytes mismatch: '+t['name']+ext)
                        if old.is_file(): verified=old
                        else:
                            raw=new.read_bytes();sha=hashlib.sha256(raw).hexdigest()
                            verified=INPUTS/'verified-textures'/sha
                            if not verified.is_file() or file_sha(verified)!=sha:
                                verified.parent.mkdir(parents=True,exist_ok=True)
                                pending=verified.with_suffix('.tmp');pending.write_bytes(raw);os.replace(pending,verified)
                        texture_pins.append({'name':t['name'],'suffix':ext,**identity(verified)})
                    elif ext=='.bin' or (ext=='.pal' and t.get('paletteFormat') is not None):
                        raise ValueError('named source texture payload missing: '+t['name']+ext)
        stem=mesh.rsplit('_',1)[0];texprefix='rrbatch_'+digest_value([mesh,bank,resource,model])[:16]
        job={'mesh':mesh,'bank':bank,'stem':stem,'texture_prefix':texprefix,'resource':resource,'model':model,'source_export':str(source),
             'archive':identity(archive),'brres':identity(brres),'texture_sources':[identity(p) for p in sources],
             'owner':{'key':owner_content,'name':owner_name},'shared':shared,'references':sorted(item['refs'],key=lambda x:x['key']),
             'source_proof':{'method':proofkind,'proof':proofrow,'owner_receipt':identity(owner_receipt) if owner_receipt else None,'mesh_receipt':identity(receipt) if mr else None,
                'source_model':identity(sourcejson),'raw_textures':texture_pins,'shape_candidates':[{k:h[k] for k in ('group','shape','material')} for h in item['hits']],
                'adapter':'cook_object_model; object materials, retail lighting, frozen nonlinear UV, owner course sources; Mii overrides empty'}}
        job['job_id']=stable_job_id(job);jobs.append(job)
      except Exception as exc:
        failures.append({'mesh':mesh,'bank':bank,'resource':resource,'model':model,'references':item['refs'],'reason':str(exc)})
    recipe=[Path(__file__),CANDIDATES,ROOT/'tools/audit_rd_compatibility.py',ROOT/'tools/cook_course_objects.py',ROOT/'project/deluxe-official-catalog.json',ROOT/'project/wii-stock-assets.json',ROOT/'build/retro-deluxe-6.13.4/catalog.json',ROOT/'build/retro-deluxe-6.13.4/source-files.json',BASE/'provenance-phase8/export_brres.snapshot.mjs',BASE/'provenance-phase8/proof-index.json',BASE/'provenance-phase9/proof-index.json',BASE/'provenance-phase13/stock-proof-index.json']
    for p in recipe:pins[str(p)]=file_sha(p)
    payload={'version':1,'input_signature':digest_value(pins),'input_pins':pins,'jobs':jobs,'failures':failures}
    pending=TARGET.with_suffix('.tmp');pending.write_text(json.dumps(payload,indent=2)+'\n');os.replace(pending,TARGET)
    print('jobs',len(jobs),'failures',len(failures),'references',sum(len(x['references']) for x in jobs),'output',TARGET)
if __name__=='__main__':main()
