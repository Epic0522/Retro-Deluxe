#!/usr/bin/env python3
"""Independent color/alpha arithmetic comparison; no scene or target acceptance."""
import json,subprocess,sys,tempfile
from pathlib import Path
import numpy as np
sys.path.insert(0,str(Path('tools').resolve()))
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev
with tempfile.TemporaryDirectory() as d:
 f=Path(d)/'records.json';subprocess.run(['node','tools/tests/rd_reg_endpoint_approx.mjs',str(f)],check=True)
 rows=json.loads(f.read_text()); counts={'within':0,'difference':0,'unsupported':0}
 for r in rows:
  assert not r['strict'].get('program')
  c=r['result']
  if not c.get('program'):
   counts['unsupported']+=1;print('UNSUPPORTED',r['group'],r['material'],c.get('reason'));continue
  assert c.get('quantizedEndpointApproximation')
  n=65536;rng=np.random.default_rng(int(r['group'][:8],16));raster=rng.integers(0,256,(n,4))/255.;maps={i:rng.integers(0,256,(n,4))/255. for i in range(8)}
  raster[:2]=[[0,0,0,0],[1,1,1,1]];expected=evaluate_tev(r['sourceMaterial'],maps,raster)
  tex=[maps[b['map']] for b in c['bindings']];tex += [np.ones_like(raster)]*(2-len(tex));p=(c['bufferRgb'],c['bufferAlpha'],c['program'])
  fe=float(np.max(np.abs(expected-shade_tev(p,raster,*tex))));be=float(np.max(np.abs(expected-evaluate_pica(p,raster,*tex))))
  assert max(fe,be)<=5/255, (r['group'],fe,be)
  status='within' if max(fe,be)<=3/255 else 'difference';counts[status]+=1
  print(status,r['group'],r['material'],r['shape'],'float',fe,'byte',be,flush=True)
 print('SUMMARY',counts,flush=True)
 assert counts=={'within':28,'difference':1,'unsupported':1}
