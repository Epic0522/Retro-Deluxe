"""Independent source GX TEV equations, evaluated after texture/lighting sampling.

Selector, register, bias, scale, swap and comparison behavior follows noclip's
GXMaterialBuilder in vendor/noclip/src/gx/gx_material.ts. This evaluates colour
arithmetic only. Callers must supply separately sampled direct/indirect textures
and lit raster channels, and must test alpha/depth/blend state separately.
"""
import numpy as np


def color(value):
    return np.array([value[key] for key in ('r', 'g', 'b', 'a')], dtype=float)


def overflow(value):
    return (np.trunc(value * 255.0).astype(np.int64) & 255) / 255.0


def konst(material, selector, alpha):
    if selector < 8:
        return np.full(3, (8-selector)/8) if not alpha else (8-selector)/8
    if not alpha and 12 <= selector < 16:
        return color(material['colorConstants'][selector-12])[:3]
    if 16 <= selector < 32:
        value = color(material['colorConstants'][selector % 4])[(selector-16)//4]
        return value if alpha else np.full(3, value)
    raise ValueError('Unsupported GX konst selector')


def operation(stage, values, alpha):
    a, b, c, d = values
    prefix = 'alpha' if alpha else 'color'
    op = stage[prefix+'Op']
    if op in (0, 1):
        value = a*(1-c)+b*c
        value = d-value if op == 1 else d+value
        value += (0, .5, -.5)[stage[prefix+'Bias']]
        value *= (1, 2, 4, .5)[stage[prefix+'Scale']]
    elif 8 <= op <= 15:
        if op >= 14:
            comparison = a == b if op & 1 else a > b
        else:
            # Alpha comparisons R8/GR16/BGR24 also use the RGB operands.
            width = (op-8)//2+1
            rgb_a, rgb_b = stage['_rgbAB']
            weights = 256.0 ** np.arange(width)
            packed_a = np.floor(rgb_a[:, :width]*255+.5) @ weights
            packed_b = np.floor(rgb_b[:, :width]*255+.5) @ weights
            comparison = packed_a == packed_b if op & 1 else packed_a > packed_b
            if not alpha:
                comparison = comparison[:, None]
        value = d+comparison*c
    else:
        raise ValueError('Unsupported GX TEV operation')
    return np.clip(value, 0, 1) if stage[prefix+'Clamp'] else np.clip(value, -4, 4)


def evaluate_tev(material, textures, raster, raster1=None, alpha_bump=None):
    """Evaluate a source chain for N supplied texture/raster RGBA samples.

    textures maps source texMap indices to arrays of shape (N,4), or is a list
    of such mappings with independently sampled inputs for each TEV stage.
    """
    raster = np.asarray(raster, dtype=float)
    if raster.ndim != 2 or raster.shape[1] != 4:
        raise ValueError('Raster samples must be N by 4')
    n = len(raster)
    registers = [np.tile(color(c), (n, 1)) for c in material['colorRegisters']]
    zero = np.zeros((n, 4))
    stages = material['gxMaterial']['tevStages']
    if not stages:
        raise ValueError('Empty GX TEV chain')
    for index, original in enumerate(stages):
        stage = dict(original)
        samples = textures[index] if isinstance(textures, list) else textures
        uses_texture = any(stage['colorIn'+letter] in (8, 9) or stage['alphaIn'+letter] == 4 for letter in 'ABCD')
        tex = np.asarray(samples[stage['texMap']], dtype=float) if uses_texture else zero
        tex = tex[:, stage.get('texSwapTable', [0, 1, 2, 3])]
        channel = stage['channelId']
        uses_raster = any(stage['colorIn'+letter] in (10, 11) or stage['alphaIn'+letter] == 5 for letter in 'ABCD')
        if not uses_raster:
            ras = zero
        elif channel == 0:
            ras = raster
        elif channel == 1 and raster1 is not None:
            ras = np.asarray(raster1, dtype=float)
        elif channel == 7:
            ras = zero
        elif channel in (5, 6) and alpha_bump is not None:
            ras = np.repeat(np.asarray(alpha_bump).reshape(n, 1), 4, axis=1)
            if channel == 6:
                ras = ras*255/248
        else:
            raise ValueError('Missing source raster channel samples')
        ras = np.clip(ras[:, stage.get('rasSwapTable', [0, 1, 2, 3])], 0, 1)

        def argument(selector, alpha):
            if alpha:
                if selector < 4:
                    return registers[selector][:, 3]
                if selector == 4:
                    return tex[:, 3]
                if selector == 5:
                    return ras[:, 3]
                if selector == 6:
                    return np.full(n, konst(material, stage['konstAlphaSel'], True))
                if selector == 7:
                    return zero[:, 3]
            else:
                if selector < 8:
                    value = registers[selector//2]
                    return np.repeat(value[:, 3:4], 3, axis=1) if selector & 1 else value[:, :3]
                if selector in (8, 10):
                    return (tex if selector == 8 else ras)[:, :3]
                if selector in (9, 11):
                    return np.repeat((tex if selector == 9 else ras)[:, 3:4], 3, axis=1)
                if selector in (12, 13, 15):
                    return np.full((n, 3), {12: 1., 13: .5, 15: 0.}[selector])
                if selector == 14:
                    return np.tile(konst(material, stage['konstColorSel'], False), (n, 1))
            raise ValueError('Unsupported GX TEV selector')

        rgb = [argument(stage['colorIn'+letter], False) for letter in 'ABCD']
        alpha = [argument(stage['alphaIn'+letter], True) for letter in 'ABCD']
        rgb[:3] = [overflow(value) for value in rgb[:3]]
        alpha[:3] = [overflow(value) for value in alpha[:3]]
        stage['_rgbAB'] = rgb[:2]
        rgb_out, alpha_out = operation(stage, rgb, False), operation(stage, alpha, True)
        registers[stage['colorRegId']][:, :3] = rgb_out
        registers[stage['alphaRegId']][:, 3] = alpha_out
    last = stages[-1]
    return overflow(np.column_stack([registers[last['colorRegId']][:, :3], registers[last['alphaRegId']][:, 3]]))
