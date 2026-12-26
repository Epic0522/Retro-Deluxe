"""Check temporary mode36 exports and freshly cooked GMDL, not released assets."""
import json,sys
import numpy as np
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2];sys.path.insert(0,str(ROOT/'tools'))
from race_map_bake import Part
from gx_samplers import sampler
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev
base=Path(sys.argv[1]);results=[]
for content in ['rd_dx_119_0','rd_dx_135_0','rd_dx_135_1','rd_dx_137_0','rd_dx_140_0','rd_dx_49_0']:
 doc=json.loads((base/content/'model.json').read_text());shapes=[s for m in doc['models'] for s in m['shapes'] if (s.get('reflection') or {}).get('mode')==36];receipt=json.loads((base/'cooked'/content/'models'/(content+'-receipt.json')).read_text());names={x['source']:x['name'] for x in receipt['textures']};parts=[Part(base/'cooked'/content/'models'/(x['name']+'.gmdl')) for x in receipt['parts']]
 baseline=ROOT/'build/rd-courses'/content/('sky' if content=='rd_dx_49_0' else 'course')/'model.json';old=json.loads(baseline.read_text())
 for s in shapes:
  m=s['sourceMaterial'];maps=s['tevProgram']['sharedThirdUvBindings']; expected=[names[m['samplers'][b['map']]['name']] for b in maps];idx=(s['reflection']['constant']&65535)-1;assert [doc['textures'][s['texture']]['name'],doc['textures'][s['secondary']]['name'],doc['textures'][idx]['name']]==[m['samplers'][b['map']]['name'] for b in maps]
  assert s['reflection']['add']==s['tevProgram']['sharedThirdUv']['source'].endswith('1');expectedSampler=[sampler(m['samplers'][b['map']]) for b in maps];matches=[]
  before=next(x for model in old['models'] for x in model['shapes'] if x['name']==s['name'] and x['material']==s['material']);assert before['sourceMaterial']==m and len(before['vertices'])==len(s['vertices']) and all(a[:6]==b[:6] and a[10:]==b[10:] for a,b in zip(before['vertices'],s['vertices']))
  rng=np.random.default_rng(int(s['tevProgram']['sharedThirdUvPolicy']['materialHash'][:8],16));raster=rng.integers(0,256,(65536,4))/255.;textures={i:rng.integers(0,256,(65536,4))/255. for i in range(8)};expectedColor=evaluate_tev(m,textures,raster);p=s['tevProgram'];program=(p['bufferRgb'],p['bufferAlpha'],p['stages']);inputs=[textures[b['map']] for b in maps];errors=[float(np.abs(expectedColor-z).max()) for z in (shade_tev(program,raster,*inputs),evaluate_pica(program,raster,*inputs))];assert max(errors)<=5/255,(content,s['material'],errors)
  for p in parts:
   for i,(sub,ref) in enumerate(zip(p.submeshes,p.reflections)):
    if ref[0]!=36:continue
    indices=[sub[2],sub[4],(ref[1]&65535)-1]
    if [p.textures[k] for k in indices]==expected and ref[2]==s['reflection']['add']:
     assert p.tev_programs[i] and [list(row) for row in p.tev_programs[i][2]]==s['tevProgram']['stages']
     assert all(abs(actual[0]-expected[0])<1e-6 and actual[1:]==expected[1:] for actual,expected in zip(p.samplers[i],expectedSampler)),(content,s['material'],p.samplers[i],expectedSampler);matches.append(i)
  assert matches,(content,s['material']);results.append([content,s['material'],len(s['vertices']),s['reflection']['add'],*errors])
assert len(results)==14,results
(ROOT/'build/dx-feedback-11/shared-third-actual-export-check.json').write_text(json.dumps({'scope':'temporary forward GMDL, named texture bindings/SMP1/TEV1 and sampled RGBA; no packaged readback or target acceptance','results':results},indent=2)+'\n')
print('PASS 14 source shapes / 13 signatures, GMDL unit0/1/2 names, UV selector, TEV1 and SMP1:');print(json.dumps(results,indent=2))
