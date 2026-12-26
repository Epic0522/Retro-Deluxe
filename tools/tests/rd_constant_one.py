#!/usr/bin/env python3
"""Compare KONST source groups and synthetic ONE/binary KONST cases; arithmetic only, not coordinates or scenes."""
import json, subprocess, sys, tempfile
from pathlib import Path
import numpy as np
sys.path.insert(0,str(Path('tools').resolve()))
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev
with tempfile.TemporaryDirectory() as d:
 f=Path(d)/'records.json'
 subprocess.run(['node','tools/tests/rd_constant_one.mjs',str(f)],check=True)
 rows=json.loads(f.read_text()); passed=0; failures=[]; rejected=[]; opt_pass=0; opt_diff=[]
 for r in rows:
  c=r['result']
  if not c.get('program'):
   rejected.append((r['group'],r['material'],c.get('reason')));c=r['optin']
   assert c.get('program') and c.get('quantizedEndpointApproximation')
  n=65536;rng=np.random.default_rng(int(r['group'][:8],16))
  raster=rng.integers(0,256,(n,4))/255.;maps={i:rng.integers(0,256,(n,4))/255. for i in range(8)}
  raster[:2]=[[0,0,0,0],[1,1,1,1]]
  expected=evaluate_tev(r['sourceMaterial'],maps,raster)
  tex=[maps[b['map']] for b in c['bindings']];tex += [np.ones_like(raster)]*(2-len(tex))
  program=(c['bufferRgb'],c['bufferAlpha'],c['program'])
  ferr=float(np.max(np.abs(expected-shade_tev(program,raster,*tex))))
  berr=float(np.max(np.abs(expected-evaluate_pica(program,raster,*tex))))
  print(r['group'],r['material'],'float',ferr,'byte',berr,flush=True)
  if r.get('synthetic'):
   if max(ferr,berr)<=3/255:passed+=1
   else:failures.append((r['group'],r['material'],ferr,berr))
  elif max(ferr,berr)<=3/255:opt_pass+=1
  else:opt_diff.append((r['group'],r['material'],ferr,berr))
 print('candidates',len(rows),'both-pass',passed,'rejected',len(rejected),'not-pass',len(failures),flush=True)
 print('opt-in within threshold',opt_pass,'over threshold',len(opt_diff),flush=True)
 for row in opt_diff:print('OPT-IN DIFFERENCE',*row,flush=True)
 assert passed==5 and len(rejected)==25 and all(r[2]=='first endpoint is not binary' for r in rejected)
 assert opt_pass==8 and len(opt_diff)==17
 for failure in failures:print('NOT-PASS',*failure,flush=True)
 if failures:sys.exit(1)
