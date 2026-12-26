#!/usr/bin/env python3
"""Compare real COLOR_ZERO materials against independent GX evaluation."""
import collections, json, subprocess, sys, tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'tools'))
from check_rd_tev_samples import check
with tempfile.TemporaryDirectory() as tmp:
 out=Path(tmp)/'candidates.json'
 subprocess.run(['node','tools/tests/rd_raster.mjs',str(out)],cwd=root,check=True)
 records=json.loads(out.read_text())
 assert len(records)==20, len(records)
 results=check(records,4096)
 print('statuses:',dict(collections.Counter(x['status'] for x in results)))
 print('maximum error:',max(x.get('maxError',0) for x in results))
 assert all(x['status']=='arithmetic-pass' for x in results), results
