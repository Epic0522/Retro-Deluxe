#!/usr/bin/env python3
"""Sample the installed ETC1 course movies for the Detailed UI dissolve."""
import argparse
import ctypes
import json
from itertools import combinations
from pathlib import Path
import re
import subprocess
import tempfile

import numpy as np
from PIL import Image

from halve_menu_movies import decode, HEADER
from cook_rd_detailed_loading import ROOT

EXPORT = r'''
#include <mkw/menu_movie_assets.hpp>
#include <mkw/loading_preview_pixels.hpp>
#include <cstdio>
#include <string_view>
int main(){
    for(const auto& r:mkw::UiMovieRegions){
        std::string_view s=r.key;
        if(!s.starts_with("rd_course_preview_")&&!s.starts_with("rd_battle_preview_"))continue;
        const auto& movie=mkw::UiMovieStreams[r.stream];
        std::printf("%s %s %u %u %.9f %.9f %.9f %.9f\n",r.key,movie.path,mkw::loading_preview::Width,
            mkw::loading_preview::Height,r.u0,r.v0,r.u1,r.v1);
    }
}
'''


def regions():
    with tempfile.TemporaryDirectory() as temporary:
        tool=Path(temporary)/'preview-regions'
        subprocess.run(['clang++','-std=c++20','-I',str(ROOT/'include'),'-xc++','-','-o',str(tool)],
                       input=EXPORT,text=True,check=True)
        return [line.split() for line in subprocess.check_output([tool],text=True).splitlines()]


def read_catalog():
    source=(ROOT/'include/mkw/course_catalog.hpp').read_text()
    text=source.split('Courses[]={',1)[1].split('\n};',1)[0]
    rows=[re.findall(r'"([^"]*)"',line) for line in text.splitlines() if line.startswith('{"')]
    ordering=source.split('RaceCoursePreviewIndices[]={',1)[1].split('};',1)[0]
    previews={int(region):rows[i] for i,region in enumerate(ordering.split(',')) if region.strip() and int(region)>=0}
    battle=[row for row in rows if row[5].startswith('rd_bt_')]
    return previews,battle


def select_stills(thumbs, frames, frame_count):
    # Compare small images to emphasize changes of camera and scene over
    # flicker, texture noise and passing effects. Keep the clip's time order.
    features=np.array([np.asarray(im.resize((24,12),Image.Resampling.BOX),dtype=np.float32).ravel()
                       for im in thumbs])
    distances=np.abs(features[:,None]-features[None,:]).mean(axis=2)
    buckets=[np.flatnonzero(np.array(frames)*4//frame_count==i) for i in range(4)]
    quartet=np.stack(np.meshgrid(*buckets,indexing='ij'),axis=-1).reshape(-1,4)
    # Discount nearly black frames even when they differ substantially.
    visibility=np.clip(features.mean(axis=1)/22,0,1)
    def best(choices):
        pairs=distances[choices[:,[0,0,0,1,1,2]],choices[:,[1,2,3,2,3,3]]]
        score=pairs.min(axis=1)+.30*pairs.mean(axis=1)-20*(1-visibility[choices]).sum(axis=1)
        winner=score.argmax()
        return choices[winner], pairs[winner].min(), score[winner]

    chosen, separation, score=best(quartet)
    if separation<6:
        # A long static shot can occupy multiple quarters. Look across
        # the whole movie for a more distinct set in that case.
        candidate, spread, value=best(np.array(list(combinations(range(len(frames)),4))))
        if spread>separation and value>score:
            chosen=candidate
    base=[frames.index(i*frame_count//4) for i in range(4)]
    old=distances[np.ix_(base,base)][np.triu_indices(4,1)]
    new=distances[np.ix_(chosen,chosen)][np.triu_indices(4,1)]
    return chosen, float(old.min()), float(new.min()), float(old.mean()), float(new.mean())


def run():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('assets',type=Path)
    parser.add_argument('output',type=Path)
    parser.add_argument('--receipt',type=Path,required=True)
    parser.add_argument('--content',action='append',default=[])
    args=parser.parse_args()
    dest=args.output/'loading/rd/film'
    dest.mkdir(parents=True,exist_ok=True)
    courses,battle=read_catalog()
    deck={}
    for key,path,w,h,*uv in regions():
        index=int(key.rsplit('_',1)[1])
        row=battle[index] if key.startswith('rd_battle_') else courses.get(index)
        if row is None:
            continue
        _,archive,_,_,_,content,*_=row
        if args.content and content not in args.content:
            continue
        assert Path(archive).stem==content
        deck.setdefault(path,[]).append((content,int(w),int(h),tuple(map(float,uv))))
    expected=set(args.content) if args.content else {row[5] for row in [*courses.values(),*battle]}

    lz=ctypes.CDLL('/opt/homebrew/lib/liblz4.dylib')
    lz.LZ4_compressBound.argtypes=[ctypes.c_int]
    lz.LZ4_compressBound.restype=ctypes.c_int
    for name in ('LZ4_compress_default','LZ4_decompress_safe'):
        fn=getattr(lz,name)
        fn.argtypes=[ctypes.c_void_p,ctypes.c_void_p,ctypes.c_int,ctypes.c_int]
        fn.restype=ctypes.c_int
    rows=[]
    for path,tiles in deck.items():
        thumbnails={tile[0]:[] for tile in tiles}
        with (args.assets/path).open('rb') as source:
            magic,version,w,h,count,num,den,size,offset=HEADER.unpack(source.read(HEADER.size))
            assert magic==b'GMV1' and version==1 and size==w*h//2 and count>=4
            # Include each quarter's old sample so the offline comparison
            # measures the same inputs and still works for short clips.
            frames=sorted({count*i//32 for i in range(32)}|{count*i//4 for i in range(4)})
            for sample in frames:
                source.seek(offset+sample*size)
                frame=decode(source.read(size),w,h)
                for content,outw,outh,uv in tiles:
                    x0,y0,x1,y1=[round(a*b) for a,b in zip(uv,(w,h,w,h))]
                    im=frame.crop((x0,y0,x1,y1))
                    rw,rh=im.size
                    cropw,croph=min(rw,int(rh*outw/outh)),min(rh,int(rw*outh/outw))
                    ox,oy=(rw-cropw)//2,(rh-croph)//2
                    thumb=im.crop((ox,oy,ox+cropw,oy+croph)).resize((outw,outh),Image.Resampling.LANCZOS)
                    thumbnails[content].append(thumb)
        for name,thumbs in thumbnails.items():
            chosen,old_min,new_min,old_mean,new_mean=select_stills(thumbs,frames,count)
            encoded=bytearray()
            for i in chosen:
                rgb=np.asarray(thumbs[i],dtype=np.uint16)
                packed=(rgb[:,:,0]>>3)<<11|(rgb[:,:,1]>>2)<<5|(rgb[:,:,2]>>3)
                encoded.extend(np.asarray(packed,dtype='<u2').tobytes())
            payload=bytes(encoded)
            bound=lz.LZ4_compressBound(len(payload))
            out=ctypes.create_string_buffer(bound)
            coded=lz.LZ4_compress_default(payload,out,len(payload),bound)
            assert 0<coded<=len(payload)
            raw=ctypes.create_string_buffer(len(payload))
            assert lz.LZ4_decompress_safe(out,raw,coded,len(payload))==len(payload) and raw.raw==payload
            (dest/f'{name}.bin').write_bytes(b'RDP1'+out.raw[:coded])
            rows.append(dict(content=name,source=path,frames=[frames[i] for i in chosen],
                             previousMinDistance=old_min,minDistance=new_min,
                             previousMeanDistance=old_mean,meanDistance=new_mean,
                             encodedBytes=coded+4,decodedBytes=len(payload)))
    assert {x['content'] for x in rows}==expected
    args.receipt.write_text(json.dumps(rows,ensure_ascii=False,indent=2)+'\n')
    print('Staged',len(rows),'preview tiles,',sum(x['encodedBytes'] for x in rows),'stored bytes')


if __name__=='__main__':
    run()
