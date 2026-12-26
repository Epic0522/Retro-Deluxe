#!/usr/bin/env python3
"""Preserve authored nonstock DOF warp profiles and original IA8 samples.

Five known missing bindings use the explicit source-repair policy. All other
missing bindings remain pending; original course files are never modified.
"""
import hashlib,io,json,struct
from cook_retro_deluxe import ROOT,entries
from gclib.bti import BTI
from rd_dof_source_repairs import texture_source

def generate():
    rows=[];repairRows=[];evidence=[];textures={};pending=[]
    number=lambda f:format(f,'.9g')+('.f'if float(f).is_integer()else'f')
    for e in entries():
        if 'stock_course'in e:continue
        folder=ROOT/'assets/courses'/e.get('asset_key',e['content'])/'posteffect'
        bdof=folder/'posteffect.bdof'
        if not bdof.is_file():continue
        raw=bdof.read_bytes()
        rawFlags=struct.unpack_from('>H',raw,16)[0]&7
        bti,sourceRepair=texture_source(e['key'],folder)
        # USA805a6948..6950: successful BTI loading enables indirect even
        # when the authored PDOF did not set bit1.
        if not(rawFlags&2)and not bti.is_file():continue
        assert len(raw)==80 and raw[:4]==b'PDOF'and raw[8]==0
        values=list(struct.unpack_from('>10f',raw,24))
        source=dict(key=e['key'],archive='Race/Course/'+e['content']+'.szs',bdof=str(bdof.relative_to(ROOT)),bdofSha256=hashlib.sha256(raw).hexdigest(),values=values,mode=raw[20],rawFlags=rawFlags,runtimeFlags=rawFlags|(2 if bti.is_file()else 0),btiPresent=bti.is_file(),originalBtiPresent=(folder/'posteffect.bti').is_file(),sourceRepair=sourceRepair)
        if not bti.is_file():
            source['status']='pending-original-missing-texture-behaviour';pending.append(e['key']);evidence.append(source);continue
        data=bti.read_bytes();sha=hashlib.sha256(data).hexdigest();texture=BTI(io.BytesIO(data))
        # Original instances all use this one IA8 mip/repeat/linear setup.
        assert int(texture.image_format.value)==3 and(texture.width,texture.height)==(32,32)
        assert int(texture.wrap_s.value)==int(texture.wrap_t.value)==1
        assert int(texture.min_filter.value)==int(texture.mag_filter.value)==1 and texture.mipmap_count==1
        pixels=list(texture.render().get_flattened_data());samples=bytes(c for r,g,b,a in pixels for c in(r,a))
        assert all(r==g==b for r,g,b,a in pixels)
        textures[sha]=samples
        source.update(bti=str(bti.relative_to(ROOT)),btiSha256=sha,status='explicit-missing-bti-source-repair'if sourceRepair else'authored-warp-library')
        (repairRows if sourceRepair else rows).append('{'+','.join([json.dumps(source['archive']),*[number(v)for v in values[4:10]]])+'},')
        evidence.append(source)
    rows+=repairRows
    assert len(textures)==1
    sha,samples=next(iter(textures.items()))
    lines=['#pragma once','#include <cstdint>','#include <cstring>','namespace mkw {',
           'struct CourseDofWarp {const char* archive;float speedU,speedV,amplitudeU,amplitudeV,scaleU,scaleV;};',
           'inline constexpr CourseDofWarp CourseDofWarps[]={',*rows,'};',
           'inline constexpr std::uint8_t DofWarpIA8[32*32*2]={']
    for offset in range(0,len(samples),32):lines.append(','.join(str(v)for v in samples[offset:offset+32])+',')
    lines+=['};','inline const CourseDofWarp* courseDofWarp(const char* archive){for(const auto& d:CourseDofWarps)if(!std::strcmp(d.archive,archive))return &d;return nullptr;}','}']
    (ROOT/'include/mkw/course_dof_warp.hpp').write_text('\n'.join(lines)+'\n')
    work=ROOT/'build/rd-dof-source-repair';work.mkdir(parents=True,exist_ok=True)
    (work/'warp-library-source.json').write_text(json.dumps(dict(sourceProfiles=len(rows),stockExcluded=32,pending=pending,textureSha256=sha,decodedIA8Sha256=hashlib.sha256(samples).hexdigest(),rows=evidence,scope='source library; runtime evidence in final verification'),indent=2)+'\n')
    print('PASS authored DOF warp library',len(rows),'profiles,',len(samples),'IA8 bytes;',len(pending),'missing-texture source cases pending')

if __name__=='__main__':generate()
