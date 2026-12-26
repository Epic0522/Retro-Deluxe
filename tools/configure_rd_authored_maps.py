#!/usr/bin/env python3
"""Stage all twenty approved cup-pattern tiles and emit authored overview bindings."""
import argparse,json,subprocess,hashlib
from pathlib import Path
from PIL import Image
from devkitpro import tool
from cook_retro_deluxe import ROOT,entries
WORK=ROOT/'build/rd-art-overview'
THEMES=['mushroom','flower','star','crown','diamond','banana','lightning','egg','triforce','golden_dash','propeller','rock','moon','fruit','boomerang','feather','cherry','acorn','spiny_shell','shell']
def theme(name):
 if name.endswith('Mushroom Cup'):return 0
 if name.endswith('Flower Cup'):return 1
 if name.endswith('Star Cup'):return 2
 if name.endswith('Special Cup'):return 4 if name.split()[0] in ('SNES','N64','GBA') else 3
 for suffix,key in [('Banana','banana'),('Lightning','lightning'),('Egg','egg'),('Triforce','triforce'),('Golden Dash','golden_dash'),('Propeller','propeller'),('Rock','rock'),('Moon','moon'),('Fruit','fruit'),('Boomerang','boomerang'),('Feather','feather'),('Cherry','cherry'),('Acorn','acorn'),('Spiny','spiny_shell'),('Shell','shell')]:
  if name.endswith(suffix+' Cup'):return THEMES.index(key)
 return -1

def main():
 parser=argparse.ArgumentParser();parser.add_argument('--bindings-only',action='store_true');args=parser.parse_args()
 palettes={r['key']:r for r in json.loads((ROOT/'project/rd-overview-palettes.json').read_text())};patterns=json.loads((WORK/'bindings.json').read_text())['patterns'] if args.bindings_only else []
 for name in ([] if args.bindings_only else THEMES):
  r=palettes[name];im=Image.new('RGB',(128,128),tuple(r['background']))
  source=Image.open(ROOT/'assets/overview-patterns'/f'{name}.png').getchannel('A')
  source=source.crop(source.getbbox());scale=48/max(source.size)
  fitted=source.resize(tuple(round(n*scale) for n in source.size),Image.Resampling.LANCZOS)
  mask=Image.new('L',(48,48));mask.paste(fitted,((48-fitted.width)//2,(48-fitted.height)//2))
  motif=Image.new('RGB',mask.size,tuple(r['motif']))
  # Upright symbols on a diagonal/staggered lattice, not rotated symbols.
  # Period128, diagonal basis (64,64) and (64,-64); seamless on both axes.
  for x,y in [(8,8),(72,72)]:im.paste(motif,(x,y),mask)
  png=WORK/'textures'/f'rd_overview_{name}.png';im.save(png);tex=png.with_suffix('.t3x')
  subprocess.run([str(tool('tex3ds')),'-f','rgba8','-z','none','-o',str(tex),str(png)],check=True,stdout=subprocess.DEVNULL)
  patterns.append(dict(key=name,texture='textures/'+tex.name,background=r['background'],motif=r['motif'],outer_box=[48,48],diagonal_step=[64,64],source_sha256=hashlib.sha256((ROOT/'assets/overview-patterns'/f'{name}.png').read_bytes()).hexdigest()))
 rows={r['content']:r for r in json.loads((WORK/'maps.json').read_text())}
 fixes=ROOT/'project/map-outline-fixes-20261106/bindings.json'
 if fixes.exists():
  replacements={r['texture']:r for r in json.loads(fixes.read_text())['maps']}
  for content,row in rows.items():
   if row['texture'] in replacements:
    replacement=replacements[row['texture']]
    assert row['sha256']==replacement['source_sha256']
    rows[content]={**row, 'frame':replacement['frame']}
 es=entries();out=[];records=[]
 for e in es:
  r=rows.get(e['content'])
  if r is None:out.append('{}');continue
  t=theme(e.get('cup_name',''));vals=[json.dumps(r['texture']),*(format(x,'.9f')+'f' for x in r['frame']),str(t)];out.append('{'+','.join(vals)+'}');records.append(dict(key=e['key'],index=e['runtime_index'],texture=r['texture'],theme=t,source_sha256=r['sha256'],frame=r['frame']))
 header=['#pragma once','namespace mkw {','// Authored DX10/DX8.1 map_model geometry and original world XZ camera.','struct RdAuthoredMap {const char* texture;float x0,z0,x1,z1;int theme;};','inline constexpr RdAuthoredMap RdAuthoredMaps[]={',',\n'.join(out),'};','inline constexpr const char* RdOverviewPatterns[]={'+','.join(json.dumps(p['texture']) for p in patterns)+'};','inline const RdAuthoredMap* rdAuthoredMap(unsigned i){return i<sizeof(RdAuthoredMaps)/sizeof(*RdAuthoredMaps)&&RdAuthoredMaps[i].texture?&RdAuthoredMaps[i]:nullptr;}','}']
 (ROOT/'include/mkw/rd_authored_maps.hpp').write_text('\n'.join(header)+'\n');(WORK/'bindings.json').write_text(json.dumps(dict(patterns=patterns,maps=records),indent=2))
 print('Bound',len(records),'race maps,',sum(r['theme']>=0 for r in records),'with approved cup themes;',len(patterns),'tiles')
if __name__=='__main__':main()
