#!/usr/bin/env python3
import sys
from pathlib import Path
import numpy as np
sys.path.insert(0,str(Path('tools').resolve()))
from pica_tev_reference import combine,evaluate_pica
v=lambda x:np.array([x],dtype=np.int64)
assert combine(1,v(64),v(64),v(0))[0]==16
assert combine(4,v(255),v(0),v(128))[0]==128
assert combine(8,v(255),v(255),v(255))[0]==255
assert combine(3,v(128),v(0),v(0))[0]==0
# Modulate quantizes 16 before scale4 => 64, for both RGB and alpha.
row=[0x33,0x33,0,1,1,0,2,2]
t=np.full((1,4),64/255)
assert np.all(np.rint(evaluate_pica((0,0,[row]),t,t,t)*255)==64)
# Delayed buffer retains stage 0 while stage 2 uses it.
rows=[[3,3,0,0,0,0,0,0],[4,4,0,0,0,0,0,0],[13,13,0,0,0,0,0,0]]
a=np.full((1,4),17/255);b=np.full((1,4),240/255)
assert np.all(np.rint(evaluate_pica((1,1,rows),a,a,b)*255)==17)
print('PASS byte divide, scale order, saturation, lerp, signed-add and delayed buffer')
