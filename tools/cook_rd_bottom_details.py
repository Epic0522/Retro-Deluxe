#!/usr/bin/env python3
"""Append lightly emboldened/sheared original ordinals and native chase art to RD's UI atlas."""
from pathlib import Path
import argparse,sys,hashlib,json
import numpy as np
from PIL import Image,ImageFilter
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'vendor/gclib'))
from cook_race_items import decode_tpl
from devkitpro import tool
import subprocess

def trim(im):return im.crop(im.getchannel('A').getbbox())
def scale(im,h):return im.resize((max(1,round(im.width*h/im.height)),h),Image.Resampling.LANCZOS)
def ordinals(ui,base):
 # Dad rejected the replacement glyph family: transform each complete
 # original baked string, retaining its original advances, case and11px ink.
 import re
 text=(ROOT/'include/mkw/race_map_assets.hpp').read_text().split('RaceMapOrdinals{{',1)[1].split('}};',1)[0]
 rects=[tuple(map(int,m))for m in re.findall(r'\{(\d+),(\d+),(\d+),(\d+)\}',text)]
 out=[]
 for x,y,w,h in rects:
  original=base.crop((x,y,x+w,y+h));factor=8
  a=np.array(original.resize((w*factor,h*factor),Image.Resampling.LANCZOS),dtype=np.float32)/255
  alpha=a[:,:,3];ink=a[:,:,:3]*alpha[:,:,None]
  # Quarter-pixel horizontal emboldening in premultiplied colour avoids
  # dragging a black outline over the neighbouring white stroke.
  padded=np.pad(ink,((0,0),(2,2),(0,0)));ap=np.pad(alpha,((0,0),(2,2)))
  thick=np.maximum.reduce([padded[:,i:i+w*factor]for i in range(5)])
  mask=np.maximum.reduce([ap[:,i:i+w*factor]for i in range(5)])
  rgb=np.divide(thick,mask[:,:,None],out=np.zeros_like(thick),where=mask[:,:,None]>1e-6)
  im=Image.fromarray(np.rint(np.dstack([rgb,mask])*255).clip(0,255).astype(np.uint8))
  # Centre a gentle shear in two spare pixels. No glyph scaling/kerning.
  shear=.12;im=im.transform(((w+2)*factor,h*factor),Image.Transform.AFFINE,(1,shear,-factor-shear*h*factor*.5,0,1,0),Image.Resampling.BICUBIC)
  im=im.resize((w+2,h),Image.Resampling.LANCZOS);assert im.width<=29 and im.height==11;out.append(im)
 return out,[ui/'Font/kart_kanji_font.brfnt']
def add_gold_standings(atlas):
 # Use the original row luminance to carry the plate, checker and relief
 # into the timer palette. Copy the one-texel gutters for bilinear sampling.
 # Battle continues to use the original rows at y=285.
 for x in (1,81):
  source=np.asarray(atlas.crop((x-1,284,x+79,305)),dtype=np.uint8)
  rgb=source[:,:,:3].astype(np.float32)
  luma=rgb@np.array([.2126,.7152,.0722],dtype=np.float32)
  gold=np.array([232,212,0],dtype=np.float32)  # TimerGold[0]
  light=np.array([255,255,80],dtype=np.float32)  # TimerGold[3]
  middle=float(gold@[.2126,.7152,.0722])
  shade=np.minimum(luma/middle,1)[...,None]
  shine=np.maximum((luma-middle)/(255-middle),0)[...,None]
  recolored=source.copy()
  recolored[:,:,:3]=np.rint(gold*shade+(light-gold)*shine).astype(np.uint8)
  target=(x-1,449,x+79,470)
  assert not atlas.crop(target).getbbox()
  atlas.paste(Image.fromarray(recolored),(target[0],target[1]))

def main():
 a=argparse.ArgumentParser()
 a.add_argument('--wii-ui',type=Path)
 a.add_argument('--base-atlas',type=Path,required=True)
 a.add_argument('--output',type=Path,required=True)
 a.add_argument('--gold-standings',action='store_true',help='append gold rows to an already cooked RD bottom atlas')
 args=a.parse_args()
 args.output.mkdir(parents=True,exist_ok=True)
 atlas=Image.open(args.base_atlas).convert('RGBA')
 assert atlas.size==(256,512)
 if args.gold_standings:
  add_gold_standings(atlas)
  png=args.output/'rd_bottom_details_gold.png'
  atlas.save(png)
  subprocess.run([str(tool('tex3ds')),'-f','rgba8','-z','none','-o',str(png.with_suffix('.t3x')),str(png)],check=True)
  return
 if args.wii_ui is None:a.error('--wii-ui is required for the base atlas')
 before=np.array(atlas).copy();ims,sources=ordinals(args.wii_ui,atlas);rects=[]
 for i,im in enumerate(ims):x=1+i%6*40;y=346+i//6*18;atlas.paste(im,(x,y));rects.append([x,y,im.width,im.height])
 ring=[]
 for i,n in enumerate(['tt_chase_icon.tpl','tt_chase_icon_light.tpl']):
  p=args.wii_ui/'Race/game_image/timg'/n;sources.append(p);im=decode_tpl(p).convert('RGBA').resize((48,48),Image.Resampling.LANCZOS)
  if i==1:
   # Native C0/C1 binder forces red RGB using the texture's alpha only.
   # Dad: keep just these rotating arcs, more visible (3 texels each side).
   alpha=im.getchannel('A').filter(ImageFilter.MaxFilter(7));im=Image.new('RGBA',im.size,'white');im.putalpha(alpha)
  x=1+i*50;y=390;atlas.paste(im,(x,y));ring.append([x,y,48,48])
 assert np.array_equal(before[:344],np.array(atlas)[:344]);png=args.output/'rd_bottom_details.png';atlas.save(png);subprocess.run([str(tool('tex3ds')),'-f','rgba8','-z','none','-o',str(png.with_suffix('.t3x')),str(png)],check=True)
 def rect(r):return'{'+','.join(map(str,r))+'}'
 h=['#pragma once','#include <mkw/race_map_assets.hpp>','namespace mkw {','inline constexpr const char* RdBottomDetailsTexture="textures/rd_bottom_details.t3x";','inline constexpr std::array<RaceMapRect,12> RdMapOrdinals{{'+','.join(map(rect,rects))+'}};','inline constexpr RaceMapRect RdMapWarningBase'+rect(ring[0])+',RdMapWarningLight'+rect(ring[1])+';','}'];(ROOT/'include/mkw/rd_bottom_details.hpp').write_text('\n'.join(h)+'\n')
 receipt=dict(ordinalRects=rects,warningRects=ring,warningBaseDrawn=False,warningArcOnly=True,warningArcAlphaDilationTexels=3,warningArcRgbForcedRedByVertexTint=True,atlasSize=list(atlas.size),columnWidth=82,portraitX=32,itemX=56,ordinalInkHeight=11,suffixInkHeight=11,originalGlyphsAndSpacingRetained=True,fontReplacementRejected=True,syntheticStyle="quarter-pixel horizontal embolden; shear .12",noGlyphFitShrinking=True,originalAtlasPixelsAbove344Unchanged=True,sources={str(p):hashlib.sha256(p.read_bytes()).hexdigest()for p in sources},baseAtlasSha256=hashlib.sha256(args.base_atlas.read_bytes()).hexdigest());(args.output/'bottom-details.json').write_text(json.dumps(receipt,indent=2)+'\n');print('PASS bottom atlas',rects,flush=True)
if __name__=='__main__':main()
