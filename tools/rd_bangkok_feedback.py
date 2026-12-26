"""Source-pinned Bangkok river ripples and stock-red Piranha head repair."""
import io
import hashlib
import json
from pathlib import Path
import struct

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
CONTENT = 'rd_dx_170_1'
POLICY = ROOT / 'project/bangkok-feedback-20261109/source-pins.json'


def source_policy():
    policy = json.loads(POLICY.read_text())
    for relative, expected in policy['files'].items():
        if hashlib.sha256((ROOT / relative).read_bytes()).hexdigest() != expected:
            raise ValueError('Bangkok feedback source changed: ' + relative)
    return policy


def water_vertices(data):
    policy = source_policy()
    shape = next(shape for model in data['models'] for shape in model['shapes']
                 if shape['name'] == policy['waterShape'] and shape['material'] == policy['material'])
    vertices = np.asarray(shape['vertices']).reshape(-1, 3, 14)
    height = vertices[:, :, 1].mean(axis=1)
    selected = (np.ptp(vertices[:, :, 1], axis=1) < .1)
    selected &= np.logical_or.reduce([abs(height - level) < .1 for level in policy['waterHeights']])
    selected &= vertices[:, :, 4].min(axis=1) > .9
    water = vertices[selected]
    if len(water) != policy['waterTriangles']:
        raise ValueError('Bangkok authored river faces changed')
    return water.reshape(-1, 14).tolist()


def repair_pakkun_texture(image, prefix, texture_name):
    if prefix != 'obj1460_pakkun_f__pakkun_f' or texture_name != 'pakkun_all':
        return image
    from gclib.texture_utils import decode_image
    from gclib.gx_enums import ImageFormat, PaletteFormat
    policy = source_policy()
    raw = (ROOT / policy['originalRedTexture']).read_bytes()
    original = decode_image(io.BytesIO(raw), io.BytesIO(), ImageFormat(5), PaletteFormat(0), 0, 32, 128).convert('RGBA')
    before = np.array(image)
    reference = np.array(original)
    if before.shape != reference.shape:
        raise ValueError('Bangkok Piranha texture dimensions changed')
    # Only the black head background takes the stock source red. The white
    # spots, green stem, mouth and every alpha value retain this variant.
    red = (reference[:, :, 0] > 120) & (reference[:, :, 1] < 60) & (reference[:, :, 2] < 100)
    red[48:] = False
    black = (before[:, :, :3].max(axis=2) == 0) & (before[:, :, 3] == 255)
    selected = red & black
    if int(selected.sum()) < 400:
        raise ValueError('Bangkok missing-red head mask changed')
    repaired = before.copy()
    repaired[selected, :3] = reference[selected, :3]
    return Image.fromarray(repaired)


def metadata(output):
    from cook_water_surfaces import kmp
    data = json.loads((ROOT / 'build/rd-courses' / CONTENT / 'course/model.json').read_text())
    vertices = water_vertices(data)
    triangles = [vertices[i:i + 3] for i in range(0, len(vertices), 3)]
    _, segments = kmp(ROOT / 'assets/courses' / CONTENT / 'course.kmp')
    raw = struct.pack('<4sII', b'WTR1', len(triangles), len(segments))
    raw += b''.join(struct.pack('<9f', *(v for point in triangle for v in point[:3])) for triangle in triangles)
    raw += b''.join(struct.pack('<6f', *a, *b) for a, b in segments)
    path = Path(output) / 'models' / (CONTENT + '_water.bin')
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(raw)
    return dict(content=CONTENT, path=str(path), triangles=len(triangles), segments=len(segments),
                sha256=hashlib.sha256(raw).hexdigest(), sourceHeights=source_policy()['waterHeights'])
