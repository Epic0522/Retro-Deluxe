#!/usr/bin/env python3
import json, subprocess,sys,tempfile
from pathlib import Path
import numpy as np
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev
with tempfile.TemporaryDirectory() as d:
 out=Path(d)/'rows.json';subprocess.run(['node','tools/tests/rd_light_texture.mjs',str(out)],cwd=root,check=True);rows=json.loads(out.read_text());assert rows
 maxima=[0.,0.]; old_alpha_mismatch=0
 for row in rows:
  rng=np.random.default_rng(int(row['group'][:8],16));ras=rng.integers(0,256,(4096,4))/255.; maps={i:rng.integers(0,256,(4096,4))/255. for i in range(8)}
  expected=evaluate_tev(row['sourceMaterial'],maps,ras);r=row['result'];surface=maps[r['surface']['map']];lm=maps[r['generated']['map']];program=(0,0,r['program']);unused=maps[r['generated0']['map']] if 'generated0' in r else np.ones_like(ras)
  old=[list(x) for x in r['program']];old[-1][1]=3 # renderer_retail.cpp overwrites final alpha with surface
  fogcolor=0x80402010; fogstage=[15|(14<<4)|(14<<8),15,2<<8,4,0,fogcolor,0,0]
  fogged=shade_tev((0,0,r['program']+[[15,15,0,0,0,0,0,0]]*(5-len(r['program']))+[fogstage]),ras,surface,unused,lm)
  clear=shade_tev(program,ras,surface,unused,lm); rgb=np.array([16,32,64])/255.; want=clear[:,:3]*(128/255)+rgb*(127/255)
  assert np.allclose(fogged[:,:3],want) and np.allclose(fogged[:,3],clear[:,3])
  old_alpha_mismatch += float(np.abs(expected-evaluate_pica((0,0,old),ras,surface,unused,lm)).max())>3/255
  for i,f in enumerate((shade_tev,evaluate_pica)):
   err=float(np.abs(expected-f(program,ras,surface,unused,lm)).max());maxima[i]=max(maxima[i],err);assert err<=3/255,(row['material'],i,err)
 assert old_alpha_mismatch>0, old_alpha_mismatch
 print('existing renderer alpha differs in',old_alpha_mismatch,'groups')
 print('passed',len(rows),'groups, float/byte maximum',maxima)
