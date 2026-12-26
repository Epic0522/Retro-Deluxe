#!/usr/bin/env python3
"""Produce source-material proofs from SHA-pinned accepted stock archives."""
import concurrent.futures, hashlib, json, os, shutil, subprocess, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'vendor/gclib'))
from course_catalog import ROOT
from cook_course_objects import mdl0_names
from model_sources import visual_entry
from unpack_szs import unpack

BASE = ROOT / 'build/dx-feedback-11/provenance-phase8'
OUT = ROOT / 'sd-card/3ds/rd-3ds'
SNAPSHOT = BASE/'export_brres.snapshot.mjs'

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def process(stock):
    archive = OUT / stock['archive']
    if digest(archive) != stock['archive_sha256']:
        raise ValueError('archive SHA mismatch: ' + str(archive))
    matches = []
    for receipt in (ROOT/'build/rd-courses').glob('rd_dx_*/receipt.json'):
        data = json.loads(receipt.read_text())
        if (data.get('stock_course'), data.get('asset_key'), data.get('archive_sha256')) == (stock['id'], stock['key'], stock['archive_sha256']):
            matches.append((receipt, data))
    if len(matches) != 1:
        raise ValueError('expected one stock receipt for ' + stock['key'])
    receipt, entry = matches[0]
    directory = BASE/'recovered'/stock['key']
    inputs = directory/'input'
    unpack(archive, inputs)
    candidates = []
    for suffix, name in [('.list', 'course_model.brres'), ('_sky.list', 'vrcorn_model.brres')]:
        listing = OUT/'models'/(entry['content']+suffix)
        for mesh in listing.read_text().split():
            candidates.append((listing, mesh, name, None, 'course'))
    listing = OUT/'models'/(entry['content']+'_visuals.list')
    for line in listing.read_text().splitlines():
        if not line.strip(): continue
        resource, model, mesh, _ = visual_entry(line)
        if resource.startswith('__'): continue
        candidates.append((listing, mesh, resource+'.brres', model, 'object'))
    rows, failures = [], []
    for listing, mesh, resource, model, kind in candidates:
        try:
            brres = inputs/resource
            if not brres.is_file(): raise ValueError('archive lacks BRRES')
            names = mdl0_names(brres)
            if model is not None and model not in names: raise ValueError('archive lacks named model')
            if model is None and len(names) != 1: raise ValueError('course BRRES does not identify one model')
            model = model or names[0]
            folder = directory/'exports'/mesh
            folder.mkdir(parents=True, exist_ok=True)
            texture_sources = [inputs/n for n in ('course_model.brres','vrcorn_model.brres') if (inputs/n).is_file()] if kind == 'object' else []
            env = {**os.environ, 'MKW_FREEZE_NONLINEAR_UV':'1', 'MKW_RETAIL_LIGHTING':'1'}
            if kind == 'object':
                env.update(MKW_OBJECT_MATERIALS='1', MKW_TEXTURE_SOURCES=os.pathsep.join(map(str, texture_sources)))
            else: env['MKW_COURSE_MATERIALS']='1'
            run = subprocess.run(['node', str(SNAPSHOT), str(brres), str(folder), model], env=env, capture_output=True, text=True)
            (folder/'export.log').write_text(run.stdout+run.stderr)
            if run.returncode: raise ValueError('export failed')
            document = json.loads((folder/'model.json').read_text())
            if [m['name'] for m in document['models']] != [model] or any('sourceMaterial' not in s for m in document['models'] for s in m['shapes']):
                raise ValueError('export missing named model or sourceMaterial')
            rows.append(dict(key=entry['key'], content=entry['content'], mesh=mesh, stock_id=stock['id'], asset_key=stock['key'], archive=str(archive), archive_sha256=digest(archive), brres=str(brres), brres_sha256=digest(brres), resource=resource, model=model, kind=kind, listing=str(listing), listing_sha256=digest(listing), receipt=str(receipt), receipt_sha256=digest(receipt), folder=str(folder), model_json_sha256=digest(folder/'model.json'), texture_sources={str(p):digest(p) for p in texture_sources}))
        except Exception as e: failures.append(dict(key=entry['key'],mesh=mesh,reason=str(e)))
    return rows, failures

def main():
    shutil.copyfile(ROOT/'build/export_brres.mjs', SNAPSHOT)
    manifest = ROOT/'project/wii-stock-assets.json'
    stock = json.loads(manifest.read_text())['courses']
    proofs, failures = [], []
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        for rows, errors in pool.map(process, stock):
            proofs.extend(rows); failures.extend(errors)
            print('completed', len(proofs), 'proofs',len(failures),'failed', flush=True)
    output = dict(version=1, manifest_sha256=digest(manifest), exporter_sha256=digest(SNAPSHOT), proofs=proofs, failures=failures)
    (BASE/'proof-index.json').write_text(json.dumps(output, indent=2)+'\n')
    print('DONE',len(proofs),len(failures))
if __name__ == '__main__': main()
