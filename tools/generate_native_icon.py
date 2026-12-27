#!/usr/bin/env python3
"""Generate native Mii icon geometry from the pinned CFL Tool model."""
import argparse
import hashlib
import json
import struct
from pathlib import Path

from course_catalog import ROOT


def read_icon_body(directory):
    dependency = json.loads((ROOT / 'dependencies.json').read_text(encoding='utf-8'))['cfl_tool']
    folder = directory if directory is not None else ROOT / dependency['path']
    path = folder / 'data' / 'IconBody.iqm'
    if not path.is_file():
        raise SystemExit(f'Missing {path}. Use --cfl-tool DIR to select the CFL Tool snapshot.')
    data = path.read_bytes()
    expected = dependency['icon_body_sha256']
    actual = hashlib.sha256(data).hexdigest()
    if actual != expected:
        raise SystemExit(f'{path}: SHA-256 mismatch (expected {expected}, got {actual})')
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cfl-tool', type=Path, metavar='DIR',
                        help='Checkout or extracted snapshot containing data/IconBody.iqm '
                             '(default: vendor/cfl-tool)')
    b = read_icon_body(parser.parse_args().cfl_tool)
    if b[:16]!=b'INTERQUAKEMODEL\0':raise ValueError('Not IQM')
    h=struct.unpack_from('<27I',b,16);text=b[h[4]:h[4]+h[3]];attrs={}
    for i in range(h[7]):
        kind,flags,fmt,size,off=struct.unpack_from('<5I',b,h[9]+20*i)
        if kind in (0,2):
            if (fmt,size)!=(7,3):raise ValueError('Unsupported icon attribute')
            attrs[kind]=[struct.unpack_from('<3f',b,off+12*j) for j in range(h[8])]
    indices=struct.unpack_from('<'+str(h[10]*3)+'I',b,h[11]);neck=None
    for i in range(h[13]):
        off=h[14]+i*48;name=struct.unpack_from('<I',b,off)[0]
        if text[name:].split(b'\0')[0]==b'head':neck=struct.unpack_from('<f',b,off+12)[0]
    if neck is None or max(indices)>=256:raise ValueError('Unexpected icon topology')
    f=lambda x:repr(x)+'f'
    rows=['{'+','.join('{'+','.join(map(f,attrs[k][i]))+'}' for k in (0,2))+',{0,0}}' for i in range(h[8])]
    s='#pragma once\nnamespace mkw {\nstruct NativeMiiIconVertex {float position[3],normal[3],uv[2];};\ninline constexpr NativeMiiIconVertex NativeMiiIconBody[]={\n'+',\n'.join(rows)+'\n};\ninline constexpr unsigned char NativeMiiIconBodyIndices[]={'+','.join(map(str,indices))+'};\ninline constexpr float NativeMiiIconNeckY='+f(neck)+';\n}\n'
    (ROOT/'include/mkw/native_mii_icon_body.hpp').write_text(s)


if __name__ == '__main__':
    main()
