"""Check actual cooked moon and replacement-road bindings against source GX."""
import json
from pathlib import Path
import sys
import numpy as np
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from gx_tev_reference import evaluate_tev
from race_map_bake import Part, course_path, shade_tev


def main():
    results = []
    for key in ['rd_dx_119_1', 'rd_dx_103_1', 'rd_dx_103_2']:
        if key == 'rd_dx_119_1':
            file = ROOT / 'build/rd-courses' / key / 'course/model.json'
            mesh = key + '_000'
            material = {'rd_moon.001', 'rd_saturn.001', 'rd_moon_side.001'}
        else:
            file = ROOT / 'build/object-exports' / key / 'aurora/aurora/model.json'
            receipt = json.loads((ROOT / 'build/rd-courses' / key / 'receipt.json').read_text())
            obj = next(obj for obj in receipt['objects'] if obj['resource'] == 'aurora')
            mesh = obj['gmdl']
            material = {'aurora'}
            assert bool(obj['srt']) and obj['bank'] != '-'
        data = json.loads(file.read_text())
        shapes = [shape for model in data['models'] for shape in model['shapes']]
        part = Part(course_path('models/' + mesh + '.gmdl'))
        assert len(shapes) == len(part.submeshes)
        for index, shape in enumerate(shapes):
            if shape['material'] not in material:
                continue
            program = part.tev_programs[index]
            assert program is not None
            rng = np.random.default_rng(119)
            raster = rng.integers(0, 256, (65536, 4)) / 255
            textures = {i: rng.integers(0, 256, (65536, 4)) / 255 for i in range(8)}
            if key != 'rd_dx_119_1':
                reflection_map = shape['sourceMaterial']['gxMaterial']['tevStages'][0]['texMap']
                textures[reflection_map] = np.zeros_like(raster)
            expected = evaluate_tev(shape['sourceMaterial'], textures, raster)
            primary, secondary = shape['primaryMap'], shape['secondaryMap']
            mode = part.reflections[index][0]
            port_raster = raster.copy()
            if key == 'rd_dx_119_1' and shape['material'] == 'rd_moon.001':
                assert mode == 33
                projected = shape['sourceMaterial']['gxMaterial']['tevStages'][0]['texMap']
                samples = [textures[projected], textures[primary], textures[secondary]]
            elif key == 'rd_dx_119_1':
                assert mode == 34
                samples = [textures[secondary], textures[primary]]
            else:
                assert mode == 0 and primary == 0 and secondary == -1
                assert shape['animationFrames'] == 200 and shape['uvLoop']
                if key.endswith('_2'):
                    port_raster[:, :3] = np.floor(raster[:, :3] * 255 * .5 + .5) / 255
                samples = [textures[primary], np.ones_like(raster)]
            actual = shade_tev(program, port_raster, *samples)
            error = float(np.abs(actual - expected).max())
            assert error <= 3 / 255, (key, error)
            results.append(dict(key=key, material=shape['material'], samples=len(raster),
                                maxError=error, reflection=mode,
                                indirectSampling='pending' if key == 'rd_dx_119_1' else 'reflection removed by requested policy',
                                targetAcceptance='pending'))
    assert len(results) == 5
    (ROOT / 'build/dx-feedback-11/material-export-check.json').write_text(json.dumps(results, indent=2) + '\n')
    print(json.dumps(results, indent=2))


if __name__ == '__main__':
    main()
