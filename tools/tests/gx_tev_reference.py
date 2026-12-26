"""Hand-calculated source GX equation fixtures, independent of PICA reduction."""
import sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from gx_tev_reference import evaluate_tev, overflow

zero = dict(r=0, g=0, b=0, a=0)
material = dict(colorRegisters=[zero.copy() for _ in range(4)], colorConstants=[zero.copy() for _ in range(4)], gxMaterial={})
stage = dict(colorInA=15, colorInB=8, colorInC=10, colorInD=15, alphaInA=7, alphaInB=7, alphaInC=7, alphaInD=4,
             colorOp=0, alphaOp=0, colorBias=0, alphaBias=0, colorScale=0, alphaScale=0, colorClamp=True, alphaClamp=True,
             colorRegId=0, alphaRegId=0, texMap=0, channelId=0, konstColorSel=0, konstAlphaSel=0)
material['gxMaterial']['tevStages'] = [stage]
raster = np.array([[.5, .25, 1., .75]])
t0 = np.array([[.8, .4, .2, .5]])
assert np.allclose(evaluate_tev(material, {0:t0}, raster), [[.4, .1, .2, .5]], atol=2/255)
# Store a multiply in REG1, then subtract it from a signed bias/scale stage.
a = dict(stage, colorRegId=2)
b = dict(stage, colorInA=4, colorInB=15, colorInC=15, colorInD=12, colorOp=1, colorBias=2, colorScale=1)
material['gxMaterial']['tevStages'] = [a,b]
assert np.allclose(evaluate_tev(material, {0:t0}, raster)[:,:3], [[.2,.8,.6]], atol=3/255)
# Source texture swizzles and fixed K2.B select independently of raster.
c = dict(stage, colorInC=14, konstColorSel=26, texSwapTable=[2,1,0,3])
material['colorConstants'][2] = dict(r=0,g=0,b=.5,a=1)
material['gxMaterial']['tevStages'] = [c]
assert np.allclose(evaluate_tev(material,{0:t0},raster)[:,:3], [[.1,.2,.4]], atol=2/255)
# R8 comparison uses the source red operands, and gates C before adding D.
c = dict(stage,colorInA=8,colorInB=10,colorInC=12,colorInD=15,colorOp=8)
material['gxMaterial']['tevStages'] = [c]
assert np.allclose(evaluate_tev(material,{0:t0},raster)[:,:3], [[1,1,1]])
assert np.allclose(overflow(np.array([1.5, -.5])), np.array([126,129])/255)
print('PASS source GX multiply, separate registers, subtract/bias/scale, swaps, konst and comparisons')
