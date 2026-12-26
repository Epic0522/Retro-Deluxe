#!/usr/bin/env python3
"""Add battle-only films; never regenerate existing race movie atlases."""
import argparse,hashlib,json,zipfile
from pathlib import Path
from PIL import Image
from assemble_course_previews import ROOT,OUT,WORK,Films,encode,FPS
from cook_retro_deluxe import entries
from rd_battle_previews import apply_header

def write_headers(selected):
    assert len(selected)==40 and all(e['category']=='bt' for e in selected)
    streams=[];regions=[]
    for cup in range(10):
        streams.append('{"movies/rd_battle_cup_%02d.gmv",512,1024,480,59.93999863f},'%cup)
        for row in range(4):
            regions.append('{"rd_battle_preview_%u",UiBattleMovieStreamBase+%u,0.f,%.9ff,%.9ff,%.9ff},'%(cup*4+row,cup,row*144/1024,400/512,(row+1)*144/1024))
    for page,count in [(0,8),(1,2)]:
        streams.append('{"movies/rd_battle_page_%02d.gmv",1024,1024,480,59.93999863f},'%page)
        for local in range(count):
            x=local//4*336;y=local%4*180
            regions.append('{"rd_battle_cup_movie_%u",UiBattleMovieStreamBase+%u,%.9ff,%.9ff,%.9ff,%.9ff},'%(page*8+local,10+page,x/1024,y/1024,(x+336)/1024,(y+180)/1024))
    (ROOT/'include/mkw/rd_battle_movie_streams.inc').write_text('\n'.join(streams)+'\n')
    (ROOT/'include/mkw/rd_battle_movie_regions.inc').write_text('\n'.join(regions)+'\n')
    p=ROOT/'include/mkw/menu_movie_assets.hpp';p.write_text(apply_header(p.read_text()))

def signature(indices,selected):
    rows=[]
    for i in indices:
        e=selected[i];p=WORK/(e['content']+'-frames.json');z=WORK/(e['content']+'-frames.zip')
        if not p.is_file() or not z.is_file():raise FileNotFoundError('Battle frames missing: '+e['key'])
        r=json.loads(p.read_text());assert r['frames']==480 and r['cupFrames']==120 and r['key']==e['key']
        with zipfile.ZipFile(z)as f:assert len(f.namelist())==600
        rows.append((e['key'],r['signature']))
    return hashlib.sha256(Path(__file__).read_bytes()+(ROOT/'tools/preview_etc1.py').read_bytes()+json.dumps(rows).encode()).hexdigest()

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--headers-only',action='store_true');parser.add_argument('--workers',type=int,default=4);args=parser.parse_args()
    selected=[e for e in entries()if e['category']=='bt'];write_headers(selected)
    if args.headers_only:return
    films=Films(selected,Path('/unused-battle-retail'));records=[]
    try:
        for cup in range(10):
            def render(frame):
                image=Image.new('RGB',(512,1024))
                for row in range(4):image.paste(films.frame(cup*4+row,'course',frame),(0,row*144))
                return image
            records.append(encode('rd_battle_cup_%02d'%cup,512,1024,render,args.workers,signature(range(cup*4,cup*4+4),selected)))
        for page,count in [(0,8),(1,2)]:
            def render(frame):
                image=Image.new('RGB',(1024,1024));chapter=frame//120
                for local in range(count):image.paste(films.frame((page*8+local)*4+chapter,'cup',frame%120),(local//4*336,local%4*180))
                image.putpixel((8+16*chapter,728),(255,255,255))
                return image
            records.append(encode('rd_battle_page_%02d'%page,1024,1024,render,args.workers,signature(range(page*32,(page*8+count)*4),selected)))
    finally:films.close()
    (ROOT/'build/rd-battle-previews/atlas-receipt.json').write_text(json.dumps(dict(fps=FPS,stages=[dict(key=e['key'],name=e['name'],content=e['content'])for e in selected],movies=records),indent=2)+'\n')
    print('COMPLETE 40 battle stages, 12 battle-only movie atlases',flush=True)

if __name__=='__main__':main()
