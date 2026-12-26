"""Synthetic consumed-CLR regression using real source colour keyframes."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from copy import deepcopy
import numpy as np
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev

with tempfile.TemporaryDirectory() as directory:
    output = Path(directory) / 'animated.json'
    subprocess.run(['node', 'tools/tests/rd_animated_tev.mjs', str(output)], cwd=ROOT, check=True)
    fixture = json.loads(output.read_text())
    compiled = fixture['compiled']
    track = compiled['colorTrack']
    rng = np.random.default_rng(53)
    raster = rng.integers(0, 256, (2048, 4)) / 255
    maps = {i: rng.integers(0, 256, (2048, 4)) / 255 for i in range(8)}
    textures = [maps[b['map']] for b in compiled['bindings']]
    textures += [np.ones_like(raster)] * (2 - len(textures))
    maximum = 0
    for tick in list(range(60)) + [60, 61, 119]:
        source = deepcopy(fixture['material'])
        color = fixture['authoredFrames'][tick % 60]
        source['colorRegisters'][1] = dict(zip('rgba', [(color >> shift & 255) / 255 for shift in (24, 16, 8, 0)]))
        program = deepcopy(compiled['program'])
        program[track['stage']][5] = track['samples'][tick % 60]
        expected = evaluate_tev(source, maps, raster)
        serialized = (compiled['bufferRgb'], compiled['bufferAlpha'], program)
        error = max(float(np.abs(expected - shade_tev(serialized, raster, *textures)).max()),
                    float(np.abs(expected - evaluate_pica(serialized, raster, *textures)).max()))
        assert error <= 3/255, (tick, error)
        maximum = max(maximum, error)
    print('PASS synthetic consumed CLR0, 63 frame/loop samples, dual-model max error', maximum)
