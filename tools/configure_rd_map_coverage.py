#!/usr/bin/env python3
"""Derive visible authored-route coverage from existing alpha; no pixel edits."""
from pathlib import Path
import json, hashlib, re
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]

def main():
    header=(ROOT/'include/mkw/rd_authored_maps.hpp').read_text()
    block=header.split('inline constexpr RdAuthoredMap RdAuthoredMaps[]={',1)[1].split('};',1)[0]
    rows=[line.rstrip(',') for line in block.strip().splitlines()]
    fixes=ROOT/'project/map-outline-fixes-20261106/bindings.json'
    replacements={r['texture']:r for r in json.loads(fixes.read_text())['maps']} if fixes.exists() else {}
    results=[];values=[]
    for index,row in enumerate(rows):
        path=re.search(r'"([^"]+)"',row)
        if path is None:values.append('{}');continue
        if path[1] in replacements:
            r=replacements[path[1]];box=r['coverage']
            values.append(r['coverageRow'])
            results.append(dict(index=index,texture=path[1],coverage=box,sourcePngSHA256=r['png_sha256']))
            continue
        png=ROOT/'build/rd-art-overview'/Path(path[1]).with_suffix('.png')
        with Image.open(png) as image:
            alpha=image.convert('RGBA').getchannel('A')
            # Reject antialias ringing, but include the authored outside
            # stroke and every isolated piece of the actual route.
            bounds=alpha.point(lambda x:255 if x>=32 else 0).getbbox()
            assert bounds,index
            x0,y0,x1,y1=bounds;w,h=image.size
            box=[max(0,x0-1)/w,max(0,y0-1)/h,min(w,x1+1)/w,min(h,y1+1)/h]
        values.append('{'+','.join(f'{x:.9f}f' for x in box)+'}')
        results.append(dict(index=index,texture=path[1],coverage=box,sourcePngSHA256=hashlib.sha256(png.read_bytes()).hexdigest()))
    catalog=json.loads((ROOT/'project/deluxe-official-catalog.json').read_text())
    expected=sum(len(c['entries'])for c in catalog['categories'])
    assert len(values)==expected
    out=ROOT/'include/mkw/rd_map_coverage.hpp'
    out.write_text('#pragma once\n#include <mkw/map_framing.hpp>\nnamespace mkw {\n// Existing route alpha, including outside stroke; no textures altered.\ninline constexpr MapCoverage RdMapCoverage[]={\n'+',\n'.join(values)+'\n};\n}\n')
    work=ROOT/'build/rd-feedback-screens-water-map-20261106';work.mkdir(exist_ok=True)
    (work/'map-coverage.json').write_text(json.dumps(dict(entries=expected,authored=len(results),alphaThreshold=32,pixelPadding=1,texturesAltered=False,rows=results),indent=2)+'\n')
    print('PASS visible route coverage',len(results),'maps; original pixels unchanged')
if __name__=='__main__':main()
