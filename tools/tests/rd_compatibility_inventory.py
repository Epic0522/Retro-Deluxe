"""Check material grouping and the inventory's pending/review semantics."""
import json
import sys
import tempfile
from copy import deepcopy
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from audit_rd_compatibility import exported_materials

with tempfile.TemporaryDirectory() as directory:
    folder = Path(directory)
    stage = dict(colorInA=8, colorInB=15, colorInC=15, colorInD=15,
                 alphaInA=4, alphaInB=7, alphaInC=7, alphaInD=7, texMap=0)
    shape = dict(name='road_mesh', material='road', primaryMap=0, secondaryMap=-1,
                 texture=0, secondary=-1, sourceMaterial=dict(
                     samplers=[dict(name='missing_road', wrapS=1, wrapT=1)],
                     gxMaterial=dict(name='road', tevStages=[stage])))
    data = dict(textures=[], models=[dict(name='course', shapes=[shape])],
                limitations=['Fallback material: road'])
    path = folder / 'model.json'
    path.write_text(json.dumps(data))
    first = exported_materials(folder)[0]
    assert first['missingSourceTextures'] == ['missing_road']
    assert first['warnings'] == ['Fallback material: road']
    changed = deepcopy(data)
    changed['models'][0]['shapes'][0]['material'] = 'renamed_road'
    changed['models'][0]['shapes'][0]['sourceMaterial']['gxMaterial']['name'] = 'renamed_road'
    path.write_text(json.dumps(changed))
    assert exported_materials(folder)[0]['group'] == first['group']
    changed['models'][0]['shapes'][0]['sourceMaterial']['gxMaterial']['tevStages'][0]['colorOp'] = 1
    path.write_text(json.dumps(changed))
    assert exported_materials(folder)[0]['group'] != first['group']
    for key, value in (
            ('colorConstants', [dict(r=.5, g=1, b=1, a=1)]),
            ('colorRegisters', [dict(r=1, g=0, b=0, a=1)]),
            ('texSrts', [dict(mapMode=2, srtMtx=[1, 0, 0])]),
            ('indTexMatrices', [[1, 0, 0, 0, 1, 0]])):
        changed = deepcopy(data)
        changed['models'][0]['shapes'][0]['sourceMaterial'][key] = value
        path.write_text(json.dumps(changed))
        assert exported_materials(folder)[0]['group'] != first['group'], key
    changed = deepcopy(data)
    changed['models'][0]['shapes'][0]['sourceMaterial']['samplers'][0]['name'] = 'lm_0'
    path.write_text(json.dumps(changed))
    assert exported_materials(folder)[0]['group'] != first['group']
    data['textures'] = [dict(name='missing_road')]
    path.write_text(json.dumps(data))
    assert exported_materials(folder)[0]['missingSourceTextures'] == []
print('PASS grouping ignores material identifiers, distinguishes GX operations and records missing textures/fallbacks')
