#!/usr/bin/env python3
"""Convert explicitly identified course surfaces to the existing WTR1 format."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct

from cook_water_surfaces import kmp


def cook(key, policy, source, exported, output):
    for relative, expected in policy['sourceSHA256'].items():
        assert hashlib.sha256((source/relative).read_bytes()).hexdigest() == expected, (key, relative)
    _, segments = kmp(source/'course.kmp')
    model = json.loads(exported.read_text())
    shapes = [shape for mdl in model['models'] for shape in mdl['shapes']
              if (shape['material'],shape['name']) == (policy['material'],policy['shape'])]
    assert len(shapes)==1,key
    vertices = shapes[0]['vertices']
    lower = [(min(a[0],b[0])-4000,min(a[1],b[1])-1500,min(a[2],b[2])-4000) for a,b in segments]
    upper = [(max(a[0],b[0])+4000,max(a[1],b[1])+4100,max(a[2],b[2])+4000) for a,b in segments]
    triangles = []
    for i in range(0,len(vertices),3):
        a,b,c=[p[:3] for p in vertices[i:i+3]]
        ux,uy,uz=[b[j]-a[j] for j in range(3)]
        vx,vy,vz=[c[j]-a[j] for j in range(3)]
        n=(uy*vz-uz*vy,uz*vx-ux*vz,ux*vy-uy*vx)
        if abs(n[1])<=1 or abs(n[1])<.8*math.sqrt(sum(x*x for x in n)):
            continue
        lo=tuple(map(min,zip(a,b,c)))
        hi=tuple(map(max,zip(a,b,c)))
        if not any(all(lo[j]<=right[j] and left[j]<=hi[j] for j in range(3)) for left,right in zip(lower,upper)):
            continue
        triangles.append((a,b,c))
    assert 0<len(triangles)<=12000 and 0<len(segments)<=4096,key
    raw=struct.pack('<4sII',b'WTR1',len(triangles),len(segments))
    raw+=b''.join(struct.pack('<9f',*a,*b,*c) for a,b,c in triangles)
    raw+=b''.join(struct.pack('<6f',*a,*b) for a,b in segments)
    path=output/'models'/f'{key}_water.bin'
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_bytes(raw)
    return dict(content=key,path=str(path),member=f'models/{key}_water.bin',triangles=len(triangles),segments=len(segments),
                bytes=len(raw),sha256=hashlib.sha256(raw).hexdigest(),modelSHA256=hashlib.sha256(exported.read_bytes()).hexdigest(),
                contactMargin=policy['contact'])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('work',type=Path)
    args=parser.parse_args()
    policies=json.loads((args.work/'policies.json').read_text())
    rows={r['key']:r for r in json.loads((args.work/'audit.json').read_text())}
    result=[cook(key,policy,args.work/'source'/key,Path(rows[key]['modelRoot'])/'course/model.json',args.work/'assets')
            for key,policy in policies.items()]
    (args.work/'water-receipt.json').write_text(json.dumps(result,indent=2)+'\n')
    for row in result:
        print(row['content'],row['triangles'],row['segments'],row['contactMargin'])


if __name__=='__main__':
    main()
