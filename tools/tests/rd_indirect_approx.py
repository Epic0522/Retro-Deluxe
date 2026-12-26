#!/usr/bin/env python3
"""Same-sample arithmetic only; deliberately does not measure lost distortion."""
import json,subprocess,sys,tempfile,collections
from pathlib import Path
import numpy as np
sys.path.insert(0,str(Path('tools').resolve()))
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev
with tempfile.TemporaryDirectory() as d:
 f=Path(d)/'rows.json';subprocess.run(['node','tools/tests/rd_indirect_approx.mjs',str(f)],check=True)
 rows=json.loads(f.read_text()); result=[]
 for r in rows:
  c=r['result']; item={k:r[k] for k in ('group','source','material','courses')};item['compiled']=bool(c.get('program'))
  if item['compiled']:
   rng=np.random.default_rng(int(r['group'][:8],16));n=1024;raster=rng.integers(0,256,(n,4))/255; maps={i:rng.integers(0,256,(n,4))/255 for i in range(8)}
   try:
    expected=evaluate_tev(r['sourceMaterial'],maps,raster);tex=[maps[b['map']] if 'map' in b else np.ones_like(raster) for b in c['bindings']];tex += [np.ones_like(raster)]*(3-len(tex));prog=(c['bufferRgb'],c['bufferAlpha'],c['program'])
    item.update(floatError=float(np.abs(expected-shade_tev(prog,raster,*tex)).max()),byteError=float(np.abs(expected-evaluate_pica(prog,raster,*tex)).max()),approximation=c['approximation'],bindings=c['bindings'],projection=c.get('projection',False),environmentIndex=c.get('environmentIndex'),thirdCoordSource=c.get('thirdCoordSource'))
   except (ValueError,KeyError,IndexError) as e:item['error']=str(e)
  else:item['reason']=c.get('reason')
  result.append(item)
 compiled=[r for r in result if r['compiled']];both=[r for r in compiled if 'error' not in r and max(r['floatError'],r['byteError'])<=3/255];courses=sorted({c for r in compiled for c in r['courses']})
 report=dict(scope='same supplied samples only; omitted displacement severity and original rendering unverified',candidates=len(result),compiled=len(compiled),bothWithin3_255=len(both),arithmeticNotBothWithin=len(compiled)-len(both),courses=courses,reasons=dict(collections.Counter(r['reason'] for r in result if not r['compiled'])),groups=result)
 Path('build/dx-feedback-11/indirect-approx-diagnostic.json').write_text(json.dumps(report,indent=2)+'\n')
 print('compiled',len(compiled),'both arithmetic within tolerance',len(both),'remaining',len(compiled)-len(both),'course versions',len(courses),'reasons',report['reasons'])
