#!/usr/bin/env python3
"""Append Ghost Valley's requested five-lap labels without moving existing IDs."""
from pathlib import Path
import argparse,hashlib,json,math,subprocess
from PIL import Image
from cook_retro_deluxe import ROOT
from cook_race_hud import font_strings
from devkitpro import tool

def main():
 p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
 font=ROOT.parent/'mkw-3ds-build/builder/assets/race-ui/Font/kart_kanji_font.brfnt'
 texts=['5 Laps','SNES Ghost Valley 2 (5 Laps)'];rendered=font_strings(font,texts);lines=[];records=[]
 for i,text in enumerate(texts):
  image=rendered[text];w,h=image.size;raster=(max(1,math.ceil(w*18/51)),18);image=image.convert('RGBa').resize(raster,Image.Resampling.LANCZOS).convert('RGBA');pad=tuple(max(8,1<<(n-1).bit_length())for n in raster);canvas=Image.new('RGBA',pad);canvas.paste(image,(0,0))
  name=f'ui_rd_ghost5_label_{i}';png=a.output/(name+'.png');canvas.save(png);out=png.with_suffix('.t3x');subprocess.run([str(tool('tex3ds')),'-f','rgba8','-z','lz11','-o',str(out),str(png)],check=True,stdout=subprocess.DEVNULL)
  lines.append('{'+','.join([json.dumps(f'rd_ghost5_label_{i}'),json.dumps('textures/'+out.name),f'{w}.f',f'{h}.f',f'{raster[0]/pad[0]:.9f}f',f'{raster[1]/pad[1]:.9f}f',json.dumps(text),'0','0',str(pad[0]*pad[1]*4)])+'},')
  records.append(dict(text=text,path='textures/'+out.name,source=str(out),bytes=out.stat().st_size,sha256=hashlib.sha256(out.read_bytes()).hexdigest(),logical=[w,h],raster=list(raster),padded=list(pad)))
 header=ROOT/'include/mkw/rd_menu_labels.inc';old=header.read_text();retained=[l for l in old.splitlines()if 'rd_ghost5_label_'not in l];header.write_text('\n'.join(retained+lines)+'\n')
 (a.output/'receipt.json').write_text(json.dumps(dict(font=str(font),fontSha256=hashlib.sha256(font.read_bytes()).hexdigest(),nativeMenuRasterCellHeight=18,existingLabelsRetained=len(retained),rows=records),ensure_ascii=False,indent=2)+'\n')
 print('PASS two native-font five-lap labels appended; existing keys preserved')
if __name__=='__main__':main()
