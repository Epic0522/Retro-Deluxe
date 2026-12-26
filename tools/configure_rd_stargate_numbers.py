"""Hide GCN Rainbow Remake's six numbered starGate panels, keeping the ring.

Uses the same source CullAll policy already applied to DS Rainbow. Retains
the complete accepted model, texture table, bank indices and animations.
"""
from pathlib import Path
import argparse
import hashlib
import json
import struct

ROOT = Path(__file__).resolve().parents[1]
MODEL_SHA = '45d38b16bc0c04d7d96c9abb67f0d9c7e44c81308db30ac3afc2167a040816ca'
SOURCE_SHA = 'a56f260acedc3485efabb9679ab80dae4261c5e75eb899980e36b48b0204e91f'


def hide_numbers(data, exported):
    assert hashlib.sha256(data).hexdigest() == MODEL_SHA
    magic, version, nv, ni, ns, nt = struct.unpack_from('<4s5I', data)
    assert magic == b'GMDL' and version in (4, 5) and ns == 7
    stride = {4: 56, 5: 92}[version]
    shapes = [s for m in exported['models'] for s in m['shapes']]
    assert len(shapes) == ns
    result = bytearray(data)
    hidden = []
    for i, shape in enumerate(shapes):
        at = 24+i*stride
        first, count = struct.unpack_from('<II', data, at)
        assert count == len(shape['vertices'])
        if not shape['material'].startswith('ef_starG_num'):
            assert shape['material'] == 'ef_starG_rT' and count == 960
            continue
        assert count == 6
        lighting = struct.unpack_from('<I', data, at+44)[0]
        struct.pack_into('<I', result, at+44, lighting | (1 << 31))
        hidden.append(dict(index=i, material=shape['material'], first=first, indices=count))
    assert len(hidden) == 6
    allowed = {24+x['index']*stride+44+j for x in hidden for j in range(4)}
    assert all(i in allowed for i, (a, b) in enumerate(zip(data, result)) if a != b)
    return bytes(result), hidden


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('baseline', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('--source-export', type=Path,
                   default=ROOT/'build/object-exports/rd_dx_71_2/stargate/stargate/model.json')
    args = p.parse_args()
    source = ROOT/'assets/courses/rd_dx_71_2/starGate.brres'
    assert hashlib.sha256(source.read_bytes()).hexdigest() == SOURCE_SHA
    result, hidden = hide_numbers(args.baseline.read_bytes(), json.loads(args.source_export.read_text()))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(result)
    args.output.with_suffix('.json').write_text(json.dumps(dict(
        sourceSHA256=SOURCE_SHA, baselineSHA256=MODEL_SHA,
        sha256=hashlib.sha256(result).hexdigest(), hidden=hidden,
        ringIndicesPreserved=960, geometryTexturesBankAndAnimationsPreserved=True,
        policy='Source CullAll bit31 in lighting; same existing DS policy',
        targetRuntimeTested=False), indent=2)+'\n')
    print('PASS six number panels hidden;320-triangle ring, all geometry and bank indices retained')
