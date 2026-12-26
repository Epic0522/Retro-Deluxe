#!/usr/bin/env python3
"""Actual CLR source vs independent GX/float/byte after sampling, not visual acceptance."""
import json,subprocess,sys,tempfile
from copy import deepcopy
from pathlib import Path
import numpy as np
sys.path.insert(0,str(Path('tools').resolve()))
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev
with tempfile.TemporaryDirectory() as d:
 f=Path(d)/'samples.json';subprocess.run(['node','tools/tests/rd_clr_alpha_endpoint.mjs',str(f)],check=True)
 rows=json.loads(f.read_text());rng=np.random.default_rng(2026);n=65536
 raster=rng.integers(0,256,(n,4))/255.;maps={i:rng.integers(0,256,(n,4))/255. for i in range(8)}
 maximum=0
 for row in rows:
  mat=row['material'];c=row['compiled'];tex=[maps[b['map']] for b in c['bindings']];tex += [np.ones_like(raster)]*(2-len(tex))
  for tick in [-1,0,1,50]:
   source=deepcopy(mat);stages=deepcopy(c['program'])
   if tick>=0:
    source['colorRegisters'][1]['a']=({0:0,1:1/255,50:1}[tick] if row.get('dynamic') else 1)
    if c.get('colorTrack'):
     track=c['colorTrack'];stages[track['stage']][5]=track['samples'][tick]
   expected=evaluate_tev(source,maps,raster);program=(c['bufferRgb'],c['bufferAlpha'],stages)
   fe=float(np.abs(expected-shade_tev(program,raster,*tex)).max());be=float(np.abs(expected-evaluate_pica(program,raster,*tex)).max())
   assert max(fe,be)<=5/255,(mat['name'],mat['colorRegisters'][1]['a'],tick,fe,be)
   maximum=max(maximum,fe,be);print(mat['name'],'base',mat['colorRegisters'][1]['a'],'tick',tick,'float',fe,'byte',be)
 print('PASS GX, float, byte; -1=no clip, frames 0/1/50; maximum',maximum)
