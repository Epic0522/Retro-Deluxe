"""Check actual object TEV exports, including authored CLR0 loop samples."""
import json
from pathlib import Path
from copy import deepcopy
import sys
import numpy as np
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import Part, course_path, shade_tev


def main():
    base = ROOT / 'build/dx-feedback-11'
    results = []
    cases = [('rd_dx_42_0', 'penguin_s', 'mat_mouse'),
             ('rd_dx_53_1', 'pukupuku', 'mat_teresa_body'),
             ('rd_dx_43_0', 'boble', 'bobleKasa')]
    for key, resource, material_name in cases:
        receipt = json.loads((ROOT / 'build/rd-courses' / key / 'receipt.json').read_text())
        obj = next(row for row in receipt['objects'] if row['resource'] == resource and row['model'] == resource)
        mesh = obj['gmdl']
        production = ROOT / 'sd-card/3ds/rd-3ds/models' / (mesh.rsplit('_', 1)[0] + '-receipt.json')
        folder = Path(json.loads(production.read_text())['source'])
        shapes = [shape for model in json.loads((folder / 'model.json').read_text())['models'] for shape in model['shapes']]
        part = Part(course_path('models/' + mesh + '.gmdl'))
        for index, shape in enumerate(shapes):
            if shape['material'] != material_name:
                continue
            serialized = part.tev_programs[index]
            assert serialized is not None, (key, material_name)
            rng = np.random.default_rng(53)
            raster = rng.integers(0, 256, (2048, 4)) / 255
            maps = {i: rng.integers(0, 256, (2048, 4)) / 255 for i in range(8)}
            textures = [maps[shape['primaryMap']]]
            textures.append(maps[shape['secondaryMap']] if shape['secondaryMap'] >= 0 else np.ones_like(raster))
            frames = [0]
            clip = None
            if resource == 'pukupuku':
                clip = json.loads((base / 'pukupuku-clr-source.json').read_text())[0]
                assert clip['loopMode'] == 1 and clip['duration'] == 60
                # This source animates C1 while the TEV chain reads C0.
                # It must remain invariant across the unused source track.
                assert index not in part.tev_colors
                frames = list(range(60)) + [60, 61, 119]
            maximum = 0
            for frame in frames:
                source = deepcopy(shape['sourceMaterial'])
                program = deepcopy(serialized)
                if clip is not None:
                    authored = clip['matAnimations'][0]['clrAnimations'][5]
                    assert authored['mask'] == 0
                    color = int(authored['frames'][str(frame % 60)])
                    source['colorRegisters'][2] = dict(zip('rgba', [(color >> shift & 255) / 255 for shift in (24, 16, 8, 0)]))
                expected = evaluate_tev(source, maps, raster)
                floating = shade_tev(program, raster, *textures)
                byte = evaluate_pica(program, raster, *textures)
                error = max(float(np.abs(expected - floating).max()), float(np.abs(expected - byte).max()))
                assert error <= 3/255, (key, frame, error)
                maximum = max(maximum, error)
            results.append(dict(course=key, material=material_name, frames=len(frames),
                                samplesPerFrame=len(raster), maxError=maximum, targetAcceptance='pending'))
    assert len(results) == 3
    (base / 'object-tev-export-check.json').write_text(json.dumps(results, indent=2) + '\n')
    print(json.dumps(results, indent=2))


if __name__ == '__main__':
    main()
