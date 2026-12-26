#!/usr/bin/env python3
"""Cook native DOF; indirect requires the authored BTI source library."""
import hashlib,json,math,struct
from cook_retro_deluxe import ROOT,entries
from rd_dof_source_repairs import texture_source

def generate():
    from configure_rd_dof_warp import generate as generate_warp
    generate_warp()
    rows=[];repairRows=[];evidence=[];pending=[]
    number=lambda f:format(f,'.9g')+('.f' if float(f).is_integer() else 'f')
    for e in entries():
        if 'stock_course'in e:continue
        path=ROOT/'assets/courses'/e.get('asset_key',e['content'])/'posteffect/posteffect.bdof'
        source=dict(key=e['key'],name=e['name'],source=str(path.relative_to(ROOT)),present=path.is_file())
        # USA805a6840..68b8: no file -> existing constructor with these overrides.
        flags,near,far,mode,blur,mask=0x111,0,100,2,0,2
        # The fallback overrides focus/range/strength/alphas; the other
        # authored-style values remain the original constructor constants.
        values=[20000.,1.,20.,1.,-.0075,-.0075,.4,.2,10.,15.]
        values=list(struct.unpack('>10f',struct.pack('>10f',*values)))
        if path.is_file():
            data=path.read_bytes()
            if len(data)<80 or data[:4]!=b'PDOF' or struct.unpack_from('>I',data,4)[0]!=80:raise ValueError('Invalid PDOF '+str(path))
            source['sha256']=hashlib.sha256(data).hexdigest()
            # Native SetBinary accepts v0 and maps only the low three flag bits.
            if data[8]!=0:raise ValueError('Unsupported PDOF version '+str(path))
            flags=struct.unpack_from('>H',data,16)[0]&7
            near,far,mode,blur,mask=data[18:23]
            values=list(struct.unpack_from('>10f',data,24))
        if not all(math.isfinite(v)for v in values):raise ValueError('Nonfinite PDOF '+str(path))
        texture,sourceRepair=texture_source(e['key'],path.parent)
        hasWarp=texture.is_file()
        rawFlags=flags
        if hasWarp:flags|=2 # Actual loader805a6948..6950, not just SetBinary.
        source.update(flags=flags,rawFlags=rawFlags,texturePresent=hasWarp,originalTexturePresent=(path.parent/'posteffect.bti').is_file(),sourceRepair=sourceRepair,textureSource=str(texture.relative_to(ROOT)),nearAlpha=near,farAlpha=far,mode=mode,blurMode=blur,maskMode=mask,values=values)
        if mode not in(1,2) or (flags&2 and not hasWarp):
            source['runtime']='pending-original-missing-indirect-texture';pending.append(e['key']);evidence.append(source);continue
        if near or flags&4 or blur not in(0,1) or values[3]<0 or (mode==1 and(mask not in(0,2)or values[1]<=0)):raise ValueError('Untranslated PDOF '+str(path))
        taps=[4,2][blur]
        archive='Race/Course/'+e['content']+'.szs'
        (repairRows if sourceRepair else rows).append('{'+','.join([json.dumps(archive),str(flags),str(far),str(taps),*[number(v)for v in [values[0],values[1],values[3]]],str(mode),str(mask)])+'},')
        source['runtime']='depth-mask-indirect-far-layer'if flags&2 else'depth-mask-far-layer'if mode==1 else'depth-tested-far-layer';evidence.append(source)
    rows+=repairRows
    header=['#pragma once','#include <cstdint>','#include <cstring>','namespace mkw {',
        'struct CourseDof {const char* archive;unsigned flags,farAlpha,taps;float focus,range,strength;unsigned mode=2,mask=0;float phaseU=0,phaseV=0;float farPlane()const{return focus+range*.5f;}};',
        'inline constexpr CourseDof CourseDofs[]={',*rows,'};',
        'inline const CourseDof* courseDof(const char* archive){for(const auto& d:CourseDofs)if(!std::strcmp(d.archive,archive))return &d;return nullptr;}','}']
    (ROOT/'include/mkw/course_dof.hpp').write_text('\n'.join(header)+'\n')
    work=ROOT/'build/rd-dof-source-repair';work.mkdir(parents=True,exist_ok=True)
    (work/'source.json').write_text(json.dumps(dict(profiles=len(rows),stockExcluded=32,rows=evidence,pendingIndirect=pending,sourceEvidence=['805a6840..68b8: missing-file mode2 fallback','8022035c..20464: native file fields/low3 flags','8021fd48..20030: mode2 far-plane, fixed alpha, native depth test','8021ed84..ee14: taps4/2 and radius','8021f114..f494: mode1 fog, RGB8/RGBA6 reinterpret and CTF_A8 mask','80237400..37e90: mask curves, filter and indirect lookup','8017222c..72454: original GXSetFog quantized registers']),indent=2)+'\n')
    print('PASS DOF profiles',len(rows),'; stock excluded32; indirect pending',len(pending))

if __name__=='__main__':generate()
