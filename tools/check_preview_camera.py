#!/usr/bin/env python3
"""Check the full intro near-plane volume against the sampled moving scenery.

Static course geometry and native KCL are checked by the C++ path planner.
This additional pass consumes the production presenters' per-tick matrices,
including skeletal/morph poses, before the film's frames are assembled.
"""
import argparse
import json
from pathlib import Path
import struct

import numpy as np
from cook_retro_deluxe import ROOT, OUT, entries
from preview_assets import AnimationBank, ObjectFrames, PreviewPart


def camera_spheres(camera):
    eye=camera[:3];forward=camera[3:6]-eye;forward/=max(np.linalg.norm(forward),1e-8)
    right=np.cross(forward,[0,1,0]);right/=max(np.linalg.norm(right),1e-8);up=np.cross(right,forward)
    tangent=np.tan(np.clip(camera[6],1,170)*np.pi/360)
    width=100*tangent*5/3;height=100*tangent*560/240*2/3
    center=eye+forward*100-up*(100*tangent*320/240)
    points=np.array([center+right*((column+.5)*width-width)+up*((row+.5)*height-height*1.5)for row in range(3)for column in range(2)])
    return points,.5*np.hypot(width,height)


def bounds_matrix(low,high,matrix):
    center=(low+high)*.5;extent=(high-low)*.5
    at=matrix[:,:3]@center+matrix[:,3];reach=np.abs(matrix[:,:3])@extent
    return at-reach,at+reach


def sphere_hits(point,radius,triangles):
    low=triangles.min(axis=1);high=triangles.max(axis=1)
    close=np.maximum(np.maximum(low-point,point-high),0)
    selected=triangles[(close*close).sum(axis=1)<radius*radius]
    if not len(selected):return False
    a,b,c=selected[:,0],selected[:,1],selected[:,2]
    ab=b-a;ac=c-a;ap=point-a;normal=np.cross(ab,ac)
    length=(normal*normal).sum(axis=1);plane=(ap*normal).sum(axis=1)
    projection=ap-normal*(plane/np.maximum(length,1e-20))[:,None]
    aa=(ab*ab).sum(axis=1);bb=(ab*ac).sum(axis=1);cc=(ac*ac).sum(axis=1)
    d=(projection*ab).sum(axis=1);e=(projection*ac).sum(axis=1);denominator=aa*cc-bb*bb
    u=(cc*d-bb*e)/np.maximum(denominator,1e-20);v=(aa*e-bb*d)/np.maximum(denominator,1e-20)
    inside=(u>=0)&(v>=0)&(u+v<=1)&(denominator>1e-12)
    distance=np.where(inside,plane*plane/np.maximum(length,1e-20),np.inf)
    for start,end in [(a,b),(b,c),(c,a)]:
        edge=end-start;offset=point-start
        t=np.clip((offset*edge).sum(axis=1)/np.maximum((edge*edge).sum(axis=1),1e-20),0,1)
        delta=offset-edge*t[:,None];distance=np.minimum(distance,(delta*delta).sum(axis=1))
    return bool(np.any(distance<(radius-.2)**2))


class Mesh:
    def __init__(self,name,bank):
        self.name=name;self.bank=AnimationBank(OUT/'models'/(bank+'.dobj'))if bank!='-'else None
        self.part=PreviewPart(OUT/'models'/(name+'.gmdl'),self.bank)
        self.low=self.part.position.min(axis=0);self.high=self.part.position.max(axis=0)
        visible=[s for s in self.part.submeshes if not s[3]&2 and not s[11]&(1<<31)]
        self.indices=np.concatenate([self.part.indices[s[0]:s[0]+s[1]]for s in visible])if visible else np.array([],int)
        self.corners=None
        if self.bank is not None and len(self.bank.vertices):
            low=[];high=[];ids=self.bank.vertices['matrix'];positions=self.bank.vertices['position']
            for slot in range(self.bank.matrices):
                vertices=positions[ids==slot]
                low.append(vertices.min(axis=0)if len(vertices)else [0,0,0]);high.append(vertices.max(axis=0)if len(vertices)else [0,0,0])
            self.slot_center=(np.array(low)+high)*.5;self.slot_extent=(np.array(high)-low)*.5

    def posed(self,palette,geometry):
        if len(geometry):return geometry[:,:3]
        if self.bank is None or not len(self.bank.vertices):return self.part.position
        ids=self.bank.vertices['matrix'];rows=palette[ids]
        return np.einsum('nij,nj->ni',rows[:,:,:3],self.bank.vertices['position'])+rows[:,:,3]

    def bounds(self,palette,geometry):
        if len(geometry):return geometry[:,:3].min(axis=0),geometry[:,:3].max(axis=0)
        if self.bank is None or not len(self.bank.vertices):return self.low,self.high
        center=np.einsum('nij,nj->ni',palette[:,:,:3],self.slot_center)+palette[:,:,3]
        extent=np.einsum('nij,nj->ni',np.abs(palette[:,:,:3]),self.slot_extent)
        return (center-extent).min(axis=0),(center+extent).max(axis=0)


def check(entry):
    work=ROOT/'build/rd-previews';pvs=(work/(entry['content']+'.pvs')).read_bytes();_,count,objects,step=struct.unpack_from('<4s3I',pvs)
    cameras=np.frombuffer(pvs,'<f4',offset=16).reshape(count,7+objects*12)[:,:7].astype(float)
    frames=ObjectFrames(work/(entry['content']+'.pvs.objects'));meshes=[Mesh(*row)for row in frames.models];collisions=[];tested=0
    for tick,records in enumerate(frames):
        spheres,radius=camera_spheres(cameras[tick])
        for identity,matrix,palette,overrides,geometry in records:
            mesh=meshes[identity]
            if not len(mesh.indices):continue
            low,high=mesh.bounds(palette,geometry);low,high=bounds_matrix(low,high,matrix)
            gap=np.maximum(np.maximum(low-spheres,spheres-high),0);near=(gap*gap).sum(axis=1)<radius*radius
            if not np.any(near):continue
            positions=mesh.posed(palette,geometry);world=positions@matrix[:,:3].T+matrix[:,3]
            triangles=world[mesh.indices].reshape(-1,3,3);tested+=1
            if any(sphere_hits(point,radius,triangles)for point in spheres[near]):collisions.append(dict(tick=tick*step,model=mesh.name))
    result=dict(key=entry['key'],frames=count,nearObjectsTested=tested,collisions=collisions)
    (work/(entry['content']+'-camera-check.json')).write_text(json.dumps(result,indent=2)+'\n')
    print('CAMERA',entry['key'],count,'ticks',len(collisions),'intersections',flush=True);return result


def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--keys',nargs='+',default=['all']);args=parser.parse_args()
    selected=[e for e in entries()if e['category']!='bt'and 'stock_course'not in e and('all'in args.keys or e['key']in args.keys)]
    rows=[check(e)for e in selected];(ROOT/'build/dx-feedback-2/moving-camera-check.json').write_text(json.dumps(rows,indent=2)+'\n')


if __name__=='__main__':main()
