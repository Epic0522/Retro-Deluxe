"""Repair the truncated DX colour table using the identical Wii source mesh."""
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

def neutral_colours(recipe):
    colours=[]
    for red, green, blue, alpha in recipe['rgba']:
        value=(54*red+183*green+19*blue+128)//256
        colours.append([value,value,value,alpha])
    return colours


def restore(data, prefix):
    if prefix != 'obj1438_koopafigure__koopafigure':
        return
    recipe = json.loads((ROOT/'project/rd-wiiu-statue-colours.json').read_text())
    shapes = [s for m in data['models'] for s in m['shapes']]
    if len(shapes) != 1 or shapes[0]['material'] != 'kupa':
        raise ValueError('Wii U statue material changed')
    vertices = shapes[0]['vertices']
    if len(vertices) != recipe['vertices']:
        raise ValueError('Wii U statue vertex correspondence changed')
    source = ROOT/'build/object-exports/rd_dx_134_1/koopafigure/koopafigure/model.json'
    if hashlib.sha256(source.read_bytes()).hexdigest() != recipe['targetModelSHA256']:
        raise ValueError('Wii U statue source changed')
    original = json.loads(source.read_text())['models'][0]['shapes'][0]['vertices']
    if any(a[:10] != b[:10] for a, b in zip(vertices, original)):
        raise ValueError('Wii U statue geometry changed')
    shape=shapes[0]
    shape['flags']=(shape['flags'] & ~0x30) | (recipe['sourceWiiColourScale'] << 4)
    if 'sourceMaterial' in shape:
        shape['sourceMaterial']['gxMaterial']['tevStages'][0]['colorScale']=recipe['sourceWiiColourScale']
    for vertex, colour in zip(vertices, neutral_colours(recipe)):
        vertex[-4:] = colour
