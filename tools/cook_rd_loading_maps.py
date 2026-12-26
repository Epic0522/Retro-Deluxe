#!/usr/bin/env python3
"""Cook Detailed loading cards by released course identity."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import json
import re
import struct

import numpy as np
from PIL import Image, ImageDraw

from cook_rd_detailed_loading import ROOT, FONT, bitmap, find_image, resized, section
from cook_race_hud import font_strings

ROWS = 320
Q = 16


def catalog(name, begin):
    text = (ROOT / 'include/mkw' / name).read_text().split(begin, 1)[1].split('\n};', 1)[0]
    return [line for line in text.splitlines() if line.startswith('{')]


def route(kmp):
    p, count = section(kmp, b'ENPT')
    points = [struct.unpack_from('>3f', kmp, p + 20*i)[::2] for i in range(count)]
    p, count = section(kmp, b'ENPH')
    groups = [kmp[p+16*i:p+16*(i+1)] for i in range(count)]
    if not groups:
        return points, False
    stack, best, length, closed, steps = [[0]], [], 0, False, 0
    while stack and steps < 20000:
        chain = stack.pop()
        last = groups[chain[-1]]
        links = [g for g in last[8:14] if g < count]
        size = sum(groups[g][1] for g in chain)
        closes = 0 in links
        if (closes, size) > (closed, length):
            best, length, closed = chain, size, closes
        stack.extend(chain+[g] for g in reversed(links) if g not in chain)
        steps += 1
    return [points[i] for g in best for i in range(groups[g][0], sum(groups[g][:2])) if i < len(points)], closed


def samples(points, closed, flag):
    if len(points) < 2:
        return np.empty((0, 2), np.float32)
    if closed:
        if len(flag):
            near = np.argmin(np.square(points-flag.mean(axis=0)).sum(axis=1))
            points = np.roll(points, -near, axis=0)
        points = np.vstack([points, points[:1]])
    distance = np.r_[0, np.cumsum(np.linalg.norm(np.diff(points, axis=0), axis=1))]
    if distance[-1] < 1:
        return np.empty((0, 2), np.float32)
    where = np.linspace(0, distance[-1], ROWS)
    return np.c_[np.interp(where, distance, points[:,0]), np.interp(where, distance, points[:,1])]


def alpha_only(source):
    image = Image.open(source).convert('RGBA')
    alpha = image.getchannel('A')
    if alpha.getextrema()[0] < 255:
        return alpha, False
    # Local-photo fallback has an opaque backdrop. Its repeated background
    # paint is lifted out before whitening the map coverage.
    rgb = np.asarray(image)[:, :, :3].astype(np.int16)
    border = np.concatenate([rgb[0], rgb[-1], rgb[:,0], rgb[:,-1]])
    colors, amount = np.unique(border, axis=0, return_counts=True)
    background = colors[amount.argmax()]
    distance = np.max(np.abs(rgb-background), axis=2)
    mask = np.uint8(np.clip((distance-2)*36,0,255))
    return Image.fromarray(mask), True


def bake_map(source, frame, kmp, start):
    alpha, photo = alpha_only(source)
    low, high = np.reshape(frame, (2, 2))
    scale = np.array(alpha.size)/(high-low)
    world_path, closed = route(kmp) if kmp else ([], False)
    path_px = (np.asarray(world_path).reshape(-1,2)-low)*scale
    flag_px = (np.asarray(start).reshape(-1,2)-low)*scale
    if photo and np.mean(np.asarray(alpha)>128)>.94 and len(path_px)>=2:
        # A photo that reaches all four edges offers no usable silhouette.
        # Use the actual route and its start-line road width for coverage.
        width = int(np.clip(np.linalg.norm(flag_px[1]-flag_px[0]),4,60)) if len(flag_px) else 5
        alpha = Image.new('L',alpha.size)
        points = [tuple(p) for p in path_px]
        if closed:
            points.append(points[0])
        ImageDraw.Draw(alpha).line(points,fill=255,width=width,joint='curve')
    box = alpha.getbbox()
    if box is None:
        raise ValueError(f'Blank map coverage in {source}')
    original = np.array(box[2:])-box[:2]
    # Authored art may use a square texture for a non-square world frame.
    # The minimap must preserve world X/Z scale after cropping that texture.
    extent = original/scale
    ratio = min(146/extent[0],146/extent[1])
    size = tuple(max(2, int(v*ratio+.5)) for v in extent)
    # Use an even raster size so the complete rectangular map shares an
    # exact vertical center with the left stack even at LCD resolution.
    size = (min(146, (size[0]+1)//2*2), min(146, (size[1]+1)//2*2))
    alpha = np.asarray(alpha.crop(box).resize(size,Image.Resampling.LANCZOS))
    multiplier=np.array(size)/original
    path_px=(path_px-box[:2])*multiplier
    flag_px=(flag_px-box[:2])*multiplier
    track = samples(path_px,closed,flag_px)
    y,x = np.nonzero(alpha)
    xtick = np.zeros(len(x),np.uint16)
    if len(track):
        # Every silhouette pixel joins the closest route sample, including
        # wide hallways and off-center lane art. No late reveal bucket.
        mx=(np.arange(size[0])[:,None]+.5-track[:,0])**2
        my=(np.arange(size[1])[:,None]+.5-track[:,1])**2
        for first in range(0,len(x),512):
            idx=slice(first,first+512)
            nearest=np.argmin(mx[x[idx]]+my[y[idx]],axis=1)
            xtick[idx]=(nearest*65534+(len(track)-1)//2)//(len(track)-1)
    order=np.argsort(xtick,kind='stable')
    records=np.zeros(len(x),dtype=[('x','u1'),('y','u1'),('alpha','u1'),('time','<u2')])
    records['x'],records['y'],records['alpha'],records['time']=x[order],y[order],alpha[y[order],x[order]],xtick[order]

    def quantize(points):
        return np.asarray(np.rint(np.clip(points,0,size)*Q),dtype='<u2').tobytes()

    if not len(flag_px):
        flag_px=np.zeros((2,2),np.float32)
    data=struct.pack('<BBHH',*size,len(records),len(track))+quantize(flag_px)+quantize(track)+records.tobytes()
    return data,dict(width=size[0],height=size[1],pixels=len(records),samples=len(track),closed=closed,
                     source=source.name,opaquePhoto=photo,worldExtent=extent.tolist(),
                     hasStart=not np.all(flag_px[0]==flag_px[1]),peakPhase=int(xtick.max(initial=0)))


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('output',type=Path)
    cli.add_argument('--receipt',type=Path,required=True)
    cli.add_argument('--course-assets',type=Path,action='append',default=[])
    cli.add_argument('--map-images',type=Path,action='append',default=[])
    cli.add_argument('--content', action='append', default=[])
    args=cli.parse_args()
    folder=args.output/'loading/rd'
    folder.mkdir(parents=True,exist_ok=True)
    rows=catalog('course_catalog.hpp','Courses[]={')
    authored=catalog('rd_authored_maps.hpp','RdAuthoredMaps[]={')
    photos=catalog('rd_map_assets.hpp','RdMapCourses[]={')
    assert len(rows)==len(authored)==len(photos)
    numbers=re.compile(r'(-?\d+(?:\.\d*)?(?:[eE][+-]?\d+)?)f')
    brackets=re.compile(r'\{([^{}]+)\}')
    search = [*args.map_images, *(ROOT / p for p in ('build/rd-pause-side-lines-20261128/textures',
        'build/rd-art-overview/textures','build/rd-maps/textures','build/race-maps/textures'))]
    camera_fixes = json.loads((ROOT/'project/rd-map-outline-fixes.json').read_text())['cameraKeys']
    camera_fixes = {'rd_' + key.replace(':','_') for key in camera_fixes}
    corrected = ROOT/'project/map-outline-fixes-20261106/textures'
    courses=[re.findall(r'"([^"]*)"',line) for line in rows]
    names=list(dict.fromkeys(row[4] for row in courses))
    ink=font_strings(FONT,names,full_ink=True)
    cup_cards={k:bitmap(resized(v,208,15)) for k,v in ink.items()}

    def one(i):
        name, archive, _, _, cup, key, *_=courses[i]
        assert Path(archive).stem==key
        images=(corrected,) if key in camera_fixes else search
        for row in (authored[i],photos[i]):
            keys=re.findall(r'"textures/([^"]+)\.t3x"',row)
            png=find_image(keys[-1]+'.png',images) if keys else None
            if png:
                frame=tuple(map(float,numbers.findall(row)[:4]))
                break
        else:
            raise ValueError(f'{i} {key} has no released map')
        start=[float(a) for pair in brackets.findall(photos[i])[-2:] for a in numbers.findall(pair)]
        roots=(ROOT/'assets/courses',*args.course_assets)
        kmp_path=next((root/key/'course.kmp' for root in roots if (root/key/'course.kmp').is_file()),None)
        data, stats=bake_map(png,frame,kmp_path.read_bytes() if kmp_path else None,
                             start if len(start)==4 else [])
        assert stats['pixels']>0 and stats['peakPhase']<65535
        if not key.startswith('rd_bt_'):
            assert stats['samples']==ROWS and stats['hasStart'], (key, kmp_path, stats)
        (folder/f'{key}.bin').write_bytes(b'RDC2'+cup_cards[cup]+data)
        return dict(index=i,key=key,name=name,cup=cup,**stats)

    indices=[i for i,row in enumerate(courses) if not args.content or row[5] in args.content]
    if args.content and {courses[i][5] for i in indices}!=set(args.content):
        cli.error('Unknown course content key')
    with ThreadPoolExecutor(max_workers=6) as pool:
        receipts=list(pool.map(one,indices))
    args.receipt.write_text(json.dumps(receipts,ensure_ascii=False,indent=2)+'\n')
    print(len(receipts),'course-keyed maps,',sum(x['samples']>0 for x in receipts),'authored route traces')


if __name__=='__main__':
    main()
