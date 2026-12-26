#!/usr/bin/env python3
"""Make the 119:2 source-pinned projected rainbow colour without water lines."""
import argparse, hashlib, io, json
from pathlib import Path
from PIL import Image
from gclib.texture_utils import decode_image, ImageFormat, PaletteFormat

def make(source, output):
    root=Path(source); data=json.loads((root/'model.json').read_text())
    matches=[t for t in data['textures'] if t['name']=='T_Cnsw_38_RoadRainbow01_Alb']
    if len(matches)!=1: raise ValueError('Expected exactly one source albedo')
    t=matches[0]; raw=(root/(t['file']+'.bin')).read_bytes()
    if (t['width'],t['height'],t['format'],hashlib.sha256(raw).hexdigest())!=(256,64,14,'74c3e2f2c9dead0496735f8c2f053337ae021e173b5d1a2c2362020130dfe295'):
        raise ValueError('119:2 projected albedo source pin mismatch')
    im=decode_image(io.BytesIO(raw),io.BytesIO(),ImageFormat(14),PaletteFormat(0),0,256,64).convert('RGBA')
    # The authored rainbow runs horizontally; average along vertical bands.
    # This preserves each band's mean RGB/alpha and removes the water web.
    im.resize((256,1),Image.Resampling.BOX).resize((256,64),Image.Resampling.NEAREST).save(output)
    print(hashlib.sha256(Path(output).read_bytes()).hexdigest(),output)
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('source');p.add_argument('output');a=p.parse_args();make(a.source,a.output)
