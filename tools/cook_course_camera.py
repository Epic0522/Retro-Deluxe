#!/usr/bin/env python3
"""Author the missing DX GCN Sherbet Land opening camera in an isolated KMP override."""
import hashlib
import argparse
import json
import math
from pathlib import Path
import struct
import numpy as np

from cook_retro_deluxe import ROOT, entries, OUT
from cook_course_lighting import archive
from cook_native_course import cook_native_course
from import_courses import kmp_database


def sections(data):
    count,header=struct.unpack_from('>HH',data,8)
    offsets=[header+struct.unpack_from('>I',data,16+4*i)[0]for i in range(count)]
    return header,[(data[start:start+4],data[start:end])for start,end in zip(offsets,offsets[1:]+[len(data)])]


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--key',choices=['dx:64:0','dx:13:0','dx:50:0'],default='dx:64:0')
    args=parser.parse_args()
    entry=next(e for e in entries()if e['key']==args.key)
    original=archive(Path(entry['archive']))['course.kmp']
    destination=ROOT/'project/course-overrides'/entry['content'];destination.mkdir(parents=True,exist_ok=True)
    source=destination/'source.kmp';source.write_bytes(original)
    database=kmp_database(source);points=[r['position']for r in database['ENPT']['records']]
    header,rows=sections(original);parts=dict(rows);came=parts[b'CAME'];poti=parts[b'POTI']
    camera_count=struct.unpack_from('>H',came,4)[0];routes,total=struct.unpack_from('>HH',poti,4)
    new_cameras=bytearray();new_routes=bytearray();shots=[]
    for shot,fraction in enumerate([.12,.47,.79]):
        index=([2,56,118][shot] if args.key=='dx:13:0' else [6,36,64][shot] if args.key=='dx:50:0' else int(len(points)*fraction))
        a=points[index];b=points[(index+4)%len(points)]
        dx,dz=b[0]-a[0],b[2]-a[2];distance=math.hypot(dx,dz)
        forward=(dx/distance,dz/distance)if distance>1 else(1,0)
        side=(forward[1],-forward[0]);height=10000 if args.key=='dx:13:0'else 2300 if shot==0 else 1700
        start=(a[0]+side[0]*3000-forward[0]*1800,a[1]+height,a[2]+side[1]*3000-forward[1]*1800)
        end=(b[0]+side[0]*2100-forward[0]*1400,b[1]+height*.85,b[2]+side[1]*2100-forward[1]*1400)
        if args.key in ['dx:13:0','dx:50:0']:
            ahead=points[(index+3)%len(points)]
            start=(a[0],a[1]+1500,a[2])
            end=tuple(start[k]+(b[k]-a[k])*.15 for k in range(3))
            a=(ahead[0],ahead[1]+600,ahead[2]);b=a
        speed=max(1,round(math.dist(start,end)/240));view_speed=min(65535,round(math.dist(a,b)/240*100))
        new_routes.extend(struct.pack('>HBB',2,0,1))
        for position in [start,end]:new_routes.extend(struct.pack('>3fHH',*position,speed,0))
        next_camera=camera_count+shot+1 if shot<2 else 255
        fov=55
        new_cameras.extend(struct.pack('>4B3H2B3f3f2f3f3ff',5,next_camera,0,routes+shot,speed,0,view_speed,0,0,*start,0,0,0,fov,fov,*a,*b,240))
        shots.append(dict(route=routes+shot,start=start,end=end,viewStart=a,viewEnd=b,time=240,speed=speed))
    parts[b'CAME']=b'CAME'+struct.pack('>HH',camera_count+3,(camera_count<<8)|(struct.unpack_from('>H',came,6)[0]&255))+came[8:]+new_cameras
    parts[b'POTI']=b'POTI'+struct.pack('>HH',routes+3,total+6)+poti[8:]+new_routes
    output=bytearray(original[:header]);offset=0
    for i,(name,_)in enumerate(rows):
        struct.pack_into('>I',output,16+4*i,offset);output.extend(parts[name]);offset+=len(parts[name])
    struct.pack_into('>I',output,4,len(output));target=destination/'course.kmp';target.write_bytes(output)
    (ROOT/'assets/courses'/entry['content']/'course.kmp').write_bytes(output)
    native=cook_native_course(Path(entry['archive']),OUT/'Race/Course'/(entry['content']+'.szs'))
    reason='Original opening starts below the raised course geometry'if args.key in ['dx:13:0','dx:50:0']else'No authored opening sequence in supplied DX course'
    receipt=dict(key=entry['key'],reason=reason,source_sha256=hashlib.sha256(original).hexdigest(),shots=shots,opening=camera_count,totalTicks=720,native=native)
    (destination/'camera.json').write_text(json.dumps(receipt,indent=2)+'\n')
    print('Authored three opening cameras, 720 source ticks, shared by game and preview')


if __name__=='__main__':main()
