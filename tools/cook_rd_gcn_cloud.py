"""Keep accepted GCN Rainbow surfaces while replacing its one cloud material.

Input is the pinned delivered GMDL and the newly cooked original-GCN cloud.
No geometry or unrelated surface is regenerated in the published candidate.
"""
from pathlib import Path
import argparse
import hashlib
import struct

BASELINE = '94d5242076b219876b064bb3fcc1fcb8603f02a893716a04ea99e550d3334d15'
CLOUD = 10


def sections(b):
    magic, version, nv, ni, ns, nt = struct.unpack_from('<4s5I', b)
    assert (magic, version, nv, ni, ns) == (b'GMDL', 5, 11476, 37008, 18)
    sub = [b[24+i*92:24+(i+1)*92] for i in range(ns)]
    at = 24+ns*92
    textures = b[at:at+nt*64]
    at += nt*64
    vertices = b[at:at+nv*44]
    at += nv*44
    indices = b[at:at+ni*2]
    at += ni*2
    chunks = {}
    while at < len(b):
        tag, n = struct.unpack_from('<4sI', b, at)
        at += 8
        rows = {}
        for i in range(n):
            start = at
            if tag == b'WIN2':
                w, h, f = struct.unpack_from('<3I', b, at)
                levels = struct.unpack_from('<I', b, at+72)[0]
                at += 76+sum(max(1, w >> j)*max(1, h >> j)*3 for j in range(levels))
                if f & 0x80000000:
                    at += (f & 0x3fffffff)*24
            elif tag == b'UVM1':
                i, frames, _ = struct.unpack_from('<3I', b, at)
                at += 12+frames*48
            elif tag == b'SMP1':
                at += 24
            elif tag == b'TEV1':
                frames = struct.unpack_from('<I', b, at)[0]
                at += 12+frames*20
            else:
                raise ValueError('Unexpected baseline chunk '+repr(tag))
            assert i not in rows
            rows[i] = b[start:at]
        assert tag not in chunks
        chunks[tag] = rows
    assert at == len(b)
    return (nv, ni, ns, nt), sub, textures, vertices, indices, chunks


def merge(baseline, candidate):
    assert hashlib.sha256(baseline).hexdigest() == BASELINE
    a, b = sections(baseline), sections(candidate)
    assert a[4] == b[4]
    assert a[2] == b[2][:23*64] and b[0][3] == 25
    # Independently verify XYZ/normals; only cloud UV/colour data can change.
    for i in range(a[0][0]):
        assert a[3][i*44:i*44+24] == b[3][i*44:i*44+24]
    cloud_start, cloud_count = struct.unpack_from('<II', b[1][CLOUD])
    cloud_ids = set(struct.unpack_from('<'+str(cloud_count)+'H', b[4], cloud_start*2))
    for i, row in enumerate(a[1]):
        if i == CLOUD:
            continue
        first, count = struct.unpack_from('<II', row)
        assert not cloud_ids.intersection(struct.unpack_from('<'+str(count)+'H', a[4], first*2))
    vertices = bytearray(a[3])
    for i in cloud_ids:
        vertices[i*44:(i+1)*44] = b[3][i*44:(i+1)*44]
    sub = list(a[1])
    sub[CLOUD] = b[1][CLOUD]
    chunks = dict(a[5])
    assert b'WIN2' not in chunks and len(b[5][b'WIN2']) == 1
    chunks[b'WIN2'] = b[5][b'WIN2']
    for tag in (b'UVM1', b'SMP1', b'TEV1'):
        rows = dict(chunks[tag])
        rows[CLOUD] = b[5][tag][CLOUD]
        chunks[tag] = rows
    out = bytearray(struct.pack('<4s5I', b'GMDL', 5, *b[0]))
    out.extend(b''.join(sub)+b[2]+vertices+a[4])
    # WIN2 must precede the generic extension chain for Model::load.
    for tag in (b'WIN2', b'UVM1', b'SMP1', b'TEV1'):
        rows = chunks[tag]
        out.extend(struct.pack('<4sI', tag, len(rows)))
        out.extend(b''.join(rows[k] for k in sorted(rows)))
    return bytes(out)


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('baseline', type=Path)
    p.add_argument('candidate', type=Path)
    p.add_argument('output', type=Path)
    args = p.parse_args()
    result = merge(args.baseline.read_bytes(), args.candidate.read_bytes())
    args.output.write_bytes(result)
    print('PASS retained 17 accepted surfaces; original GCN cloud only:',
          len(result), hashlib.sha256(result).hexdigest())
