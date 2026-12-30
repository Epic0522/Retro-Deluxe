"""Resolve the world light for each locally mapped course, independent of its slot."""
import hashlib
import json
import math
from pathlib import Path

from configure_rd_shadow_lights import write_sources

SUN_IDS = {0x6f: 'sun.brres', 0x178: 'SpaceSun.brres'}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest() if path.is_file() else None


def center_of(kmp):
    for section in ('ENPT', 'ITPT', 'KTPT'):
        points = [r['position'] for r in kmp.get(section, {}).get('records', [])]
        if points:
            if any(not math.isfinite(v) for p in points for v in p):
                raise ValueError('Non-finite course coordinates')
            return [(max(a) + min(a)) / 2 for a in zip(*points)]
    return [0., 0., 0.]


def consistent(points, center):
    # Same angular tolerance as the original celestial source audit.
    directions = []
    for p, index in points:
        delta = [x-y for x, y in zip(p, center)]
        if not all(map(math.isfinite, delta)) or delta[1] <= 100:
            continue
        unit = [x / math.hypot(*delta) for x in delta]
        if directions and sum(a*b for a, b in zip(unit, directions[0][0])) <= .97:
            return None
        directions.append((unit, p, index))
    return directions[0][1:] if directions else None


def sky_disks(path):
    if not path.is_file():
        return
    sky = json.loads(path.read_text())
    # A named, localized disk on the actual sky mesh, never the entire skydome.
    for model in sky['models']:
        for shape in model['shapes']:
            index = shape.get('texture')
            if not isinstance(index, int) or not 0 <= index < len(sky['textures']):
                continue
            texture = sky['textures'][index]['name'].lower()
            if texture not in ('sun', 'sun7', 'sundisk', 'sun_disk', 'cdn_sunbig', 'sun_disc'):
                continue
            vertices = shape['vertices']
            if not vertices or len(vertices) % 14:
                continue
            xyz = [vertices[i::14] for i in range(3)]
            yield [(min(axis)+max(axis))/2 for axis in xyz], -1


def resolve(content, kmp, hashes, audit, sky=()):
    center = center_of(kmp)
    reviewed_suns = set()
    disks = []
    for row in audit:
        if row['kind'] == 'native':
            continue
        pins = {Path(p['path']).name: p['sha256'] for p in row['sources']}
        if hashes['course.kmp'] == row['kmpSha256'] and all(hashes.get(k)==v for k,v in pins.items()):
            return dict(content=content, kind=row['kind'], objectIndex=row['objectIndex'],
                        position=row['position'], center=row['center'], origin='reviewed')
        if row['kind'] != 'celestial':
            continue
        if row['objectIndex'] < 0:
            if pins.get('vrcorn_model.brres') and pins['vrcorn_model.brres']==hashes.get('vrcorn_model.brres'):
                disks.append((row['position'], -1))
        else:
            reviewed_suns.update(v for k,v in pins.items() if k in SUN_IDS.values())

    choice = consistent(disks or sky, center)
    origin = 'sky'
    if not choice:
        objects = []
        for obj in kmp.get('GOBJ', {}).get('records', []):
            resource = SUN_IDS.get(obj['id'])
            if not resource or not obj['presence'] & 1 or not hashes.get(resource):
                continue
            if any(value == 0 for value in obj.get('scale', ())):
                continue
            objects.append((obj['position'], obj['index'], hashes[resource] in reviewed_suns))
        known = [(p,i) for p,i,checked in objects if checked]
        choice = consistent(known or [(p,i) for p,i,_ in objects], center)
        origin = 'object'
    if choice:
        position, index = choice
    else:
        # Random-looking but repeatable across slots, builds and archive repacks.
        seed = hashlib.sha256('|'.join(hashes.get(k) or '' for k in
            ('course.kmp','course_model.brres','vrcorn_model.brres')).encode()).digest()
        azimuth = math.tau * int.from_bytes(seed[:4], 'big') / 2**32
        elevation = math.radians(35 + 30 * seed[4] / 255)
        radius = 100000 * math.cos(elevation)
        position = [center[0] + radius*math.cos(azimuth), center[1] + 100000*math.sin(elevation),
                    center[2] + radius*math.sin(azimuth)]
        index, origin = -1, 'random'
    return dict(content=content, center=center, kind='celestial', position=position,
                objectIndex=index, origin=origin)


def generate(root, rows, result):
    from import_courses import kmp_database
    audit = json.loads((root/'project/rd-shadow-lights.json').read_text())['entries']
    lights = []
    for row in rows:
        content = row['slot_content']
        folder = root/'assets/courses'/content
        sources = {name: digest(folder/name) for name in
                   ('course.kmp','course_model.brres','vrcorn_model.brres',*SUN_IDS.values())}
        light = resolve(content, kmp_database(folder/'course.kmp'), sources, audit,
                        sky_disks(root/'build/rd-courses'/content/'sky/model.json'))
        print(f"{row['key']} solar source: {light['origin']}", flush=True)
        lights.append(dict(light, key=row['key']))
    write_sources(lights, root/'include/mkw/course_shadow_lights.hpp')
    (result/'sun.json').write_text(json.dumps(lights, indent=2, allow_nan=False)+'\n')
