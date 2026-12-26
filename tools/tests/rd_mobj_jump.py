"""Probe the actual RD Original 3DS Rainbow Road cylinder and spatial queries.

Run from the repository root after preparing its native course and host-physics
cache. Changed collision sources are compiled again for this regression.
"""
from pathlib import Path
import subprocess
import sys

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import race_map_bake as rb


def main():
    work = ROOT / 'build/dx-feedback-11'
    work.mkdir(parents=True, exist_ok=True)
    a, b, c, kind, normal = rb.kcl_triangles(
        ROOT / 'assets/courses/rd_dx_119_1/M_obj_jump.kcl')
    centers = (a + b + c) / 3
    area = np.linalg.norm(np.cross(b - a, c - a), axis=1)
    indices = np.flatnonzero((normal[:, 1] > .8)
                            & np.isin(kind, list(rb.FLOOR_TYPES)) & (area > 100))
    indices = indices[np.argsort(centers[indices, 2])]
    assert len(indices) >= 32
    indices = indices[np.linspace(0, len(indices) - 1, min(96, len(indices)), dtype=int)]
    samples = work / 'cylinder-samples.txt'
    np.savetxt(samples, np.column_stack([centers[indices], normal[indices]]), fmt='%.7f')

    flags = ['-std=c++23', '-O1', '-DREVOLUTION', '-include', 'algorithm', '-include',
             'bit', '-fno-exceptions', '-fno-rtti', '-ffp-contract=off',
             '-ffunction-sections', '-fdata-sections', '-Iinclude',
             '-Ivendor/kinoko/include', '-Ivendor/kinoko/source']
    sources = [
        ('tools/tests/rd_mobj_jump.cpp', 'cylinder-test.o'),
        ('vendor/kinoko/source/game/field/ObjectDirector.cc', 'object-director.o'),
        ('vendor/kinoko/source/game/field/ObjColMgr.cc', 'object-collision.o'),
        ('vendor/kinoko/source/game/field/obj/ObjectKCL.cc', 'object-kcl.o'),
    ]
    for source, name in sources:
        subprocess.run(['clang++', *flags, '-c', source, '-o', str(work / name)],
                       cwd=ROOT, check=True)
    replaced = ('lap-rank.cpp.o', 'game_field_ObjectDirector.cc.o',
                'game_field_ObjColMgr.cc.o', 'game_field_obj_ObjectKCL.cc.o')
    objects = [str(path) for path in (ROOT / 'build/rd-full/host-physics').glob('*.o')
               if not path.name.endswith(replaced)]
    assert objects
    objects += [str(work / name) for _, name in sources]
    program = work / 'cylinder-test'
    subprocess.run(['clang++', '-Wl,-dead_strip', *objects, '-o', str(program)],
                   cwd=ROOT, check=True)
    subprocess.run([str(program), str(samples)], cwd=ROOT / 'sd-card/3ds/rd-3ds',
                   check=True)


if __name__ == '__main__':
    main()
