"""Boat-local Daisy water surfaces pinned to the shipped collision and models."""
import copy
import hashlib
import json
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1]
PINS = {
    'rd_dx_62_1': {
        'course.kmp': '40e880a6a1328b293be2d01f481dabcf39286683d9f9a5399810c9be07c7dde7',
        'course.kcl': '02e0d73e302859c7beda47b4697528b13358c97d3e2d70fded44f7a7467df3cd',
    },
    'rd_dx_62_2': {
        'course.kmp': '2727abe2ae3a1f7d3d6e1424c02cf95c3fffd76b8141a3dc8b5005512b56a328',
        'course.kcl': 'db22aeca136c106980a5a58f1d8001ed4bbc51ac6626ad62ee6df290b1436d26',
    },
}
FOOTPRINT_SHA256 = 'fddeb1dd6e23aca37d525bde703ef7170ed00a643b172fcdd6e2a95a716a2a40'


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def surfaces(content):
    if content not in PINS:
        return []
    source = ROOT / 'assets/courses' / content
    for name, digest in PINS[content].items():
        if sha(source / name) != digest:
            raise ValueError('Daisy water source changed: ' + content + '/' + name)
    path = ROOT / 'project/rd-daisy-water.json'
    if sha(path) != FOOTPRINT_SHA256:
        raise ValueError('Daisy source water footprints changed')
    record = json.loads(path.read_text())['courses'][content]
    if record['sourcePins'] != PINS[content]:
        raise ValueError('Daisy footprint source mismatch')
    return [(region['name'], region['height'], region['triangles']) for region in record['regions']]


def add_surfaces(data, prefix):
    if prefix not in PINS:
        return
    if any(shape['name'].startswith('rd_daisy_') for model in data['models'] for shape in model['shapes']):
        raise ValueError('Daisy water already added')
    original = ROOT / 'build/rd-courses/rd_dx_62_1/course'
    if (sha(original / 'model.json') != '2c5752152bf6a3507be5aa67aaa6eec9be0b3793bd240b71bd55777c84e5a203'
            or sha(original / 'tex_0.bin') != 'a453960b2ae19f9a241b0356dd4e90d37ab765fa5ec9049ed7f645a96c0e5b25'):
        raise ValueError('Daisy source blue water pattern changed')
    baseline = json.loads((original / 'model.json').read_text())
    base = baseline['models'][0]['shapes'][0]
    if base['material'] != 'Edited_Version_Main-water_m':
        raise ValueError('Daisy source water texture binding changed')
    texture = copy.deepcopy(baseline['textures'][0])
    texture['file'] = str(original / texture['file'])
    texture['runtimeName'] = prefix + '_pool_water'
    index = len(data['textures'])
    data['textures'].append(texture)
    for name, height, triangles in surfaces(prefix):
        if not triangles:
            raise ValueError('Daisy water region missing: ' + name)
        material = copy.deepcopy(base['sourceMaterial'])
        material['name'] = 'rd_daisy_' + name
        material['translucent'] = True
        gx = material['gxMaterial']
        gx['name'] = material['name']
        gx['cullMode'] = 0
        gx['alphaTest'] = dict(compareA=7, referenceA=0, op=0, compareB=7, referenceB=0)
        gx['ropInfo'].update(blendMode=1, blendSrcFactor=4, blendDstFactor=5, depthWrite=False)
        # Source blue pattern with112/255 opacity. Lift one unit off coplanar faces.
        vertices = [
            [p[0], p[1] + 1., p[2], 0, 1, 0, p[0] / 4096., -p[2] / 4096., 0, 0, 255, 255, 255, 112]
            for triangle in triangles for p in triangle
        ]
        shape = dict(
            name='rd_daisy_' + name, material=material['name'], sourceMaterial=material,
            primaryMap=0, secondaryMap=-1, texture=index, secondary=-1, constant=0xffffffff,
            lightingMode=0, uvVelocity=[0, 0, 0, 0], animationFrames=0, uvLoop=False,
            flags=8 | 4 | 2 | (1 << 8) | (1 << 10), vertices=vertices, tevStages=1,
            reflection=None, retail=dict(word=3, ambient=0, add=0),
        )
        data['models'][0]['shapes'].append(shape)
    data['limitations'].append(
        'Added Daisy local pool/aquarium visual water at source collision/pocha levels;'
        'Original blue water texture and112/255 opacity;physics unchanged'
    )


def metadata(content, output):
    from cook_water_surfaces import kmp
    regions = surfaces(content)
    triangles = [triangle for _, _, region in regions for triangle in region]
    _, segments = kmp(ROOT / 'assets/courses' / content / 'course.kmp')
    raw = struct.pack('<4sII', b'WTR1', len(triangles), len(segments))
    raw += b''.join(struct.pack('<9f', *(value for point in triangle for value in point)) for triangle in triangles)
    raw += b''.join(struct.pack('<6f', *a, *b) for a, b in segments)
    path = Path(output) / 'models' / (content + '_water.bin')
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(raw)
    return dict(
        content=content, triangles=len(triangles),
        regions=[dict(name=name, height=height, triangles=len(tris)) for name, height, tris in regions],
        segments=len(segments), sha256=sha(path), path=str(path),
    )
