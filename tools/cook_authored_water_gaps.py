#!/usr/bin/env python3
"""Append a pinned authored water face subset without changing existing WTR1 data."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct

from cook_water_surfaces import kmp

ROOT=Path(__file__).resolve().parents[1]
POLICY='project/rd-authored-water-gaps.json'


def cook(content, baseline, policy, root=ROOT):
    folder=root/'assets/courses'/content
    model=root/'build/rd-courses'/content/'course/model.json'
    for name, file in (('course.kcl',folder/'course.kcl'),('course.kmp',folder/'course.kmp'),('model.json',model)):
        if sha256(file.read_bytes()).hexdigest()!=policy['sourcePins'][name]:
            raise ValueError(f'{content}: changed source {name}')
    if sha256(baseline).hexdigest()!=policy['baselineSHA256']:
        raise ValueError(f'{content}: changed WTR1 baseline')

    if baseline:
        tag,n,segments=struct.unpack_from('<4sII',baseline)
        if tag!=b'WTR1' or len(baseline)!=12+36*n+24*segments:
            raise ValueError(f'{content}: invalid baseline')
        old_triangles=baseline[12:12+36*n]
        route=baseline[12+36*n:]
    else:
        _,pairs=kmp(folder/'course.kmp')
        segments=len(pairs)
        route=b''.join(struct.pack('<6f',*a,*b) for a,b in pairs)
        old_triangles=b''
        n=0

    def triangle_id(raw):
        values=struct.unpack('<9f',raw)
        return tuple(sorted(values[i:i+3] for i in (0,3,6)))

    seen={triangle_id(old_triangles[i:i+36]) for i in range(0,len(old_triangles),36)}
    source=json.loads(model.read_bytes())
    matches={(shape['name'],shape['material']):shape
             for mesh in source['models'] for shape in mesh['shapes']}
    appended=[]
    for entry in policy['shapes']:
        shape=matches[entry['shape'],entry['material']]
        vertices=shape['vertices']
        for i in entry['sourceTriangles']:
            index=3*i
            if index<0 or index+3>len(vertices):
                raise ValueError(f'{content}: invalid water triangle {i}')
            raw=struct.pack('<9f',*(c for p in vertices[index:index+3] for c in p[:3]))
            tid=triangle_id(raw)
            if tid not in seen:
                appended.append(raw)
                seen.add(tid)
    if len(appended)!=policy['additionalTriangles'] or n+len(appended)>12000 or segments>4096:
        raise ValueError(f'{content}: unexpected WTR1 triangle count')
    result=struct.pack('<4sII',b'WTR1',n+len(appended),segments)+old_triangles+b''.join(appended)+route
    if sha256(result).hexdigest()!=policy['newSHA256']:
        raise ValueError(f'{content}: revised WTR1 hash mismatch')
    return result


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('content')
    parser.add_argument('baseline',help='Existing raw WTR1 file, or - for an absent baseline')
    parser.add_argument('output',type=Path)
    parser.add_argument('--root',type=Path,default=ROOT)
    parser.add_argument('--policy',type=Path,default=ROOT/POLICY)
    args=parser.parse_args()
    records=json.loads(args.policy.read_text())
    baseline=b'' if args.baseline=='-' else Path(args.baseline).read_bytes()
    args.output.write_bytes(cook(args.content,baseline,records[args.content],args.root))
