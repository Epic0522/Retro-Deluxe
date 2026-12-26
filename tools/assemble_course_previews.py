#!/usr/bin/env python3
"""Assemble the Wii-sized four-course and cup-page movie atlases."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import io
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time
import zipfile

from PIL import Image
from cook_retro_deluxe import ROOT, OUT, entries
from cook_menu_movies import HEADER, strip_tex3ds_header, TEX3DS
from menu_movies import ThpMovie
from configure_retro_deluxe import race_cup_pages
from preview_etc1 import encode as encode_etc1
import hashlib

FPS=59.939998626708984
RETAIL=Path('data/extracted/thp/course')
CUPS=['kinoko','flower','star','special','koura','banana','konoha','thunder']
WORK=ROOT/'build/rd-previews'


class Films:
    def __init__(self,selected,retail):
        self.entries=preview_entries(selected);self.retail=retail;self.archives={};self.movies={};self.last_frames={}
        self.stock={c['id']:c['map']['index']for c in json.loads((ROOT/'project/wii-stock-assets.json').read_text())['courses']}

    def frame(self,index,kind,frame):
        entry=self.entries[index]
        if 'stock_course'not in entry:
            path=WORK/(entry['content']+'-frames.zip')
            while not path.is_file():time.sleep(2)
            if index not in self.archives:self.archives[index]=zipfile.ZipFile(io.BytesIO(path.read_bytes()))
            if len(self.archives)>8:
                oldest=next(iter(self.archives));self.archives.pop(oldest).close()
            with self.archives[index].open(f'{kind}/{frame:03d}.png')as stream:return Image.open(stream).convert('RGB')
        source=self.stock[entry['stock_course']]
        if kind=='course':
            key=CUPS[source//4];region=(0,source%4*144,400,(source%4+1)*144);native_frame=frame
        else:
            key='cup_select';cup=source//4;region=(cup//4*336,cup%4*180,(cup//4+1)*336,(cup%4+1)*180);native_frame=source%4*120+frame
        if key not in self.movies:self.movies[key]=ThpMovie(self.retail/(key+'.thp'))
        if self.last_frames.get(key,(None,))[0]!=native_frame:self.last_frames[key]=(native_frame,self.movies[key].frame(native_frame).convert('RGB'))
        return self.last_frames[key][1].crop(region)

    def close(self):
        for archive in self.archives.values():archive.close()


def pages(selected):
    return race_cup_pages(selected)


def preview_entries(selected):
    # Dad selected the Original Shy Guy Falls for this course's preview only.
    # The menu/catalog still retains both playable versions.
    result=list(selected)
    original=next((e for e in selected if e['key']=='dx:127:1'),None)
    if original:
        for i,entry in enumerate(result):
            if entry['key']=='dx:127:0':result[i]=original
    return result


def encode(name,width,height,render,workers,signature):
    destination=OUT/'movies'/(name+'.gmv');receipt=destination.with_suffix('.json')
    # The assembler consumes lossless scene-frame intermediates and the original THPs.
    if destination.exists()and receipt.exists():
        old=json.loads(receipt.read_text())
        if old.get('signature')==signature:return old
    started=time.monotonic();frame_bytes=width*height//2
    with tempfile.TemporaryDirectory(prefix='rd-wii-film-')as directory:
        folder=Path(directory)
        def compress(item):
            frame,image=item
            return encode_etc1(image)
        partial=destination.with_suffix('.partial');destination.parent.mkdir(parents=True,exist_ok=True)
        with ThreadPoolExecutor(max_workers=workers)as pool,partial.open('wb')as output:
            output.write(HEADER.pack(b'GMV1',1,width,height,480,5994000,100000,frame_bytes,64))
            pending=[]
            for frame in range(480):
                pending.append(pool.submit(compress,(frame,render(frame))))
                if len(pending)>=workers*2:output.write(pending.pop(0).result())
            for task in pending:output.write(task.result())
        partial.replace(destination)
    record=dict(signature=signature,encoder='etcpak ETC1, native PICA layout',path='movies/'+destination.name,width=width,height=height,frames=480,fps=FPS,wiiResolution=True,seconds=round(time.monotonic()-started,2),bytes=destination.stat().st_size)
    receipt.write_text(json.dumps(record,indent=2)+'\n');print('ATLAS',name,record['seconds'],'seconds',flush=True);return record


def signature_for(indices,selected):
    selected=preview_entries(selected)
    rows=[]
    for index in indices:
        entry=selected[index]
        if 'stock_course'in entry:rows.append('retail:'+str(entry['stock_course']))
        else:
            path=WORK/(entry['content']+'-frames.json');archive=WORK/(entry['content']+'-frames.zip')
            while not path.is_file()or not archive.is_file():time.sleep(2)
            rows.append(json.loads(path.read_text())['signature'])
    source=Path(__file__).read_bytes()+(ROOT/'tools/preview_etc1.py').read_bytes()
    return hashlib.sha256(source+json.dumps(rows).encode()).hexdigest()


def write_headers(selected,groups):
    # Keep the accepted retail non-course streams and append new scenery atlases.
    header=ROOT/'include/mkw/menu_movie_assets.hpp';text=header.read_text()
    marker='#include <mkw/rd_movie_streams.inc>'
    if marker not in text:
        start=text.index('inline constexpr UiMovieStreamInfo UiMovieStreams[]=')
        at=text.index('};',start);text=text[:at]+marker+'\n'+text[at:]
        start=text.index('inline constexpr UiMovieRegionInfo UiMovieRegions[]=')
        at=text.index('};',start);text=text[:at]+'#include <mkw/rd_movie_regions.inc>\n'+text[at:]
        header.write_text(text)
    stream_lines=[];regions=[];base=19
    for cup in range(51):
        stream_lines.append('{"movies/rd_course_cup_%02d.gmv",512,1024,480,59.93999863f},'%cup)
        for row in range(4):
            regions.append('{"rd_course_preview_%u",%u,0.f,%.9ff,%.9ff,%.9ff},'%(cup*4+row,base+cup,row*144/1024,400/512,(row+1)*144/1024))
    for page,group in enumerate(groups):
        stream_lines.append('{"movies/rd_cup_page_%02d.gmv",1024,1024,480,59.93999863f},'%page)
        for local in range(group['count']):
            cup=group['first']+local;x=local//4*336;y=local%4*180
            regions.append('{"rd_cup_movie_%u",%u,%.9ff,%.9ff,%.9ff,%.9ff},'%(cup,base+51+page,x/1024,y/1024,(x+336)/1024,(y+180)/1024))
    (ROOT/'include/mkw/rd_movie_streams.inc').write_text('\n'.join(stream_lines)+'\n')
    (ROOT/'include/mkw/rd_movie_regions.inc').write_text('\n'.join(regions)+'\n')
    (WORK/'atlas-layout.json').write_text(json.dumps(dict(courseSize=[400,144],cupSize=[336,180],fps=FPS,frames=480,pages=groups,regions=255),indent=2)+'\n')


def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--retail',type=Path,default=RETAIL);parser.add_argument('--workers',type=int,default=6);parser.add_argument('--headers-only',action='store_true');args=parser.parse_args()
    selected=[e for e in entries()if e['category']!='bt'];groups=pages(selected);write_headers(selected,groups)
    if args.headers_only:return
    films=Films(selected,args.retail);records=[]
    for cup in range(51):
        def render(frame):
            image=Image.new('RGB',(512,1024))
            for row in range(4):image.paste(films.frame(cup*4+row,'course',frame),(0,row*144))
            return image
        records.append(encode('rd_course_cup_%02d'%cup,512,1024,render,args.workers,signature_for(range(cup*4,cup*4+4),selected)))
    for page,group in enumerate(groups):
        def render(frame):
            image=Image.new('RGB',(1024,1024));chapter=frame//120
            for local in range(group['count']):image.paste(films.frame((group['first']+local)*4+chapter,'cup',frame%120),(local//4*336,local%4*180))
            # Wii's unused bottom strip carries the chapter brightness marker.
            image.putpixel((8+16*chapter,728),(255,255,255))
            return image
        records.append(encode('rd_cup_page_%02d'%page,1024,1024,render,args.workers,signature_for(range(group['first']*4,(group['first']+group['count'])*4),selected)))
    films.close();(WORK/'atlas-receipt.json').write_text(json.dumps(records,indent=2)+'\n');print('COMPLETE',len(records),'Wii-sized movie atlases',flush=True)


if __name__=='__main__':main()
