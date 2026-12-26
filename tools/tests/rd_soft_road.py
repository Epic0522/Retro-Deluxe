"""Independent GX comparison for the two replacement Aurora road programs.

Run from the repository root with the map-python interpreter. Texture-coordinate
and indirect sampling comparisons remain separate from these colour fixtures.
"""
import json
from pathlib import Path
import subprocess
import sys

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from gx_tev_reference import evaluate_tev
from race_map_bake import shade_tev


def main():
    subprocess.run(['node', 'tools/tests/rd_soft_road.mjs'], cwd=ROOT, check=True)
    work = ROOT / 'build/dx-feedback-11'
    rows = json.loads((work / 'soft-road-candidates.json').read_text())
    results = []
    for row in rows:
        source = row['sourceMaterial']
        output = row['result']
        rng = np.random.default_rng(103)
        raster = rng.integers(0, 256, (16384, 4)) / 255
        textures = {i: rng.integers(0, 256, (16384, 4)) / 255 for i in range(3)}
        expected = evaluate_tev(source, textures, raster)
        remapped = raster.copy()
        if output.get('raster'):
            # Match actual vertex-byte rounding after the exporter's half remap.
            remapped[:, :3] = np.floor(raster[:, :3] * 255 * .5 + .5) / 255
        program = output['tevProgram']
        actual = shade_tev((program['bufferRgb'], program['bufferAlpha'], program['stages']),
                           remapped, textures[output['primaryMap']], textures[output['secondaryMap']])
        error = float(np.abs(expected - actual).max())
        assert error <= 3 / 255, (row['key'], error)
        results.append({'key': row['key'], 'samples': len(raster), 'maxError': error,
                        'indirectSampling': 'pending', 'actualExport': 'parent integration pending'})
    (work / 'soft-road-check.json').write_text(json.dumps(results, indent=2) + '\n')
    print(json.dumps(results, indent=2))


if __name__ == '__main__':
    main()
