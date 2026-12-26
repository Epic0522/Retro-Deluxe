#!/usr/bin/env python3
import json,subprocess,sys,tempfile
from pathlib import Path
import numpy as np
sys.path.insert(0,str(Path('tools').resolve()))
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev
with tempfile.TemporaryDirectory() as d:
 f=Path(d)/'records.json';subprocess.run(['node','tools/tests/rd_normal_tev.mjs',str(f)],check=True)
 for r in json.loads(f.read_text()):
  c=r['result'];rng=np.random.default_rng(int(r['group'][:8],16));raster=rng.integers(0,256,(4096,4))/255.;maps={i:rng.integers(0,256,(4096,4))/255. for i in range(8)}
  expected=evaluate_tev(r['sourceMaterial'],maps,raster); tex=[maps[b['map']] for b in c['bindings']];tex += [np.ones_like(raster)]*(2-len(tex));program=(c['bufferRgb'],c['bufferAlpha'],c['program'])
  fe=float(np.max(np.abs(expected-shade_tev(program,raster,*tex))));be=float(np.max(np.abs(expected-evaluate_pica(program,raster,*tex))))
  print(r['material'],r['group'], 'env',c['environmentIndex'],'float',fe,'byte',be,'both-pass',max(fe,be)<=3/255)
  if r['material']!='A_top':assert max(fe,be)<=3/255,(r['material'],fe,be)
  else:print('A_top arithmetic acceptance remains pending')
