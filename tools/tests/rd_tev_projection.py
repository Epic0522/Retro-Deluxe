"""Real GX projection chains, GPU sampler ordering and unsupported variants."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import numpy as np
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from check_rd_tev_samples import check
from race_map_bake import Part, course_path


def main():
    base = ROOT / 'build/dx-feedback-11'
    rows = json.loads((base / 'tev-phase8-projection-compiled.json').read_text())
    cases = [row for row in rows if row['result'].get('projection')]
    assert len(cases) == 17
    results = check(cases, samples=4096)
    assert all(row['status'] == 'arithmetic-pass' for row in results), results
    for row in cases:
        first = row['result']['bindings'][0]
        source = row['sourceMaterial']
        assert source['gxMaterial']['texGens'][first['coord']]['source'] == 0
        assert source['texSrts'][first['coord']]['mapMode'] == 2
    with tempfile.TemporaryDirectory() as directory:
        bundle = Path(directory) / 'compiler.mjs'
        subprocess.run(['node_modules/.bin/esbuild', 'tools/gx_tev.ts', '--bundle',
                        '--platform=node', '--format=esm', '--outfile=' + str(bundle)],
                       cwd=ROOT, check=True, capture_output=True)
        script = '''
import fs from 'node:fs';
const {compileTev}=await import(process.argv[1]);
const material=JSON.parse(fs.readFileSync(0,'utf8'));
const projection=material.gxMaterial.texGens.findIndex(g=>g.source===0);
material.texSrts[projection].refCamera=1;
if(compileTev(material).program)throw Error('Accepted unimplemented source camera');
material.texSrts[projection].refCamera=0;
material.texSrts[projection].effectMtx[12]=.5;
if(compileTev(material).program)throw Error('Ignored projection effect matrix');
'''
        subprocess.run(['node', '--input-type=module', '-e', script, bundle.as_uri()],
                       input=json.dumps(cases[0]['sourceMaterial']), text=True, check=True)
    exported = []
    for key, wanted in [('rd_bt_18_0', 'ds_glass'), ('rd_bt_32_0', 'keshiki_m')]:
        folder = ROOT / 'build/rd-courses' / key / 'course'
        data = json.loads((folder / 'model.json').read_text())
        shapes = [shape for model in data['models'] for shape in model['shapes']]
        part = Part(course_path('models/' + key + '_000.gmdl'))
        for index, shape in enumerate(shapes):
            if shape['material'] != wanted:
                continue
            assert part.tev_programs[index] is not None
            assert part.reflections[index][0] == 34
            projected = shape['sourceMaterial']['texSrts'][1 if wanted == 'ds_glass' else 0]['srtMtx']
            expected = [projected[str(i)] if isinstance(projected, dict) else projected[i] for i in (0, 4, 12, 1, 5, 13)]
            np.testing.assert_allclose(part.reflections[index][3:], expected, atol=1e-7)
            exported.append(dict(course=key, material=wanted, mode=34))
    assert len(exported) == 2
    (base / 'projection-check.json').write_text(json.dumps(dict(samples=4096, groups=len(results),
        actualExports=exported, coordinateSceneAcceptance='pending'), indent=2) + '\n')
    print('PASS', len(results), 'source projection chains and', len(exported), 'actual GMDL projection bindings')


if __name__ == '__main__':
    main()
