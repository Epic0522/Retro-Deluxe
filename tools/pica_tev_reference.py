"""Azahar 2126.0 software TEV byte arithmetic, not hardware certification.

Based on fbd3fb02 renderer_software/sw_texturing.cpp and sw_rasterizer.cpp.
ADD_SIGNED's 128 is explicitly unverified upstream; DOT3 is not implemented.
Inputs are already sampled/illuminated normalized 8-bit RGBA values.
"""
import numpy as np


def combine(op, a, b, c):
    if op == 0: return a
    if op == 1: return a*b//255
    if op == 2: return np.minimum(255, a+b)
    if op == 3: return np.clip(a+b-128, 0, 255)
    if op == 4: return (a*c+b*(255-c))//255
    if op == 8: return np.minimum(255, (a*b+255*c)//255)
    raise ValueError('unsupported Azahar byte combiner operation')


def evaluate_pica(program, raster, t0, t1, t2=None):
    mask_rgb, mask_alpha, stages = program
    def bytes_input(x):
        a=np.asarray(x, dtype=float)
        if not np.isfinite(a).all() or np.any(a<0) or np.any(a>1): raise ValueError('invalid normalized input')
        return np.rint(a*255).astype(np.int64)
    raster,t0,t1=map(bytes_input,(raster,t0,t1))
    t2=bytes_input(t2) if t2 is not None else np.full_like(t0,255)
    previous=np.zeros_like(raster); buffer=previous.copy(); history=[]
    for index,row in enumerate(stages):
        if index>=2:
            if mask_rgb & (1<<(index-2)): buffer[:,:3]=history[index-2][:,:3]
            if mask_alpha & (1<<(index-2)): buffer[:,3]=history[index-2][:,3]
        const=np.array([(row[5]>>(8*i))&255 for i in range(4)],dtype=np.int64)
        sources={0:raster,3:t0,4:t1,5:t2,13:buffer,14:np.broadcast_to(const,raster.shape),15:previous}
        def channel(alpha):
            args=[]
            for i in range(3):
                sid=(row[int(alpha)]>>(i*4))&15
                # Azahar substitutes source3 for Previous in the first RGB stage.
                if not alpha and index==0 and i<2 and sid==15: sid=(row[0]>>8)&15
                if sid not in sources: raise ValueError('unsupported PICA source')
                v=sources[sid]; operand=(row[2]>>((12 if alpha else 0)+i*4))&15
                if alpha:
                    if operand>7: raise ValueError('invalid alpha modifier')
                    v=v[:,3 if operand<2 else operand//2-1]
                elif operand<2: v=v[:,:3]
                else:
                    if operand not in (2,3,4,5,8,9,12,13): raise ValueError('invalid color modifier')
                    v=np.repeat(v[:,3 if operand<4 else operand//4-1,None],3,axis=1)
                args.append(255-v if operand&1 else v)
            value=combine(row[4 if alpha else 3],*args)
            scale=row[7 if alpha else 6]
            if scale not in (0,1,2): raise ValueError('invalid scale')
            return np.minimum(255,value*(1<<scale))
        previous=np.concatenate([channel(False),channel(True)[:,None]],axis=1)
        history.append(previous.copy())
    return previous/255.
