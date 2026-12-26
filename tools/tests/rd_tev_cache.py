"""Accepted arithmetic results are reusable only for identical inputs/code."""
import sys
from pathlib import Path
from copy import deepcopy
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from check_rd_tev_samples import check
zero=dict(r=0,g=0,b=0,a=0)
stage=dict(colorInA=15,colorInB=8,colorInC=10,colorInD=15,alphaInA=7,alphaInB=7,alphaInC=7,alphaInD=4,
           colorOp=0,alphaOp=0,colorBias=0,alphaBias=0,colorScale=0,alphaScale=0,colorClamp=True,alphaClamp=True,
           colorRegId=0,alphaRegId=0,texMap=0,channelId=0)
material=dict(colorRegisters=[zero.copy() for _ in range(4)],colorConstants=[zero.copy() for _ in range(4)],gxMaterial=dict(tevStages=[stage]))
record=dict(group='1'*64,material='fixture',courses=['fixture'],sourceMaterial=material,
            result=dict(program=[[3,3,0,1,0,0,0,0]],bufferRgb=0,bufferAlpha=0,bindings=[dict(map=0,coord=0)]))
# SourceRGB=T0*raster. Bind the actual serialized source pair.
record['result']['program'][0][0]=3|(0<<4)
first=check([record])[0];assert first['status']=='arithmetic-pass' and not first['cached']
assert check([record],previous={record['group']:first})[0]['cached']
changed=deepcopy(record);changed['sourceMaterial']['colorRegisters'][0]['a']=.25
assert not check([changed],previous={record['group']:first})[0]['cached']
failed=dict(first,status='arithmetic-mismatch')
assert not check([record],previous={record['group']:failed})[0]['cached']
print('PASS unchanged accepted samples reused; changed inputs and failures rechecked')
