#!/usr/bin/env python3
"""Pack explicit RD courses, including recursive model and effect textures."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
from functools import lru_cache
from model_sources import visual_entry
from cook_retro_deluxe import entries,ROOT,OUT
from gx_material import GMDL_SUBMESH_BYTES
from water_surface_registry import load_water_registry,validate_water_surface


@lru_cache(maxsize=1)
def water_registry():
    return load_water_registry()

@lru_cache(maxsize=1)
def cache_order_cooker():
    sources=('tools/course_cache_order.cpp','include/mkw/course_cache_order.hpp',
             'include/mkw/visibility.hpp','include/mkw/retail_lighting.hpp','include/mkw/math.hpp')
    signature=hashlib.sha256(b''.join((ROOT/name).read_bytes() for name in sources)).hexdigest()[:16]
    build=ROOT/'build/rd-course-cache-cooker'
    name='cache-order-'+signature+('.exe' if os.name=='nt' else '')
    tool=build/name
    if not tool.is_file():
        compiler=os.environ.get('CXX') or shutil.which('clang++') or shutil.which('g++') or shutil.which('c++')
        if not compiler:return None  # The runtime can order existing course packs.
        build.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(dir=build) as temp:
            candidate=Path(temp)/name
            subprocess.run([compiler,'-O2','-std=c++17','-I',ROOT/'include',ROOT/sources[0],'-o',candidate],check=True)
            candidate.replace(tool)
    return tool


def pack_entry(entry):
    key=entry['content'];index=entry['runtime_index']
    conversion=json.loads((ROOT/'build/rd-courses'/key/'receipt.json').read_text())
    if not conversion['success']:raise ValueError('Unconverted geometry '+key)
    map_root=ROOT/'build/rd-maps';map_info=json.loads((map_root/(key+'.json')).read_text())
    effect_root=ROOT/'build/rd-effects'/key
    effects=json.loads((effect_root/'course-effects.json').read_text())
    files={}
    payloads={}
    def add(name,source=None):
        source=source or OUT/name
        if source not in payloads:
            payloads[source]=source.read_bytes()
        files[name]=payloads[source]
        return files[name]
    def model(name):
        relative='models/'+name+'.gmdl';data=add(relative)
        magic,version,nv,ni,ns,nt=struct.unpack_from('<4s5I',data)
        if magic!=b'GMDL' or version not in GMDL_SUBMESH_BYTES:raise ValueError('Invalid model '+name)
        start=24+ns*GMDL_SUBMESH_BYTES[version]
        for i in range(nt):
            texture=data[start+i*64:start+(i+1)*64].split(b'\0')[0].decode()
            add('textures/'+texture+'.t3x')
    for suffix in ['', '_sky']:
        for mesh in (OUT/'models'/(key+suffix+'.list')).read_text().split():
            model(mesh)
            if not suffix and (cooker:=cache_order_cooker()):
                order=subprocess.check_output([cooker,OUT/'models'/(mesh+'.gmdl')])
                if order:files['models/'+mesh+'.cord']=order
    # Reconstruct fields from the structured conversion receipt so interrupted
    # batches written by the older whitespace writer retain authored spaces.
    manifest=OUT/'models'/(key+'_visuals.list')
    manifest.write_text(''.join('\t'.join(item[field] for field in ['resource','model','gmdl','bank'])+'\n' for item in conversion['objects']))
    for line in manifest.read_text().splitlines():
        resource,name,mesh,bank=visual_entry(line);model(mesh)
        if bank!='-':add('models/'+bank+'.dobj')
    for profile in effects:
        bank=effect_root/profile['bank'];data=add('textures/'+bank.name,bank)
        count=struct.unpack_from('<I',data,12)[0]
        for i in range(count):
            texture=data[20+40*i:52+40*i].split(b'\0')[0].decode()+'.t3x'
            source=effect_root/texture
            add('textures/'+texture,source if source.is_file() else OUT/'textures'/texture)
    for name in [map_info['texture'],map_info['overview']]:add(name,map_root/name)
    # Source-classified visual water is lightweight course-local metadata.
    # Original Wii courses continue using their native water behavior.
    water_assets={}
    water_name='models/'+key+'_water.bin'
    # Authored water patches are bound to exact source archives.
    if 'stock_course' not in entry and not key.startswith('rd_slot_'):
        staged=ROOT/'build/rd-water-final'/water_name
        source=staged if staged.is_file() else OUT/water_name
        raw=add(water_name,source) if source.is_file() else None
        registered=validate_water_surface(key,raw,water_registry())
    else:
        raw=None;registered=False
    if registered:
        if len(raw)<12:raise ValueError('Truncated water metadata '+key)
        magic,nt,ns=struct.unpack_from('<4sII',raw)
        if magic!=b'WTR1' or nt>12000 or ns>4096 or len(raw)!=12+36*nt+24*ns:
            raise ValueError('Invalid water metadata '+key)
        water_assets[water_name]=hashlib.sha256(raw).hexdigest()
    # Authored overview assets are independent of the detailed map bake.
    # Keep future course packs complete; current scoped deliveries may carry
    # these unique names loose without rebuilding unchanged scenery packs.
    authored_assets={}
    bindings=ROOT/'build/rd-art-overview/bindings.json'
    if bindings.is_file():
        data=json.loads(bindings.read_text())
        art=next((row for row in data['maps'] if row['key']==entry['key']),None)
        if art:
            names_art=[art['texture']]
            if art['theme']>=0:
                pattern=data['patterns'][art['theme']]
                # All twenty themes have now been approved and delivered.
                names_art.append(pattern['texture'])
            for name in names_art:
                raw=add(name,ROOT/'build/rd-art-overview'/name)
                authored_assets[name]=hashlib.sha256(raw).hexdigest()
    names=sorted(files);strings=b''.join(name.encode()+b'\0'for name in names)
    offset=(12+12*len(names)+len(strings)+31)&~31;name_offset=0;table=[]
    for name in names:
        size=len(files[name]);table.append((name_offset,offset,size));name_offset+=len(name.encode())+1;offset+=(size+31)&~31
    if offset>=1<<31:raise ValueError('Course exceeds MPK1 seek range')
    output=OUT/'packs'/(key+'.pak');output.parent.mkdir(parents=True,exist_ok=True);temporary=output.with_suffix('.tmp')
    with temporary.open('wb')as stream:
        stream.write(struct.pack('<4sII',b'MPK1',len(names),len(strings)))
        for row in table:stream.write(struct.pack('<3I',*row))
        stream.write(strings);stream.write(bytes((-stream.tell())%32))
        for name,row in zip(names,table):
            data=files[name];stream.write(data);stream.write(bytes((-len(data))%32))
    temporary.replace(output)
    result=dict(key=entry['key'],index=index,files=len(names),bytes=output.stat().st_size,sha256=hashlib.sha256(output.read_bytes()).hexdigest(),sorted_index=True,
                map_assets={name:hashlib.sha256(files[name]).hexdigest() for name in [map_info['texture'],map_info['overview']]},authored_map_assets=authored_assets,
                static_object_snapshot=map_info.get('staticObjectSnapshot'),water_assets=water_assets)
    output.with_suffix('.json').write_text(json.dumps(result,indent=2)+'\n')
    return result


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--keys',nargs='+',required=True);a=p.parse_args()
    selected=[e for e in entries()if e.get('public_input', True) and ('all' in a.keys or e['key'] in a.keys)]
    if not selected or ('all' not in a.keys and len(selected)!=len(set(a.keys))):
        p.error('Unknown or reserved course key')
    for entry in selected:print(json.dumps(pack_entry(entry)))


if __name__=='__main__':main()
