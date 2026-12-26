"""Source-pinned Plant Slide water faces, including the inverted Original.

The Original's water top has downward normals. Only its two identified
surface materials are allowed, with a fixed source-model identity. Keep
route and vertical-layer bounds, and omit undersides, edges and falls.
"""
import hashlib
import json
from pathlib import Path
import struct
from cook_water_surfaces import kmp
from cook_tunnel_water import tunnel_triangles

ROOT = Path(__file__).resolve().parents[1]
MODELS = {
    'rd_dx_112_0': '83acd0d09c57270f4f3bc335450127fa716e405a5a3d9df3f3c7d27b2f3d84b1',
    'rd_dx_112_1': '31ad75bced590ee3241062d48a7fff24aa377fb5e9f8a3d01023a6f4b88af5b2',
}


def cook(key, output):
    path = ROOT/'build/rd-courses'/key/'course/model.json'
    if hashlib.sha256(path.read_bytes()).hexdigest() != MODELS[key]:
        raise ValueError('Plant Slide source model changed')
    data = json.loads(path.read_text())
    course_path = ROOT/'assets/courses'/key/'course.kmp'
    points, segments = kmp(course_path)
    triangles, accepted = [], []
    for model in data['models']:
        for shape in model['shapes']:
            if shape['material'] not in ('mt_water_mat', 'mt_River_mat'):
                continue
            before = len(triangles)
            vertices = shape['vertices']
            for i in range(0, len(vertices), 3):
                tri = vertices[i:i+3]
                normals = [abs(v[4]) if key.endswith('_0') else v[4] for v in tri]
                if min(normals) < .8 or max(v[1] for v in tri)-min(v[1] for v in tri) > 150:
                    continue
                a, b, c = [v[:3] for v in tri]
                if abs((b[2]-c[2])*(a[0]-c[0])+(c[0]-b[0])*(a[2]-c[2])) < 1:
                    continue
                low = [min(v[j] for v in tri) for j in range(3)]
                high = [max(v[j] for v in tri) for j in range(3)]
                if not any(low[0]-4000 <= x <= high[0]+4000 and low[2]-4000 <= z <= high[2]+4000 and low[1]-4100 <= y <= high[1]+1500 for x, y, z in points):
                    continue
                triangles.append([*a, *b, *c])
            accepted.append(dict(material=shape['material'], triangles=len(triangles)-before))
    if not triangles:
        raise ValueError('Missing Plant Slide water faces')
    tunnel = tunnel_triangles(key, course_path)
    triangles.extend(tunnel)
    accepted.append(dict(material='WaterDive tunnel', triangles=len(tunnel)))
    payload = struct.pack('<4sII', b'WTR1', len(triangles), len(segments))
    payload += b''.join(struct.pack('<9f', *t) for t in triangles)
    payload += b''.join(struct.pack('<6f', *a, *b) for a, b in segments)
    target = Path(output)/'models'/f'{key}_water.bin'
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(payload)
    return dict(content=key, path=str(target), triangles=len(triangles), segments=len(segments), accepted=accepted,
                sha256=hashlib.sha256(payload).hexdigest(), sourceModelSHA256=MODELS[key])
