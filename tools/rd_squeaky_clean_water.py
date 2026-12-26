"""Restore Squeaky Clean Sprint's waveform tint and bounded water interaction."""
import hashlib
import json
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1]
CONTENT = 'rd_dx_147_0'
SOURCE = ROOT / 'assets/courses' / CONTENT
KCL_SHA = 'f295eb040b4a092a6e4fd87967643c10b30d8a71ceca2dc87a36dfb21b005eff'
MODEL_SHA = 'a4878d1174f9f2ceb6f99e17545254fa5d69958cf4b352371521db56d40d2c15'


def colour(prefix, shape, flags, constant):
    if prefix != CONTENT or shape['material'] != 'yo_wave_tex':
        return flags, constant
    if shape['lightingMode'] != 0 or flags & (1 | (3 << 12)) or shape['sourceMaterial']['samplers'][0]['name'] != 'yo_wave_tex':
        raise ValueError('Squeaky Clean Sprint wave material changed')
    # The existing single-texture equation blends the lit ripple toward a
    # water colour where the authored texture stores black.
    return flags | (1 << 25), 0xff8c603f


def metadata(model_path, output):
    import numpy as np
    from cook_water_surfaces import kmp
    from race_map_bake import kcl_triangles

    kcl = SOURCE / 'course.kcl'
    model_bytes = model_path.read_bytes()
    kcl_bytes = kcl.read_bytes()
    if hashlib.sha256(model_bytes).hexdigest() != MODEL_SHA or hashlib.sha256(kcl_bytes).hexdigest() != KCL_SHA:
        raise ValueError('Squeaky Clean Sprint water source changed')
    model = json.loads(model_bytes)
    shape, = [s for m in model['models'] for s in m['shapes'] if s['material'] == 'yo_wave_tex']
    surface = np.asarray(shape['vertices'], dtype=np.float32).reshape((-1, 3, 14))[:, :, :3]
    if len(surface) != 20 or np.ptp(surface[:, :, 1], axis=1).max() > .02:
        raise ValueError('Unexpected authored pool geometry')
    a,b,c,types,normals = kcl_triangles(kcl)
    _,_,start,end = struct.unpack_from('>4I',kcl_bytes)
    attrs = np.frombuffer(kcl_bytes, dtype=np.dtype({'names':['flags'],'formats':['>u2'],'offsets':[14],'itemsize':16}),
                          offset=start+16, count=(end-start-16)//16)['flags']
    if len(attrs) != len(types) or np.any((attrs & 31) != types):
        raise ValueError('Collision attribute alignment changed')
    # Variant 4 belongs to a separate surface. Variant 0 is the authored
    # flowing road. Cull sideways prisms that do not form a wheel surface.
    flow = (types == 0x0b) & ((attrs >> 5 & 7) == 0) & (normals[:,1] > .4)
    flowing = np.stack((a[flow],b[flow],c[flow]), axis=1).astype(np.float32)
    # A thin water film sits slightly above the collision floor.
    flowing[:,:,1] += 12.
    if not len(flowing):
        raise ValueError('Missing Squeaky Clean Sprint flow collision')
    _, segments = kmp(SOURCE / 'course.kmp')
    combined = np.concatenate((surface,flowing))
    raw = struct.pack('<4sII',b'WTR1',len(combined),len(segments)) + combined.astype('<f4').tobytes()
    raw += b''.join(struct.pack('<6f',*p,*q) for p,q in segments)
    path = Path(output) / 'models' / f'{CONTENT}_water.bin'
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_bytes(raw)
    return {'surfaceTriangles':len(surface),'flowTriangles':len(flowing),'segments':len(segments),
            'metadataSha256':hashlib.sha256(raw).hexdigest()}
