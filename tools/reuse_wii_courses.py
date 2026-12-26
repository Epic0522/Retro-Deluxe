"""Reuse accepted Wii course payloads inside the independent RD catalog."""
from functools import lru_cache
import hashlib
import json
from pathlib import Path
import struct
import tempfile

from course_catalog import ROOT
from cook_native_course import cook_native_course
from import_courses import kmp_database
from model_sources import visual_entry
from unpack_szs import unpack

OUT = ROOT / 'sd-card/3ds/rd-3ds'
REUSE_CODE = Path(__file__).read_bytes()


def digest(data):
    return hashlib.sha256(data).hexdigest()


def apply_wii_sources(entries):
    manifest = json.loads((ROOT / 'project/wii-stock-assets.json').read_text())
    stock = {course['name']: course for course in manifest['courses']}
    selected = []
    for entry in entries:
        course = stock.get(entry['name'])
        if course is None:
            continue
        source = OUT / course['archive']
        if digest(source.read_bytes()) != course['archive_sha256']:
            raise ValueError('Wii original archive changed: ' + str(source))
        entry.setdefault('deluxe_archive', entry['archive'])
        entry.setdefault('deluxe_archive_sha256', entry['archive_sha256'])
        entry.update(archive=str(source), archive_sha256=course['archive_sha256'],
                     stock_course=course['id'], asset_key=course['key'],
                     native_slot=course['id'], music_slot=course['id'],
                     resource_source='Wii original')
        selected.append(course['id'])
    if sorted(selected) != list(range(32)):
        raise ValueError('Expected each of the 32 Wii original races exactly once')


@lru_cache(maxsize=1)
def stock_index():
    manifest = json.loads((ROOT / 'project/wii-stock-assets.json').read_text())
    path = ROOT / manifest['race_pack']
    if digest(path.read_bytes()) != manifest['race_pack_sha256']:
        raise ValueError('Accepted Wii asset pack changed')
    with path.open('rb') as stream:
        magic, count, length = struct.unpack('<4sII', stream.read(12))
        if magic != b'MPK1':
            raise ValueError('Invalid Wii asset pack')
        table = [struct.unpack('<3I', stream.read(12)) for _ in range(count)]
        strings = stream.read(length)
    names = [strings[offset:strings.index(0, offset)].decode() for offset, _, _ in table]
    if names != sorted(names) or len(set(names)) != count:
        raise ValueError('Unsorted or duplicate Wii asset index')
    return path, {name: (offset, size) for name, (_, offset, size) in zip(names, table)}


def stock_payload(name):
    path, index = stock_index()
    offset, size = index[name]
    with path.open('rb') as stream:
        stream.seek(offset)
        data = stream.read(size)
    if len(data) != size:
        raise ValueError('Truncated Wii asset ' + name)
    return data


def write_checked(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.is_file() and path.read_bytes() == data:
        return
    with tempfile.NamedTemporaryFile(dir=path.parent, prefix=path.name + '.', delete=False) as stream:
        temporary = Path(stream.name)
        stream.write(data)
    temporary.replace(path)


def reuse_course(entry, force=False):
    manifest = json.loads((ROOT / 'project/wii-stock-assets.json').read_text())
    course = next(row for row in manifest['courses'] if row['id'] == entry['stock_course'])
    content = entry['content']
    source = Path(entry['archive'])
    if digest(source.read_bytes()) != course['archive_sha256']:
        raise ValueError('Wii original input mismatch ' + content)
    receipt = ROOT / 'build/rd-courses' / content / 'receipt.json'
    signature = digest((ROOT / 'project/wii-stock-assets.json').read_bytes()
                       + REUSE_CODE
                       + b'Wii-original-no-RD-material-overrides-v1'
                       + (ROOT / 'tools/cook_native_course.py').read_bytes())
    if receipt.is_file() and not force:
        previous = json.loads(receipt.read_text())
        required = [OUT / 'Race/Course' / (content + '.szs'),
                    ROOT / 'build/rd-maps' / (content + '.json'),
                    ROOT / 'build/rd-effects' / content / (content + '-effects.bin')]
        required += [OUT / 'models' / (content + suffix + '.list')
                     for suffix in ['', '_sky', '_visuals']]
        current_map=ROOT/'build/rd-maps'/(content+'.json')
        map_info=json.loads(current_map.read_text()) if current_map.is_file() else {}
        required += [ROOT/'build/rd-maps'/map_info[field] for field in ('texture','overview') if field in map_info]
        required.append(ROOT / 'build/rd-effects' / content / 'course-effects.json')
        required += [OUT / name for name in previous.get('reused_wii_payloads', {})
                     if not name.startswith(('textures/race-effects-', 'textures/race_map_'))]
        if (previous.get('success') and previous.get('reuse_signature') == signature
                and previous.get('archive_sha256') == course['archive_sha256']
                and all(path.is_file() for path in required)):
            write_checked(receipt, (json.dumps(previous, indent=2) + '\n').encode())
            return previous
    folder = ROOT / 'assets/courses' / course['key']
    unpack(source, folder)
    evidence = {}
    used_overrides = {}

    def reuse(name):
        # Preserve the accepted original Wii source assets, never RD recipes.
        data = stock_payload(name)
        write_checked(OUT / name, data)
        evidence[name] = digest(data)
        return data

    models = set()

    def model(name):
        if name in models:
            return
        models.add(name)
        data = reuse('models/' + name + '.gmdl')
        magic, version, _, _, count, textures = struct.unpack_from('<4s5I', data)
        if magic != b'GMDL' or version not in (3, 4, 5):
            raise ValueError('Invalid accepted Wii model ' + name)
        start = 24 + count * {3: 44, 4: 56, 5: 92}[version]
        for index in range(textures):
            texture = data[start + 64 * index:start + 64 * (index + 1)].split(b'\0')[0].decode()
            reuse('textures/' + texture + '.t3x')

    parts = {}
    for suffix, kind in [('', 'mesh'), ('_sky', 'sky')]:
        original = course['sky' if suffix else 'models']
        listing = (OUT / original).read_bytes() if original else b''
        names = listing.decode().split()
        write_checked(OUT / 'models' / (content + suffix + '.list'), listing)
        for name in names:
            model(name)
        parts[kind] = [dict(name=name) for name in names]
    objects = []
    original = OUT / 'models' / (course['prefix'] + '_visuals.list')
    for line in original.read_text().splitlines():
        if not line.strip():
            continue
        resource, name, mesh, bank = visual_entry(line)
        model(mesh)
        if bank != '-':
            reuse('models/' + bank + '.dobj')
        objects.append(dict(resource=resource, model=name, gmdl=mesh, bank=bank))
    text = ''.join('\t'.join(row[key] for key in ['resource', 'model', 'gmdl', 'bank']) + '\n' for row in objects)
    write_checked(OUT / 'models' / (content + '_visuals.list'), text.encode())

    effects = ROOT / 'build/rd-effects' / content
    bank = stock_payload(f"textures/race-effects-{course['id']:02d}.bin")
    magic, _, emitters, textures, size = struct.unpack_from('<4s4I', bank)
    if magic != b'REFX':
        raise ValueError('Invalid accepted Wii effects')
    for index in range(textures):
        name = bank[20 + 40 * index:52 + 40 * index].split(b'\0')[0].decode()
        data = reuse('textures/' + name + '.t3x')
        write_checked(effects / (name + '.t3x'), data)
    names = {bank[20 + textures * 40 + 64 * index:52 + textures * 40 + 64 * index].split(b'\0')[0].decode()
             for index in range(emitters)}
    if not set(course['effect_roots']) <= names:
        raise ValueError('Missing accepted Wii effect root')
    bank_name = content + '-effects.bin'
    write_checked(effects / bank_name, bank)
    profile = dict(id=1000 + entry.get('asset_index', entry['runtime_index']), course=content, mode='shared',
                   bank=bank_name, roots=course['effect_roots'], emitters=emitters,
                   textures=textures, payload_bytes=size)
    write_checked(effects / 'course-effects.json', (json.dumps([profile], indent=2) + '\n').encode())
    evidence[f"textures/race-effects-{course['id']:02d}.bin"] = digest(bank)

    maps = ROOT / 'build/rd-maps'
    map_path=maps/(content+'.json')
    existing_map=json.loads(map_path.read_text()) if map_path.is_file() else {}
    snapshot=existing_map.get('staticObjectSnapshot',{})
    preserve_snapshot=(snapshot.get('assetKey')==course['key'] and
                       snapshot.get('sourceArchiveSha256')==entry['archive_sha256'])
    if preserve_snapshot:
        pins=snapshot.get('textureSha256',{})
        for field in ('texture','overview'):
            name=existing_map[field]
            if name not in pins or digest((maps/name).read_bytes())!=pins[name]:
                raise ValueError('Static object map changed: '+content)
    metadata = dict(course['map'])
    metadata.update(index=entry.get('asset_index', entry['runtime_index']), name=entry['name'],
                    archive='Race/Course/' + content + '.szs',
                    stock_source=course['archive'], stock_asset_pack_sha256=manifest['race_pack_sha256'])
    if preserve_snapshot:
        metadata=existing_map
    else:
        for field, suffix in [('texture', ''), ('overview', '_overview')]:
            name = f"textures/wii_stock_map_{course['id']:02d}{suffix}.t3x"
            data = stock_payload(course['map'][field])
            write_checked(maps / name, data)
            metadata[field] = name
            evidence[course['map'][field]] = digest(data)
    write_checked(maps / (content + '.json'), (json.dumps(metadata, indent=2) + '\n').encode())

    native = cook_native_course(source, OUT / 'Race/Course' / (content + '.szs'))
    kmp = kmp_database(folder / 'course.kmp')
    result = dict(entry, **parts, objects=objects, success=True,
                  laps=bytes.fromhex(kmp['STGI']['records'][0]['raw_hex'])[0],
                  native_archive=native, reused_wii_payloads=evidence, reuse_signature=signature,
                  stock_asset_pack_sha256=manifest['race_pack_sha256'],
                  material_batch_overrides=used_overrides,
                  limitations=['Accepted Wii converted assets reused; registered material-batch overrides applied'
                               if used_overrides else 'Accepted Wii converted assets reused byte-for-byte'])
    if used_overrides and not any('material-batch overrides applied' in x for x in result['limitations']):
        result['limitations'].append('Registered material-batch overrides applied; source material approximations remain')
    write_checked(receipt,
                  (json.dumps(result, indent=2) + '\n').encode())
    return result
