#!/usr/bin/env python3
"""Render race-course menu films from KMP cameras and cooked scenery assets.

The sampler is built from tools/course_preview_scene.cpp and the game's native
scene sources. It exports camera/object matrices, with no racer draw assets.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import time

import numpy as np
from PIL import Image
from cook_retro_deluxe import ROOT, OUT, entries
from cook_course_objects import visual_entry
from cook_menu_movies import HEADER, strip_tex3ds_header, TEX3DS
from course_preview_gpu import SceneryRenderer
from preview_assets import ObjectFrames
from import_courses import kmp_database
from race_map_bake import course_lighting


def source_flow():
    data=(ROOT/'assets/common/ObjFlow.bin').read_bytes();flow={}
    for i in range(struct.unpack_from('>H',data)[0]):
        at=2+i*116;identity=struct.unpack_from('>H',data,at)[0]
        flow[identity]=(data[at+2:at+34].split(b'\0')[0].decode(),data[at+34:at+98].split(b'\0')[0].decode().split(';'))
    return flow


def sample_signature(entry,sampler,work,step):
    obstacle=work/(entry['content']+'.pvs.obstacles')
    pack=json.loads((OUT/'packs'/(entry['content']+'.json')).read_text())
    category_marker=(ROOT/'project/rd-battle-preview-cameras.json').read_bytes() if entry['category']=='bt' else b''
    sibling=json.loads((ROOT/'project/rd-course-preview-cameras.json').read_text()).get(entry['key'])
    if sibling:category_marker+=json.dumps(sibling,sort_keys=True).encode()+(ROOT/sibling['cameraKmp']).read_bytes()
    return hashlib.sha256(sampler.read_bytes()
        +(ROOT/'assets/courses'/entry['content']/'course.kmp').read_bytes()
        +(obstacle.read_bytes()if obstacle.is_file()else b'')
        +pack['sha256'].encode()+str(step).encode()+category_marker).hexdigest()


def battle_preview_camera(entry,path):
    """Return a host-only overview only for a valid battle KMP with no opening."""
    if entry['category']!='bt':return None
    data=path.read_bytes()
    if len(data)<16 or data[:4]!=b'RKMD':raise ValueError('Invalid battle KMP header')
    size,count,header=struct.unpack_from('>IHH',data,4)
    if size!=len(data) or not count or header<16+4*count or header>size:raise ValueError('Invalid battle KMP table')
    offsets=[header+struct.unpack_from('>I',data,16+4*i)[0] for i in range(count)]+[size]
    if offsets!=sorted(offsets) or any(b-a<8 for a,b in zip(offsets,offsets[1:])):raise ValueError('Invalid battle KMP section bounds')
    tags=[data[a:a+4] for a in offsets[:-1]]
    if len(set(tags))!=len(tags) or b'CAME' not in tags:raise ValueError('Missing or duplicate battle KMP section')
    sections=kmp_database(path)
    came=sections['CAME'];opening=came['header_extra']>>8
    overrides=json.loads((ROOT/'project/rd-battle-preview-cameras.json').read_text())
    force=overrides.get(entry['key'],{}).get('mode')=='arena-overview'
    if opening<came['count'] and not force:return None
    if opening>=came['count'] and opening!=255:raise ValueError('Invalid battle opening camera index')
    for tag in ('MSPT','JGPT','KTPT'):
        records=sections.get(tag,{}).get('records',[])
        if not records:continue
        points=np.asarray([r['position'] for r in records],dtype=np.float64)
        if not np.isfinite(points).all():raise ValueError('Nonfinite battle '+tag+' position')
        low=points.min(axis=0);high=points.max(axis=0);center=(low+high)*.5
        span=max(float(np.max(high-low)),1500.0);distance=span*1.5
        eye=center+np.array([-.65,1.0,-.8])*distance
        return {'cameraMode':'host-battle-overview' if force else 'host-battle-fallback','motion':'eight-second overview orbit','pointSource':tag,'eye':eye.tolist(),'target':center.tolist(),'span':span}
    raise ValueError('Battle KMP lacks overview points')


def sample_scene(entry,sampler,work,step):
    path=work/(entry['content']+'.pvs');receipt=path.with_suffix('.json')
    fallback=battle_preview_camera(entry,ROOT/'assets/courses'/entry['content']/'course.kmp')
    mode=fallback['cameraMode'] if fallback else 'native-opening'
    sibling=json.loads((ROOT/'project/rd-course-preview-cameras.json').read_text()).get(entry['key'])
    if sibling:mode='source-sibling-opening'
    signature=sample_signature(entry,sampler,work,step)
    if not path.exists()or not receipt.exists()or json.loads(receipt.read_text()).get('signature')!=signature or json.loads(receipt.read_text()).get('cameraMode','native-opening')!=mode:
        folder=ROOT/'assets/courses'/entry['content']
        with path.with_suffix('.log').open('w')as log:
            args=[str(sampler),'Race/Course/'+entry['content']+'.szs',str(entry['native_slot']),str(folder/'course.kmp'),str(path),str(step)]
            if fallback:args+=['--battle-overview' if mode=='host-battle-overview' else '--battle-fallback',*[str(v) for v in fallback['eye']+fallback['target']]]
            if sibling:args+=['--camera-kmp',str(ROOT/sibling['cameraKmp'])]
            subprocess.run(args,cwd=OUT,stdout=log,stderr=subprocess.STDOUT,check=True)
        receipt.write_text(json.dumps(dict(signature=signature,cameraMode=mode,overview=fallback))+'\n')
    import shutil
    if not fallback:shutil.copyfile(str(path)+'.icam',work/(entry['content']+'.icam'))
    data=path.read_bytes();magic,frames,objects,step=struct.unpack_from('<4s3I',data)
    if magic!=b'PVS1':raise ValueError('Invalid camera sample '+str(path))
    rows=np.frombuffer(data,'<f4',offset=16).reshape(frames,7+objects*12)
    return rows[:,:7],rows[:,7:].reshape(frames,objects,3,4),step


def prepare_scene(renderer,entry,flow,work=None):
    renderer.content=entry['content']
    renderer.clear_scene();content=entry['content'];identity=np.eye(4)
    for suffix,sky in [('_sky',True),('',False)]:
        for name in (OUT/'models'/(content+suffix+'.list')).read_text().splitlines():
            if name:renderer.draws.append((renderer.mesh(name),-1,sky))
    object_frames=ObjectFrames((work or ROOT/'build/rd-previews')/(content+'.pvs.objects'))
    meshes=[renderer.mesh(model,bank)for model,bank in object_frames.models]
    renderer.light_archive='Race/Course/'+content+'.szs'
    renderer.lights,renderer.ambients=course_lighting(renderer.light_archive)
    if len(renderer.lights)<8:renderer.lights+= [(0,0,[0,0,-1],0)]*(8-len(renderer.lights))
    return dict(transport='production CourseObject presenters, all 60 Hz ticks',uniqueModels=len(renderer.meshes)),object_frames,meshes


def render_signature(entry,sampler):
    pack=json.loads((OUT/'packs'/(entry['content']+'.json')).read_text())
    core=b''.join((ROOT/'tools'/name).read_bytes()for name in ['course_preview_gpu.py','preview_assets.py','course_preview_light.py','course_preview_light.cpp'])
    if entry['key']=='dx:70:0':
        core+=(ROOT/'project/rd-ngc-lightning.json').read_bytes()
    if entry['key']=='dx:134:1':
        core+=(ROOT/'tools/rd_wiiu_statue_colours.py').read_bytes()
        core+=(ROOT/'project/rd-wiiu-statue-colours.json').read_bytes()
    core+=b''.join((ROOT/name).read_bytes()for name in ['src/retail_lighting.cpp','include/mkw/course_lighting.hpp','include/mkw/retail_lighting.hpp','include/mkw/light_texture_blend.hpp','include/mkw/math.hpp'])
    recipe=b'Wii-preview-400x144x480-336x180x120-native60-v1'
    kmp=(ROOT/'assets/courses'/entry['content']/'course.kmp').read_bytes()
    obstacle=ROOT/'build/rd-previews'/(entry['content']+'.pvs.obstacles')
    extra=obstacle.read_bytes()if obstacle.is_file()else b''
    if entry['category']=='bt':extra+=(ROOT/'project/rd-battle-preview-cameras.json').read_bytes()
    archive_hash=entry.get('archive_sha256')
    if archive_hash is None:
        archive_hash=hashlib.sha256((OUT/'Race/Course'/(entry['content']+'.szs')).read_bytes()).hexdigest()
    return hashlib.sha256(sampler.read_bytes()+core+recipe+kmp+extra+archive_hash.encode()+pack['sha256'].encode()).hexdigest()


def cook(entry,renderer,sampler,work,step,workers,still=False,frame_stride=1):
    import io
    import zipfile
    content=entry['content'];destination=work/(content+'-frames.zip');receipt=work/(content+'-frames.json')
    pack=json.loads((OUT/'packs'/(content+'.json')).read_text())
    signature=hashlib.sha256((render_signature(entry,sampler)+':frame-stride:'+str(frame_stride)).encode()).hexdigest()
    if not still and destination.exists()and receipt.exists():
        previous=json.loads(receipt.read_text())
        if previous.get('signature')==signature:return {**previous,'cached':True}
    cameras,matrices,step=sample_scene(entry,sampler,work,1)
    camera_mode=json.loads((work/(content+'.json')).read_text()).get('cameraMode','native-opening')
    scene,object_frames,object_meshes=prepare_scene(renderer,entry,source_flow(),work)
    scene['cameraMode']=camera_mode
    scene['scenario']='Battle' if entry['category']=='bt' else 'Versus'
    object_frames=list(object_frames)
    def objects(index):
        return [(object_meshes[model],matrix,palette,overrides,geometry)for model,matrix,palette,overrides,geometry in object_frames[index]]
    started=time.monotonic()
    if still:
        for i in [0,len(cameras)//3,len(cameras)*2//3]:
            renderer.width,renderer.height=400,144
            renderer.framebuffer.release();renderer.framebuffer=renderer.context.simple_framebuffer((400,144));renderer.framebuffer.use()
            renderer.render(cameras[i],matrices[i],i,objects(i)).save(work/(content+f'-{i:03d}.png'))
        return scene
    partial=destination.with_suffix('.partial')
    scratch=tempfile.NamedTemporaryFile(prefix='rd-scene-frames-',suffix='.zip',delete=False)
    scratch_path=Path(scratch.name);scratch.close()
    with zipfile.ZipFile(scratch_path,'w',compression=zipfile.ZIP_STORED)as output:
        for kind,width,height,count in [('course',400,144,480),('cup',336,180,120)]:
            renderer.width,renderer.height=width,height
            renderer.framebuffer.release();renderer.framebuffer=renderer.context.simple_framebuffer((width,height));renderer.framebuffer.use()
            for frame in range(0,count,frame_stride):
                index=frame%len(cameras)
                image=renderer.render(cameras[index],matrices[index],index,objects(index))
                encoded=io.BytesIO();image.save(encoded,format='PNG',compress_level=1)
                output.writestr(f'{kind}/{frame:03d}.png',encoded.getvalue())
    import shutil
    shutil.copyfile(scratch_path,partial);partial.replace(destination);scratch_path.unlink()
    source='native KMP opening and production object presenters' if camera_mode=='native-opening' else 'same-course original authored KMP opening and current geometry/object presenters; selected version has no valid opening' if camera_mode=='source-sibling-opening' else 'KMP arena-point overview orbit and production battle object presenters'
    record=dict(key=entry['key'],name=entry['name'],signature=signature,frames=480,cupFrames=120,frameStride=frame_stride,renderedFrames=480//frame_stride,renderedCupFrames=120//frame_stride,fps=59.939998626708984,source=source,scene=scene,seconds=round(time.monotonic()-started,2),bytes=destination.stat().st_size)
    receipt.write_text(json.dumps(record,indent=2)+'\n');print('RENDER',entry['key'],record['seconds'],'seconds',flush=True)
    return record


def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--keys',nargs='+',default=['all']);parser.add_argument('--scene-sampler',type=Path,required=True);parser.add_argument('--step',type=int,default=4);parser.add_argument('--workers',type=int,default=4);parser.add_argument('--stills',action='store_true');parser.add_argument('--shard',default='0/1');args=parser.parse_args()
    if args.step not in [1,2,3,4]:parser.error('Choose a 60 Hz sampling step from 1 to 4')
    work=Path(os.environ.get('RD_PREVIEW_WORK',str(ROOT/'build/rd-previews')));work.mkdir(exist_ok=True)
    selected=[e for e in entries()if 'stock_course'not in e and
              (e['key'] in args.keys or ('all' in args.keys and e['category']!='bt') or ('battle' in args.keys and e['category']=='bt'))]
    shard,total=map(int,args.shard.split('/'));selected=[e for e in selected if e['index']%total==shard]
    renderer=SceneryRenderer(OUT);results=[];failed=[]
    for entry in selected:
        try:results.append(cook(entry,renderer,args.scene_sampler.resolve(),work,args.step,args.workers,args.stills,int(os.environ.get('RD_PREVIEW_FRAME_STRIDE','1'))))
        except Exception as error:
            import traceback
            traceback.print_exc();failed.append(dict(key=entry['key'],error=str(error)));print('FAIL',entry['key'],str(error),flush=True)
    renderer.clear_scene();report=dict(completed=len(results),selected=len(selected),failures=failed)
    prefix='battle-summary' if 'battle' in args.keys else 'summary'
    (work/f'{prefix}-{shard}.json').write_text(json.dumps(report,indent=2)+'\n');print(report,flush=True)
    return bool(failed)


if __name__=='__main__':raise SystemExit(main())
