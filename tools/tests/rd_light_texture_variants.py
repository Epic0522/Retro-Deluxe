#!/usr/bin/env python3
"""Independent GX, float and byte checks for the current light variants."""
import json, subprocess, sys, tempfile
from pathlib import Path
import numpy as np
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev
with tempfile.TemporaryDirectory(prefix='rd-light-check-') as tmp:
    path=Path(tmp)/'rows.json';subprocess.run(['node','tools/tests/rd_light_texture_variants.mjs',str(path)],cwd=root,check=True)
    rows=json.loads(path.read_text());assert rows
    for row in rows:
        rng=np.random.default_rng(int(row['group'][:8],16));n=65536
        ras=rng.integers(0,256,(n,4))/255.;maps={i:rng.integers(0,256,(n,4))/255. for i in range(8)}
        for i,x in enumerate((0,1,254,255)):
            ras[i,:]=x/255.
            for t in maps.values():t[i,:]=x/255.
        source=row['sourceMaterial'];result=row['result'];surface=maps[result['surface']['map']];lm0=maps[result['generated0']['map']];lm1=maps[result['generated']['map']];program=(0,0,result['program'])
        reference=evaluate_tev(source,maps,ras);floating=shade_tev(program,ras,surface,lm0,lm1);byte=evaluate_pica(program,ras,surface,lm0,lm1)
        ef=float(np.abs(reference-floating).max());eb=float(np.abs(reference-byte).max());assert ef<=3/255 and eb<=3/255,(row['group'],ef,eb)
        assert np.array_equal(np.rint(reference[:,3]*255),np.rint(floating[:,3]*255));assert np.array_equal(np.rint(reference[:,3]*255),np.rint(byte[:,3]*255))
        print('PASS',row['group'],row['material'],'float',ef,'byte',eb,'samples',n,flush=True)
