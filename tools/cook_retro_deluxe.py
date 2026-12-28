#!/usr/bin/env python3
"""Convert explicitly selected RD content into independent course resources."""
import argparse
import concurrent.futures
import json
import os
from pathlib import Path
import shutil
import subprocess
import time
import hashlib
import tempfile

from course_catalog import ROOT
from cook_model import cook
from cook_course_objects import cook_course, cook_object_model, safe
from course_mii_textures import load_course_mii_textures
from import_courses import kmp_database
from unpack_szs import unpack
from cook_native_course import cook_native_course, presentation_signature

OUT = ROOT / 'sd-card/3ds/rd-3ds'
MII_LIBRARY = ROOT / 'project/rd-course-mii-library.json'

def course_texture_override_signature(key):
    return (hashlib.sha256((ROOT / 'tools/rd_1192_projected_albedo.py').read_bytes()).hexdigest()
            if key == 'rd_dx_119_2' else '')

def course_texture_overrides(key, source):
    """Reproduce the approved source-pinned MK8DX water-web removal."""
    if key != 'rd_dx_119_2':
        return {}
    from rd_1192_projected_albedo import make
    target = ROOT / 'build/rd-derived-textures' / key / 'projected-colour.png'
    target.parent.mkdir(parents=True, exist_ok=True)
    make(source, target)
    return {'T_Cnsw_38_RoadRainbow01_Alb': target}

def ensure_course_display(key, receipt, output):
    if key != 'rd_dx_127_1':
        return False
    from cook_rd_1271_brightness import apply_adjustment
    helper = ROOT / 'tools/cook_rd_1271_brightness.py'
    signature = hashlib.sha256(helper.read_bytes()).hexdigest()
    previous = receipt.get('display_adjustment')
    if previous and previous.get('helper_sha256') == signature:
        for row in previous['items']:
            for suffix, field in [('.png', 'png_sha256'), ('.t3x', 't3x_sha256')]:
                path = output / 'textures' / (row['stem'] + suffix)
                if not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest() != row[field]:
                    raise ValueError('Adjusted texture changed: ' + str(path))
        return False
    adjustment = apply_adjustment(output)
    adjustment['helper_sha256'] = signature
    receipt['display_adjustment'] = adjustment
    return True


def mii_signature(key):
    library = json.loads(MII_LIBRARY.read_text())
    if library.get('version') != 1 or not isinstance(library.get('textures'), list):
        raise ValueError('Invalid RD course Mii library')
    rows = [row for row in library['textures'] if row['course'] == key]
    if not rows:
        return ''
    # Fail closed on changed source/reference/image before an old receipt can
    # short circuit the normal cooker. Only this course's rows affect its key.
    load_course_mii_textures(MII_LIBRARY, key)
    payload = json.dumps(rows, sort_keys=True, separators=(',', ':')).encode()
    payload += (ROOT / 'tools/course_mii_textures.py').read_bytes()
    return hashlib.sha256(payload).hexdigest()


def geometry_signatures():
    """Recognize the exact preceding cooker before the Mii-only cache change."""
    model = (ROOT / 'tools/cook_model.py').read_bytes()
    objects = (ROOT / 'tools/cook_course_objects.py').read_bytes()
    morph = (ROOT / 'tools/cook_shape_morph.py').read_bytes()
    model += (ROOT / 'tools/rd_bridge_water.py').read_bytes()
    model += (ROOT / 'tools/rd_daisy_water.py').read_bytes()
    model += (ROOT / 'tools/rd_bangkok_feedback.py').read_bytes()
    model += (ROOT / 'tools/rd_squeaky_clean_water.py').read_bytes()
    current = hashlib.sha256(model + objects + morph).hexdigest()
    replacements = [
        (b"    shared = course.get('share_models', False)\n", b"    shared = course.get('share_models', False) and not mii_textures\n"),
        (b'        resource_shared = shared and resource not in mii_textures\n', b''),
        (b'if resource_shared and cached.is_file():', b'if shared and cached.is_file():'),
        (b'shared=resource_shared, encoded_textures=encoded, texture_overrides=', b'shared=shared, encoded_textures=encoded, texture_overrides='),
        (b'            if resource_shared:\n', b'            if shared:\n'),
    ]
    old = objects
    for new, prior in replacements:
        if old.count(new) != 1:
            return current, None
        old = old.replace(new, prior, 1)
    return current, hashlib.sha256(model + old + morph).hexdigest()


def apply_mii_library(entry, previous, output, work):
    """Re-export only proven Mii resources; return a revised receipt.

    The caller chooses staging or production output and owns publication of
    the resulting visuals list and receipt. Existing unrelated rows are kept.
    """
    key = entry['content']
    folder = ROOT / 'assets/courses' / key
    overrides, _ = load_course_mii_textures(MII_LIBRARY, key)
    old_resources = set(previous.get('mii_resources', []))
    resources = set(overrides) | old_resources
    objects = previous['objects']
    if not resources <= {row['resource'] for row in objects}:
        raise ValueError('Mii resource is absent from the existing visuals receipt')
    native = {'id': 1000 + entry.get('asset_index', entry['runtime_index']), 'key': key, 'name': entry['name'],
              'kind': 'arena' if entry['category'] == 'bt' else 'race', 'share_models': True}
    texture_sources = [folder / n for n in ('course_model.brres', 'vrcorn_model.brres') if (folder / n).is_file()]
    encoded = set()
    changed = []
    for row in objects:
        resource = row['resource']
        if resource not in resources:
            changed.append(row)
            continue
        archive = folder / (resource + '.brres')
        prefix = f"rrmii{entry.get('asset_index', entry['runtime_index'])}_{safe(resource)}"
        stem = f"{prefix}__{safe(row['model'])}"
        item = cook_object_model(course=native, archive=archive, model=row['model'],
            texture_sources=texture_sources, stem=stem, texture_prefix=prefix,
            work=work / safe(resource) / safe(row['model']), output=output,
            shared=False, encoded_textures=encoded, texture_overrides=overrides.get(resource, {}))
        if item is None or item['resource'] != resource or item['model'] != row['model']:
            raise ValueError(f'Mii model export failed: {resource}/{row["model"]}')
        changed.append(item)
    result = dict(previous)
    result['objects'] = changed
    result['mii_resources'] = sorted(overrides)
    result['mii_signature'] = mii_signature(key)
    return result


def entries():
    catalog = json.loads((ROOT / 'project/deluxe-official-catalog.json').read_text())
    if catalog.get('public_layout'):
        rows = sorted((e for c in catalog['categories'] for e in c['entries']),
                      key=lambda e: e['runtime_index'])
        return [dict(e, asset_index=e['legacy_index'], content=e.get('slot_content') or 'rd_' + e['key'].replace(':', '_'))
                for e in rows]
    main = [e for c in catalog['categories'] for e in c['entries'] if not e['variant']]
    variants = [e for c in catalog['categories'] for e in c['entries'] if e['variant']]
    # Append preferred additions so existing indexed courses keep their slots.
    variants.sort(key=lambda entry: bool(entry.get('append_runtime_entry', entry.get('variant_priority'))))
    return [{**e, 'runtime_index': i, 'asset_index': e.get('legacy_index', i), 'content': 'rd_' + e['key'].replace(':', '_')}
            for i, e in enumerate(main + variants)]


def convert(entry, force=False):
    if 'public_input' in entry:
        if not entry['public_input']:
            raise ValueError(f"Reserved catalog slot {entry['key']}")
        from fetch_rd_courses import MANIFEST, check_course, load_manifest
        row = next(r for r in load_manifest(MANIFEST) if r['key'] == entry['key'])
        source = ROOT / entry['archive']
        check_course(source, row)
        entry = dict(entry, archive=str(source), archive_sha256=hashlib.sha256(source.read_bytes()).hexdigest())
    if 'stock_course' in entry:
        from reuse_wii_courses import reuse_course
        return reuse_course(entry, force)
    key = entry['content']
    folder = ROOT / 'assets/courses' / key
    source = Path(entry['archive'])
    if not source.is_absolute():
        source = (ROOT if source.parts[:2] == ('data', 'course-inputs')
                  else ROOT / 'data/retro-deluxe/6.13.4/RetroDeluxe6') / source
    work = ROOT / 'build/rd-courses' / key
    work.mkdir(parents=True, exist_ok=True)
    receipt = work / 'receipt.json'
    target = OUT / 'Race/Course' / (key + '.szs')
    exporter_sha256 = hashlib.sha256((ROOT / 'build/export_brres.mjs').read_bytes()).hexdigest()
    native_cooker_sha256 = hashlib.sha256((ROOT / 'tools/cook_native_course.py').read_bytes()).hexdigest()
    geometry_cooker_sha256, previous_mii_cooker_sha256 = geometry_signatures()
    # Fresh checkouts need their fixed source archive unpacked before its
    # per-resource BRRES pins can be checked.
    if not (folder / 'course.kmp').is_file():
        unpack(source, folder)
    selected_mii_signature = mii_signature(key)
    texture_override_signature = course_texture_override_signature(key)
    if receipt.is_file() and not force:
        previous = json.loads(receipt.read_text())
        if (previous.get('success') and previous.get('archive_sha256') == entry.get('archive_sha256')
                and previous.get('exporter_sha256') == exporter_sha256
                and previous.get('texture_override_signature', '') == texture_override_signature
                and (previous.get('geometry_cooker_sha256') == geometry_cooker_sha256
                     or (previous_mii_cooker_sha256 is not None and
                         previous.get('geometry_cooker_sha256') == previous_mii_cooker_sha256))):
            if previous.get('mii_signature', '') != selected_mii_signature:
                visual = OUT / 'models' / (key + '_visuals.list')
                def listing(rows):
                    return ''.join('\t'.join(row[k] for k in ('resource','model','gmdl','bank')) + '\n' for row in rows)
                if [line.split() for line in visual.read_text().splitlines()] != [line.split() for line in listing(previous['objects']).splitlines()]:
                    raise ValueError('Existing visuals do not match the course receipt')
                previous = apply_mii_library(entry, previous, OUT, ROOT / 'build/rd-mii-work' / key)
                previous['geometry_cooker_sha256'] = geometry_cooker_sha256
                updated = listing(previous['objects'])
                for path, value in [(visual, updated),
                    (OUT / 'models' / f"course_{1000 + entry.get('asset_index', entry['runtime_index']):02d}_visuals.list", updated),
                    (receipt, json.dumps(previous, indent=2) + '\n')]:
                    path.parent.mkdir(parents=True, exist_ok=True)
                    with tempfile.NamedTemporaryFile(mode='w', dir=path.parent, delete=False) as pending:
                        pending.write(value)
                    os.replace(pending.name, path)
            if ensure_course_display(key, previous, OUT):
                receipt.write_text(json.dumps(previous, indent=2) + '\n')
            native_archive = previous.get('native_archive', {})
            if (not target.is_file() or native_archive.get('cooker_sha256') != native_cooker_sha256
                    or native_archive.get('presentation_signature') != presentation_signature(target)):
                previous['native_archive'] = cook_native_course(source, target)
                receipt.write_text(json.dumps(previous, indent=2) + '\n')
            return previous
    override = ROOT / 'project/course-overrides' / key / 'course.kmp'
    if override.is_file():
        shutil.copyfile(override, folder / 'course.kmp')
    for common in sorted((override.parent / 'Common').glob('*.bin')):
        destination = folder / 'Common' / common.name
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(common, destination)
    native = {'id': 1000 + entry.get('asset_index', entry['runtime_index']), 'key': key, 'name': entry['name'],
              'kind': 'arena' if entry['category'] == 'bt' else 'race', 'share_models': True}
    result = dict(entry, success=False, exporter_sha256=exporter_sha256,
                  geometry_cooker_sha256=geometry_cooker_sha256, mii_signature=selected_mii_signature,
                  texture_override_signature=texture_override_signature)
    try:
        for archive, suffix in [('course_model.brres', ''), ('vrcorn_model.brres', '_sky')]:
            brres = folder / archive
            output_list = OUT / 'models' / (key + suffix + '.list')
            output_list.parent.mkdir(parents=True, exist_ok=True)
            if not brres.is_file():
                if not suffix:
                    raise FileNotFoundError(brres)
                output_list.write_text('')
                continue
            export = work / ('sky' if suffix else 'course')
            env = {**os.environ, 'MKW_RETAIL_LIGHTING': '1', 'MKW_COURSE_MATERIALS': '1',
                   'MKW_SHARED_THIRD_COURSE': key,
                   'MKW_FREEZE_NONLINEAR_UV': '1',
                   'MKW_TEXTURE_SOURCES': os.pathsep.join(str(p) for p in sorted(folder.glob('*.brres'))
                                                       if p.name != 'map_model.brres')}
            with (work / ('sky.log' if suffix else 'course.log')).open('w') as log:
                subprocess.run(['node', str(ROOT / 'build/export_brres.mjs'), str(brres), str(export)],
                               env=env, stdout=log, stderr=subprocess.STDOUT, check=True)
            overrides = course_texture_overrides(key, export) if not suffix else {}
            parts = cook(export, OUT, key + suffix, 256, course_geometry=not suffix,
                         texture_overrides=overrides)
            output_list.write_text(''.join(p['name'] + '\n' for p in parts))
            result['sky' if suffix else 'mesh'] = parts
            result.setdefault('limitations', []).extend(json.loads((export / 'model.json').read_text())['limitations'])
        ensure_course_display(key, result, OUT)
        result['objects'] = cook_course(native, force, MII_LIBRARY)
        result['mii_resources'] = sorted(load_course_mii_textures(MII_LIBRARY, key)[0])
        result['skipped_object_resources'] = json.loads((ROOT/'build/object-exports'/key/'stamp.json').read_text()).get('skipped_resources', [])
        object_list = OUT / f"models/course_{native['id']:02d}_visuals.list"
        shutil.copy2(object_list, OUT / 'models' / (key + '_visuals.list'))
        target.parent.mkdir(parents=True, exist_ok=True)
        result['native_archive'] = cook_native_course(source, target)
        kmp = kmp_database(folder / 'course.kmp')
        result['laps'] = bytes.fromhex(kmp['STGI']['records'][0]['raw_hex'])[0]
        result['success'] = True
    except Exception as error:
        result['error'] = str(error)
    receipt.write_text(json.dumps(result, indent=2) + '\n')
    print(('PASS ' if result['success'] else 'FAIL ') + entry['key'] + ' ' + result.get('error', ''), flush=True)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--keys', nargs='+', required=True, help='Content keys, or all')
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--force', action='store_true')
    args = parser.parse_args()
    selected = [e for e in entries() if e.get('public_input', True) and ('all' in args.keys or e['key'] in args.keys)]
    if not selected or ('all' not in args.keys and len(selected) != len(set(args.keys))):
        parser.error('Unknown or empty content selection')
    (ROOT / 'build/rd-full').mkdir(parents=True, exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        results = list(pool.map(lambda e: convert(e, args.force), selected))
    (ROOT / 'build/rd-full/conversion.json').write_text(json.dumps(results, indent=2) + '\n')
    print('Converted', sum(r['success'] for r in results), '/', len(results), flush=True)
    return 0 if all(r['success'] for r in results) else 1


if __name__ == '__main__':
    raise SystemExit(main())
