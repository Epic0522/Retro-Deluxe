#!/usr/bin/env python3
"""Inventory RD source material features and authored collision dependencies.

This read-only audit groups source GX programs. A source group is pending
reference validation until independent material/render/collision tests accept it.
"""
import argparse
import hashlib
import json
from pathlib import Path
from functools import lru_cache

from cook_retro_deluxe import ROOT, OUT, entries
from import_courses import kmp_database
from model_sources import visual_entry
from devkitpro import tool


def fingerprint(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True, separators=(',', ':')).encode()).hexdigest()


def exported_materials(folder):
    data = json.loads((folder / 'model.json').read_text())
    textures = {texture['name'] for texture in data['textures']}
    warnings = data.get('limitations', [])
    records = []
    for model in data['models']:
        for shape in model['shapes']:
            material = shape.get('sourceMaterial', {})
            gx = material.get('gxMaterial', {})
            samplers = material.get('samplers', [])
            # A representative is valid only for the same source constants,
            # coordinate transforms and lighting inputs as every grouped use.
            # Texture identifiers may differ, but generated lighting textures
            # select a distinct compiler/runtime path.
            program = dict(gx=gx, primaryMap=shape.get('primaryMap'),
                           secondaryMap=shape.get('secondaryMap'),
                           sourceInputs={key: material.get(key) for key in (
                               'translucent', 'lightSetIdx', 'fogIdx', 'texSrts',
                               'indTexMatrices', 'colorMatRegs', 'colorAmbRegs',
                               'colorRegisters', 'colorConstants')},
                           samplers=[dict({k: v for k, v in sampler.items() if k != 'name'},
                                          generatedLight=sampler.get('name') in ('lm_0', 'lm_1'))
                                     for sampler in samplers])
            # Material names are identifiers, so identical programs can share tests.
            program['gx'] = {k: v for k, v in gx.items() if k != 'name'}
            used = set()
            for stage in gx.get('tevStages', []):
                color_inputs = [stage.get('colorIn' + letter) for letter in 'ABCD']
                alpha_inputs = [stage.get('alphaIn' + letter) for letter in 'ABCD']
                if 8 in color_inputs or 9 in color_inputs or 4 in alpha_inputs:
                    used.add(stage.get('texMap', -1))
            missing = []
            for index in sorted(used):
                if 0 <= index < len(samplers):
                    name = samplers[index]['name']
                    if name not in textures:
                        missing.append(name)
            relevant = [warning for warning in warnings
                        if warning.endswith(': ' + shape['material'])]
            records.append(dict(group=fingerprint(program), material=shape['material'],
                                shape=shape['name'], source=str(folder.relative_to(ROOT))
                                if folder.is_relative_to(ROOT) else str(folder),
                                stages=len(gx.get('tevStages', [])),
                                primaryTexture=shape.get('texture', -1),
                                secondaryTexture=shape.get('secondary', -1),
                                reflection=shape.get('reflection'),
                                missingSourceTextures=missing, warnings=relevant,
                                program=program))
    return records


@lru_cache(maxsize=None)
def _file_sha(path, identity):
    value = hashlib.sha256(Path(path).read_bytes()).hexdigest()
    if file_identity(path) != identity:
        raise ValueError('Source proof file changed during hashing')
    return value


def file_identity(path):
    stat = Path(path).stat()
    return stat.st_dev, stat.st_ino, stat.st_size, stat.st_mtime_ns, stat.st_ctime_ns


def file_sha(path):
    return _file_sha(str(path), file_identity(path))


def load_stock_proofs():
    path = ROOT / 'build/dx-feedback-11/provenance-phase8/proof-index.json'
    if not path.is_file():
        return {}
    data = json.loads(path.read_text())
    if (data.get('version') != 1 or
        data.get('manifest_sha256') != file_sha(ROOT / 'project/wii-stock-assets.json') or
        data.get('exporter_sha256') != file_sha(ROOT / 'build/dx-feedback-11/provenance-phase8/export_brres.snapshot.mjs')):
        return {}
    proofs = {(row['key'], row['mesh']): row for row in data['proofs']}
    overlay = ROOT / 'build/dx-feedback-11/provenance-phase13/stock-proof-index.json'
    if overlay.is_file():
        updated = json.loads(overlay.read_text())
        if updated.get('parent_sha256') == file_sha(path):
            for row in updated.get('proofs', []):
                key = row['key'], row['mesh']
                original = proofs.get(key)
                if original is None:
                    continue
                # A local geometry replacement changes the containing receipt
                # and list. Every original source/archive/export pin survives.
                allowed = dict(original, listing_sha256=row.get('listing_sha256'),
                               receipt_sha256=row.get('receipt_sha256'))
                if row == allowed:
                    proofs[key] = row
    return proofs


def proven_stock_folder(entry, mesh, proofs):
    row = proofs.get((entry['key'], mesh))
    if not row: return None
    try:
        manifest = json.loads((ROOT/'project/wii-stock-assets.json').read_text())
        stock = next(s for s in manifest['courses'] if s['id'] == row['stock_id'])
        receipt = json.loads(Path(row['receipt']).read_text())
        if (stock['key'] != row['asset_key'] or stock['archive_sha256'] != row['archive_sha256'] or
            row['archive'] != str(OUT/stock['archive']) or
            (receipt.get('key'), receipt.get('content'), receipt.get('stock_course'), receipt.get('asset_key'), receipt.get('archive_sha256')) !=
            (entry['key'], entry['content'], stock['id'], stock['key'], stock['archive_sha256'])): return None
        if any(file_sha(row[p]) != row[h] for p,h in [('archive','archive_sha256'),('brres','brres_sha256'),('listing','listing_sha256'),('receipt','receipt_sha256')]): return None
        folder = Path(row['folder'])
        if file_sha(folder/'model.json') != row['model_json_sha256']: return None
        listing = Path(row['listing'])
        if row['kind'] == 'course':
            if listing not in (OUT/'models'/(entry['content']+'.list'), OUT/'models'/(entry['content']+'_sky.list')) or mesh not in listing.read_text().split(): return None
            expected = 'course_model.brres' if listing.name == entry['content']+'.list' else 'vrcorn_model.brres'
            if row['resource'] != expected: return None
            part = 'mesh' if expected == 'course_model.brres' else 'sky'
            if mesh not in [p['name'] for p in receipt.get(part, [])]: return None
        elif row['kind'] == 'object':
            if listing != OUT/'models'/(entry['content']+'_visuals.list'): return None
            found = [visual_entry(line) for line in listing.read_text().splitlines() if line.strip()]
            if not any(a+'.brres' == row['resource'] and b == row['model'] and c == mesh for a,b,c,_ in found): return None
            if not any(o['resource']+'.brres' == row['resource'] and o['model'] == row['model'] and o['gmdl'] == mesh for o in receipt.get('objects', [])): return None
        else: return None
        base = ROOT/'build/dx-feedback-11/provenance-phase8/recovered'/stock['key']
        if Path(row['brres']) != base/'input'/row['resource'] or folder != base/'exports'/mesh: return None
        expected_sources = [base/'input'/n for n in ('course_model.brres','vrcorn_model.brres') if (base/'input'/n).is_file()] if row['kind'] == 'object' else []
        if row.get('texture_sources') != {str(p): file_sha(p) for p in expected_sources}: return None
        if Path(row['receipt']) != ROOT/'build/rd-courses'/entry['content']/'receipt.json': return None
        document = json.loads((folder/'model.json').read_text())
        if [m['name'] for m in document['models']] != [row['model']]: return None
        return folder
    except (OSError, ValueError, KeyError, StopIteration):
        return None


def load_shared_proofs():
    path = ROOT/'build/dx-feedback-11/provenance-phase9/proof-index.json'
    if not path.is_file(): return {}
    data = json.loads(path.read_text())
    expected = [('exporter_sha256', ROOT/'build/dx-feedback-11/provenance-phase8/export_brres.snapshot.mjs'),
                ('catalog_sha256', ROOT/'build/retro-deluxe-6.13.4/catalog.json'),
                ('source_files_sha256', ROOT/'build/retro-deluxe-6.13.4/source-files.json')]
    if data.get('version') != 1 or any(data.get(k) != file_sha(v) for k,v in expected): return {}
    return {(r['key'],r['mesh']):r for r in data['proofs']}


def proven_shared_folder(entry, mesh, proofs):
    row = proofs.get((entry['key'],mesh))
    if not row: return None
    try:
        base=ROOT/'build/dx-feedback-11/provenance-phase9'
        data_root=ROOT/'data/retro-deluxe/6.13.4/RetroDeluxe6'
        listing=OUT/'models'/(entry['content']+'_visuals.list')
        receipt=ROOT/'build/rd-courses'/entry['content']/'receipt.json'
        oldreceipt=OUT/'models'/(mesh.rsplit('_',1)[0]+'-receipt.json')
        if (row['content'] != entry['content'] or Path(row['listing']) != listing or
            Path(row['receipt']) != receipt or Path(row['old_receipt']) != oldreceipt): return None
        old=json.loads(oldreceipt.read_text()); rd=json.loads(receipt.read_text())
        if not any(p.get('name') == mesh for p in old.get('parts', [])): return None
        parts=Path(old['source']).parts; n=parts.index('object-exports'); name,resdir,moddir=parts[n+1:n+4]
        resource,model=row['resource'],row['model']
        safe=lambda value: ''.join(c if c.isalnum() else '_' for c in value.lower())
        if not name.startswith('rd_ct_') or resdir!=safe(resource) or moddir!=safe(model): return None
        rows=[visual_entry(line) for line in listing.read_text().splitlines() if line.strip()]
        if not any(a==resource and b==model and c==mesh for a,b,c,_ in rows): return None
        if not any(o['resource']==resource and o['model']==model and o['gmdl']==mesh for o in rd.get('objects',[])): return None
        files={v['path']:v['sha256'] for v in json.loads((ROOT/'build/retro-deluxe-6.13.4/source-files.json').read_text())['files']}
        archive=Path(entry['archive']); archive=archive if archive.is_absolute() else data_root/archive
        expected=entry.get('archive_sha256') or files[entry['archive']]
        if str(archive)!=row['archive'] or expected!=row['archive_sha256']: return None
        catalog=json.loads((ROOT/'build/retro-deluxe-6.13.4/catalog.json').read_text())
        def walk(x):
            if isinstance(x,dict):
                if 'key' in x and 'archive' in x: yield x
                for v in x.values(): yield from walk(v)
            elif isinstance(x,list):
                for v in x: yield from walk(v)
        _,cat,idx,var=name.split('_'); oldentry=next(x for x in walk(catalog) if x['key']==f'{cat}:{int(idx)}:{int(var)}')
        oldarchive=data_root/oldentry['archive']
        if str(oldarchive)!=row['old_archive'] or files[oldentry['archive']]!=row['old_archive_sha256']: return None
        if any(file_sha(row[p]) != row[h] for p,h in [('archive','archive_sha256'),('old_archive','old_archive_sha256'),('brres','brres_sha256'),('old_brres','brres_sha256'),('listing','listing_sha256'),('receipt','receipt_sha256'),('old_receipt','old_receipt_sha256')]): return None
        if Path(row['brres'])!=base/'inputs'/('current_'+entry['content'])/(resource+'.brres') or Path(row['old_brres'])!=base/'inputs'/('old_'+name)/(resource+'.brres'): return None
        token=hashlib.sha256((row['brres_sha256']+'/'+model).encode()).hexdigest()
        folder=base/'exports'/token
        if str(folder)!=row['folder'] or file_sha(folder/'model.json')!=row['model_json_sha256']: return None
        doc=json.loads((folder/'model.json').read_text())
        if [m['name'] for m in doc['models']]!=[model]: return None
        return folder
    except (OSError,ValueError,KeyError,StopIteration,IndexError): return None

def load_procedural_proofs():
    path=ROOT/'build/dx-feedback-11/provenance-phase9/procedural-proof-index.json'
    try:
        data=json.loads(path.read_text())
        if (data.get('version')!=1 or
            data['manifest_sha256']!=file_sha(data['manifest']) or
            data['stock_manifest_sha256']!=file_sha(ROOT/'project/wii-stock-assets.json') or
            data['generator_sha256']!=file_sha(ROOT/'tools/cook_course_mii_heads.py') or
            data['tex3ds_sha256']!=file_sha(tool('tex3ds'))): return {}
        return {(r['key'],r['mesh']):r for r in data['proofs']}
    except (OSError,ValueError,KeyError): return {}


def proven_procedural_source(entry,mesh,proofs):
    row=proofs.get((entry['key'],mesh))
    if not row: return None
    try:
        stock=next(s for s in json.loads((ROOT/'project/wii-stock-assets.json').read_text())['courses'] if s['id']==row['stock_id'])
        manifest=Path('assets/mii/course-portraits/statue-portraits.json')
        data=json.loads(manifest.read_text()); source=next(x for x in data['statues'] if x['course']==stock['key'])
        image=next(x for x in source['images'] if x['index']==row['index'])
        receipt=ROOT/'build/rd-courses'/entry['content']/'receipt.json'; listing=OUT/'models'/(entry['content']+'_visuals.list'); rd=json.loads(receipt.read_text())
        name=f"mii_statue_{stock['id']:02d}_{row['index']}"; model=f"face_{row['index']}"
        if (mesh!=name or row['content']!=entry['content'] or row['asset_key']!=stock['key'] or
            row['resource']!='__MiiStatueHeads' or row['model']!=model or
            (rd.get('stock_course'),rd.get('asset_key'),rd.get('archive_sha256'))!=(stock['id'],stock['key'],stock['archive_sha256'])): return None
        if (row['archive']!=str(OUT/stock['archive']) or row['archive_sha256']!=stock['archive_sha256'] or
            row['listing']!=str(listing) or row['receipt']!=str(receipt) or
            row['image']!=str(manifest.parent/image['image']) or row['image_sha256']!=image['sha256'] or row['source_hashes']!=source['sourceHashes']): return None
        if any(file_sha(row[p])!=row[h] for p,h in [('archive','archive_sha256'),('image','image_sha256'),('listing','listing_sha256'),('receipt','receipt_sha256')]): return None
        if any(file_sha(ROOT/'build/dx-feedback-11/provenance-phase8/recovered'/stock['key']/'input'/n)!=h for n,h in source['sourceHashes'].items()): return None
        if [row['resource'],model,mesh,'-'] not in [visual_entry(x) for x in listing.read_text().splitlines() if x.strip()]: return None
        if not any(o['resource']==row['resource'] and o['model']==model and o['gmdl']==mesh and o['bank']=='-' for o in rd.get('objects',[])): return None
        if (rd['reused_wii_payloads'].get('models/'+mesh+'.gmdl')!=row['mesh_sha256'] or rd['reused_wii_payloads'].get('textures/'+mesh+'.t3x')!=row['texture_sha256']): return None
        return dict(model=mesh, sourceType='prepared-mii-statue-billboard', imageSha256=row['image_sha256'], renderingAcceptance='pending', status='procedural-source-review')
    except (OSError,ValueError,KeyError,StopIteration): return None

def source_folder(mesh, entry=None, proofs=None, shared=None):
    prefix = mesh.rsplit('_', 1)[0]
    receipt = OUT / 'models' / (prefix + '-receipt.json')
    if receipt.is_file():
        folder = Path(json.loads(receipt.read_text())['source'])
        if (folder / 'model.json').is_file(): return folder
    return (proven_stock_folder(entry, mesh, proofs or {}) or proven_shared_folder(entry, mesh, shared or {})) if entry else None


def audit(selected, destination):
    destination.mkdir(parents=True, exist_ok=True)
    cache, groups, courses = {}, {}, []
    proofs = load_stock_proofs()
    shared = load_shared_proofs()
    procedural = load_procedural_proofs()
    for entry in selected:
        content = entry['content']
        issues, models, procedural_sources = [], [], []
        for suffix in ('.list', '_sky.list'):
            path = OUT / 'models' / (content + suffix)
            if path.is_file():
                models.extend(path.read_text().split())
            else:
                issues.append(dict(kind='missing-model-list', path=str(path)))
        path = OUT / 'models' / (content + '_visuals.list')
        if path.is_file():
            models.extend(visual_entry(line)[2] for line in path.read_text().splitlines() if line.strip())
        else:
            issues.append(dict(kind='missing-object-list', path=str(path)))
        course_groups = set()
        for mesh in dict.fromkeys(models):
            proc = proven_procedural_source(entry, mesh, procedural)
            if proc:
                procedural_sources.append(proc)
                issues.append(dict(kind='procedural-source-review', model=mesh))
                continue
            folder = source_folder(mesh, entry, proofs, shared)
            if folder is None or not (folder / 'model.json').is_file():
                issues.append(dict(kind='source-export-unavailable', model=mesh))
                continue
            if folder not in cache:
                cache[folder] = exported_materials(folder)
            for row in cache[folder]:
                key = row['group']
                if key not in groups:
                    groups[key] = dict(program=row['program'], example={k: v for k, v in row.items()
                                                                       if k != 'program'},
                                       courses=[], status='pending-independent-reference')
                if entry['key'] not in groups[key]['courses']:
                    groups[key]['courses'].append(entry['key'])
                course_groups.add(key)
                if row['warnings'] or row['missingSourceTextures']:
                    issues.append(dict(kind='source-material-review', model=mesh,
                                       material=row['material'], group=key,
                                       warnings=row['warnings'], missingSourceTextures=row['missingSourceTextures']))
        folder = ROOT / 'assets/courses' / content
        kmp = folder / 'course.kmp'
        authored_collisions = sorted(p.name for p in folder.glob('*.kcl') if p.name != 'course.kcl')
        objects = []
        if kmp.is_file():
            for obj in kmp_database(kmp)['GOBJ']['records']:
                objects.append(dict(index=obj['index'], id=obj['id'], position=obj['position'],
                                    rotation=obj['rotation'], scale=obj['scale'], route=obj['route'],
                                    settings=obj['settings']))
        else:
            issues.append(dict(kind='missing-source-kmp'))
        courses.append(dict(key=entry['key'], index=entry['runtime_index'], name=entry['name'],
                            materialGroups=sorted(course_groups), proceduralSources=procedural_sources, issues=issues,
                            authoredCollisionFiles=authored_collisions, objects=objects,
                            renderingAcceptance='pending', collisionAcceptance='pending'))
        print('AUDIT', entry['key'], len(course_groups), 'groups', len(issues), 'review items', flush=True)
    summary = dict(courses=len(courses), raceVersions=sum(e['category'] != 'bt' for e in selected),
                   distinctSourceExports=len(cache), materialGroups=len(groups),
                   coursesWithReviewItems=sum(bool(row['issues']) for row in courses),
                   proceduralSourceReferences=sum(len(row['proceduralSources']) for row in courses),
                   proceduralReviewCount=sum(len(row['proceduralSources']) for row in courses),
                   independentReferenceGroupsPassed=0, targetAcceptance='pending')
    (destination / 'courses.json').write_text(json.dumps(courses, ensure_ascii=False, indent=2) + '\n')
    (destination / 'material-groups.json').write_text(json.dumps(groups, ensure_ascii=False, indent=2) + '\n')
    (destination / 'summary.json').write_text(json.dumps(summary, indent=2) + '\n')
    print('PASS inventory', json.dumps(summary), flush=True)
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--keys', nargs='+', default=['all'])
    parser.add_argument('--out', type=Path, default=ROOT / 'build/rd-compatibility')
    args = parser.parse_args()
    selected = [entry for entry in entries() if 'all' in args.keys or entry['key'] in args.keys]
    if not selected:
        parser.error('No matching course keys')
    audit(selected, args.out)


if __name__ == '__main__':
    main()
