#!/usr/bin/env python3
import json,subprocess,sys,tempfile
from pathlib import Path
import numpy as np
sys.path.insert(0,str(Path('tools').resolve()))
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev
with tempfile.TemporaryDirectory() as d:
 f=Path(d)/'records.json';subprocess.run(['node','tools/tests/rd_constant_tev.mjs',str(f)],check=True)
 records=json.loads(f.read_text());checked=0
 for r in records:
  c=r['result']
  if not c.get('program'):continue
  rng=np.random.default_rng(int(r['group'][:8],16)); n=65536
  raster=rng.integers(0,256,(n,4))/255.; maps={i:rng.integers(0,256,(n,4))/255. for i in range(8)}
  expected=evaluate_tev(r['sourceMaterial'],maps,raster)
  tex=[maps[b['map']] for b in c['bindings']];tex += [np.ones_like(raster)]*(2-len(tex))
  program=(c['bufferRgb'],c['bufferAlpha'],c['program'])
  ferr=float(np.max(np.abs(expected-shade_tev(program,raster,*tex))))
  berr=float(np.max(np.abs(expected-evaluate_pica(program,raster,*tex))))
  print(r['material'],r['group'],'float',ferr,'byte',berr)
  assert max(ferr,berr)<=3/255
  checked+=1
 assert checked>0
 print('PASS binary endpoint against independent GX and byte models')
