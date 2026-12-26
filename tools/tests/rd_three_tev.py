#!/usr/bin/env python3
import json,sys
from pathlib import Path
import numpy as np
sys.path.insert(0,str(Path('tools').resolve()))
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev
rows=json.loads(Path('build/dx-feedback-11/tev-phase10-three-compiled.json').read_text())
for r in rows:
 c=r['result']
 if 'thirdCoordSource' not in c:continue
 bindings=c['bindings'];assert len(bindings)==3 and bindings[2]['coord']==bindings[c['thirdCoordSource']]['coord']
 rng=np.random.default_rng(int(r['group'][:8],16));n=4096;raster=rng.integers(0,256,(n,4))/255;maps={i:rng.integers(0,256,(n,4))/255 for i in range(8)}
 expected=evaluate_tev(r['sourceMaterial'],maps,raster);tex=[maps[b['map']] for b in bindings];program=(c['bufferRgb'],c['bufferAlpha'],c['program'])
 f=float(np.max(np.abs(expected-shade_tev(program,raster,*tex))));b=float(np.max(np.abs(expected-evaluate_pica(program,raster,*tex))))
 print(r['material'],r['group'],bindings,'float',f,'byte',b,'both-pass',max(f,b)<=3/255)
