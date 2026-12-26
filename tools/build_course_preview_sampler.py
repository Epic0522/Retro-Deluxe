#!/usr/bin/env python3
"""Build the scenery-only host sampler against the game's native object code."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import subprocess

ROOT=Path(__file__).resolve().parents[1]


def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--jobs',type=int,default=6);args=parser.parse_args()
    receipt=json.loads((ROOT/'build/rd-entry/compile-receipt.json').read_text())
    sources=[name for name in receipt['source_sha256']if name.startswith('vendor/kinoko/')]
    sources+=['src/cpu_ai.cpp','src/race_grid.cpp','src/race_intro.cpp','src/intro_clearance.cpp','src/course_object_kinds.cpp','src/course_object_movers.cpp','src/object_bank.cpp','src/race_items.cpp','src/item_native.cpp','src/item_world.cpp','src/shell_guidance.cpp','tools/preview-host/scene_objects.cpp','tools/course_preview_scene.cpp']
    work=ROOT/'build/course-preview-host';work.mkdir(exist_ok=True)
    flags=['-std=c++23','-O1','-DREVOLUTION','-include','algorithm','-include','bit','-fno-exceptions','-fno-rtti','-ffp-contract=off','-ffunction-sections','-fdata-sections','-Itools/preview-host','-Iinclude','-Ivendor/kinoko/include','-Ivendor/kinoko/source']
    headers=[p for folder in ['include','vendor/kinoko','tools/preview-host']for p in (ROOT/folder).rglob('*')if p.suffix in ['.h','.hh','.hpp','.inc']and not p.name.startswith('._')]
    signature=hashlib.sha256(b''.join(p.read_bytes()for p in sorted(headers))).digest()
    def compile(name):
        source=ROOT/name;output=work/(name.replace('/','_')+'.o');stamp=output.with_suffix('.sha256')
        digest=hashlib.sha256(signature+source.read_bytes()).hexdigest()
        if not output.exists()or not stamp.exists()or stamp.read_text()!=digest:
            result=subprocess.run(['clang++',*flags,'-c',name,'-o',str(output)],cwd=ROOT,capture_output=True,text=True)
            if result.returncode:raise RuntimeError(name+'\n'+result.stderr)
            stamp.write_text(digest)
        return str(output)
    with ThreadPoolExecutor(max_workers=args.jobs)as pool:objects=list(pool.map(compile,sources))
    import sys
    dead=['-Wl,-dead_strip']if sys.platform=='darwin'else['-Wl,--gc-sections']
    subprocess.run(['clang++',*dead,*objects,'-o',str(work/'preview-scene')],check=True)
    print('Built native scene and production object presenters',len(sources),'sources',work/'preview-scene')


if __name__=='__main__':main()
