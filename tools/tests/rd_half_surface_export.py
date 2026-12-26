"""Check actual independent exporter output against source GX and old geometry."""
import hashlib,json,sys
from pathlib import Path
import numpy as np
ROOT=Path(__file__).resolve().parents[2];sys.path.insert(0,str(ROOT/'tools'))
from gx_tev_reference import evaluate_tev
from pica_tev_reference import evaluate_pica
from race_map_bake import shade_tev

def main():
 if len(sys.argv)!=2:raise SystemExit('usage: rd_half_surface_export.py EXPORT_DIRECTORY')
 folder=Path(sys.argv[1]);baseline=ROOT/'build/rd-courses/rd_dx_106_0/course/model.json';source=json.loads(baseline.read_text());current=json.loads((folder/'model.json').read_text())
 def shape(doc,name):
  found=[s for m in doc['models'] for s in m['shapes'] if s['material']==name];assert len(found)==1,(name,len(found));return found[0]
 results=[]
 for name in ['mr_cliff','mr_roadA','mr_grass']:
  old,new=shape(source,name),shape(current,name);m=new['sourceMaterial'];p=new['tevProgram']
  assert m==old['sourceMaterial'] and p['halfSurfaceApproximation'] and len(p['stages'])==4 and p['bufferRgb']==p['bufferAlpha']==0
  assert (new['primaryMap'],new['secondaryMap'])==(1,0) and new['reflection'] is None and not new['animationFrames'] and not new.get('uvSamples')
  assert current['textures'][new['texture']]['name']==m['samplers'][1]['name'] and current['textures'][new['secondary']]['name']==m['samplers'][0]['name']
  assert len(old['vertices'])==len(new['vertices']) and old['vertices'] and all(a[:6]==b[:6] and a[10:]==b[10:] and a[6:8]==b[8:10] for a,b in zip(old['vertices'],new['vertices']))
  assert not any(x=='Fallback material: '+name for x in current['limitations'])
  assert any(x.startswith('Approximated material: '+name+' (half-surface quantization') for x in current['limitations'])
  rng=np.random.default_rng(106);raster=rng.integers(0,256,(65536,4))/255.;maps={i:rng.integers(0,256,(65536,4))/255. for i in range(2)}
  expected=evaluate_tev(m,maps,raster);program=(p['bufferRgb'],p['bufferAlpha'],p['stages']);flo=shade_tev(program,raster,maps[1],maps[0]);byte=evaluate_pica(program,raster,maps[1],maps[0]);errors=[float(np.abs(expected-x).max()) for x in (flo,byte)];alpha=[float(np.abs(expected[:,3]-x[:,3]).max()) for x in (flo,byte)];assert max(errors)<=5/255,(name,errors)
  results.append({'material':name,'shape':new['name'],'vertices':len(new['vertices']),'gx_samples':65536,'floatError':errors[0],'byteError':errors[1],'alphaFloatError':alpha[0],'alphaByteError':alpha[1],'bindings':[m['samplers'][1]['name'],m['samplers'][0]['name']],'geometry_alpha_and_albedo_uv_unchanged':True})
 assert shape(source,'mr_coral01')==shape(current,'mr_coral01')
 report={'source':str(baseline),'source_sha256':hashlib.sha256(baseline.read_bytes()).hexdigest(),'export':str(folder/'model.json'),'export_sha256':hashlib.sha256((folder/'model.json').read_bytes()).hexdigest(),'scope':'source/float/byte colour arithmetic and geometry, alpha and albedo UV only; independent second UV and target rendering pending','results':results,'animatedCoralUnchanged':True}
 (ROOT/'build/dx-feedback-11/half-surface-actual-export.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
