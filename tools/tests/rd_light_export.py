"""Compare a real generated-light GMDL against independent source arithmetic."""
import json
from pathlib import Path
import sys
import numpy as np
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from race_map_bake import Part, course_path, shade_tev
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica

part = Part(course_path('models/rd_dx_53_0_000.gmdl'))
data = json.loads((ROOT/'build/rd-courses/rd_dx_53_0/course/model.json').read_text())
cursor = 0
checked = 0
for shape in [shape for model in data['models'] for shape in model['shapes']]:
    start = cursor
    cursor += len(shape['vertices'])
    if shape['material'] != 'black_streetlight':continue
    index = next(i for i, sub in enumerate(part.submeshes) if sub[0] <= start and cursor <= sub[0]+sub[1])
    sub = part.submeshes[index]
    assert part.reflections[index][0] == 35 and ((sub[11]>>2)&3) == 2
    assert sub[2] >= 0 and sub[4] == -1
    program = part.tev_programs[index]
    assert program is not None
    source = shape['sourceMaterial']
    rng = np.random.default_rng(35)
    raster = rng.integers(0,256,(4096,4))/255
    maps = {i:rng.integers(0,256,(4096,4))/255 for i in range(8)}
    expected = evaluate_tev(source,maps,raster)
    a,b = source['gxMaterial']['tevStages']
    textures = [maps[a['texMap']],np.ones_like(raster),maps[b['texMap']]]
    for evaluate in (shade_tev,evaluate_pica):
        assert np.abs(expected-evaluate(program,raster,*textures)).max() <= 3/255
    checked += 1
assert checked == 1
print('PASS actual generated-light GMDL, runtime-unit metadata and 4096 dual-model samples')
