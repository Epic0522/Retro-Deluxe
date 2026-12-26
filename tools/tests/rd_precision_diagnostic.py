#!/usr/bin/env python3
"""Keep floating and byte-model evidence separate for amplified chains."""
import json,sys
from pathlib import Path
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev
records=json.loads(Path('build/dx-feedback-11/tev-phase7-final-compiled.json').read_text())
for prefix in ('41bc2e48','e0d5c32f'):
 row=next(x for x in records if x['group'].startswith(prefix)); mat=row['sourceMaterial']; c=row['result']
 rng=np.random.default_rng(123); raster=rng.integers(0,256,(65536,4))/255
 textures={i:rng.integers(0,256,(65536,4))/255 for i in range(8)}
 expected=evaluate_tev(mat,textures,raster); bound=[textures[x['map']] for x in c['bindings']]
 program=c['bufferRgb'],c['bufferAlpha'],c['program']
 errors=[float(np.abs(expected-f(program,raster,*bound)).max()) for f in (shade_tev,evaluate_pica)]
 print(row['material'],'float, byte:',errors)
 assert all(x>3/255 for x in errors)
