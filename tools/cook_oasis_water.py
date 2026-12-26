#!/usr/bin/env python3
"""Cook only the pinned still and flowing Faraway Oasis water surfaces."""
import argparse
import hashlib
import json
import math
import struct
from pathlib import Path
from cook_water_surfaces import kmp

ROOT=Path(__file__).resolve().parents[1]
KEY='rd_dx_152_0'
PINS={
    'course_model.brres':'0f2824c7cd05767a121612d6235f34507415eff44e3a17618f30fb3e53fca05b',
    'course.kcl':'ef3bf517b2496c62804ee1b8acf6b19ffcd32f4ca26b85df917dd39d59a1cc33',
    'course.kmp':'2dab5289ee986487323e5beef468b582526e2564ea78525fe61cd27936ddbb76',
}


def cook(model, output):
    source=ROOT/'assets/courses'/KEY
    for name,digest in PINS.items():
        if hashlib.sha256((source/name).read_bytes()).hexdigest()!=digest:
            raise ValueError(f'Oasis water source changed: {name}')
    points,segments=kmp(source/'course.kmp')
    shapes={s['name']:s for m in json.loads(Path(model).read_text())['models'] for s in m['shapes']
            if (s['name'],s['material']) in (('waterMesh','water'),('takiMesh','taki'))}
    triangles={}
    for name,minimum in [('waterMesh',.8),('takiMesh',.6)]:
        vertices=shapes[name]['vertices']; tris=[]
        for i in range(0,len(vertices),3):
            a,b,c=vertices[i:i+3]
            if min(a[4],b[4],c[4])<minimum:continue
            u=[b[j]-a[j] for j in range(3)]; v=[c[j]-a[j] for j in range(3)]
            n=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]]
            if abs(n[1])<1:continue
            bottom=min(a[1],b[1],c[1]); top=max(a[1],b[1],c[1]); still=name=='waterMesh'
            # Match the previous static water exactly. The flow follows a
            # sloped road, so use its surface gradient to exclude waterfalls.
            if still and top-bottom>150:continue
            if not still and abs(n[1])<minimum*math.sqrt(sum(x*x for x in n)):continue
            left=min(a[0],b[0],c[0])-4000; right=max(a[0],b[0],c[0])+4000
            near=min(a[2],b[2],c[2])-4000; far=max(a[2],b[2],c[2])+4000
            if still and not any(left<=x<=right and near<=z<=far and bottom-4100<=y<=top+1500 for x,y,z in points):continue
            if not still and not any(max(p[0],q[0])>=left and min(p[0],q[0])<=right and
                    max(p[2],q[2])>=near and min(p[2],q[2])<=far and
                    max(p[1],q[1])>=bottom-2600 and min(p[1],q[1])<=top+1500 for p,q in segments):continue
            tris.append(struct.pack('<9f',*a[:3],*b[:3],*c[:3]))
        triangles[name]=tris
    assert len(triangles['waterMesh'])==305 and triangles['takiMesh']
    plane=b''.join(triangles['waterMesh']+triangles['takiMesh'])
    raw=struct.pack('<4sII',b'WTR1',len(plane)//36,len(segments))+plane
    raw+=b''.join(struct.pack('<6f',*a,*b) for a,b in segments)
    path=Path(output)/f'{KEY}_water.bin';path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(raw)
    return {'path':str(path),'sha256':hashlib.sha256(raw).hexdigest(),
            'surfaces':{key:len(value) for key,value in triangles.items()},'routeSegments':len(segments)}


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('model',type=Path);parser.add_argument('output',type=Path)
    args=parser.parse_args()
    print(json.dumps(cook(args.model,args.output),indent=2))
