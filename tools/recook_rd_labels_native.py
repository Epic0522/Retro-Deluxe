#!/usr/bin/env python3
"""Rebuild existing RD label keys with the unchanged original Wii BRFNT.

Keep the current text/key order and all other menu assets. Raster at the
original menu labels' 18px ink-cell resolution using premultiplied filtering.
"""
from pathlib import Path
import argparse,hashlib,json,math,re,subprocess,sys
from PIL import Image
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'vendor/gclib'))
from cook_race_hud import font_strings
from devkitpro import tool

def main():
 p=argparse.ArgumentParser();p.add_argument('--font',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--wii-u-only',action='store_true');a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
 header=ROOT/'include/mkw/rd_menu_labels.inc';old=header.read_text();pattern=re.compile(r'^\{("(?:\\.|[^"\\])*"),("(?:\\.|[^"\\])*"),[^,]+,[^,]+,[^,]+,[^,]+,("(?:\\.|[^"\\])*"),0,0,\d+\},$')
 labels=[];lines=old.splitlines()
 for index,line in enumerate(lines):
  m=pattern.fullmatch(line);assert m,line
  key,path,text=(json.loads(x)for x in m.groups())
  if not a.wii_u_only or re.search(r'Wii U(?![a-zA-Z0-9])',text):labels.append((index,key,path,text))
 rendered=font_strings(a.font,[row[3]for row in labels]);rows=[]
 for index,key,path,text in labels:
  image=rendered[text];w,h=image.size;size=(max(1,math.ceil(w*18/51)),18);content=image.convert('RGBa').resize(size,Image.Resampling.LANCZOS).convert('RGBA');pad=tuple(max(8,1<<(v-1).bit_length())for v in size);canvas=Image.new('RGBA',pad);canvas.paste(content,(0,0));png=a.output/Path(path).with_suffix('.png');png.parent.mkdir(parents=True,exist_ok=True);canvas.save(png);out=png.with_suffix('.t3x');subprocess.run([str(tool('tex3ds')),'-f','rgba8','-z','lz11','-o',str(out),str(png)],check=True,stdout=subprocess.DEVNULL)
  lines[index]='{'+','.join([json.dumps(key),json.dumps(path),f'{w}.f',f'{h}.f',f'{size[0]/pad[0]:.9f}f',f'{size[1]/pad[1]:.9f}f',json.dumps(text,ensure_ascii=False),'0','0',str(pad[0]*pad[1]*4)])+'},'
  rows.append(dict(key=key,path=path,text=text,width=w,height=h,raster=list(size),padded=list(pad),bytes=out.stat().st_size,sha256=hashlib.sha256(out.read_bytes()).hexdigest()))
 header.write_text('\n'.join(lines)+'\n');(a.output/'receipt.json').write_text(json.dumps(dict(font=str(a.font),fontSha256=hashlib.sha256(a.font.read_bytes()).hexdigest(),originalWiiFont=True,originalMenuRasterCellHeight=18,currentTextsAndKeysRetained=True,rows=rows),ensure_ascii=False,indent=2)+'\n');print('PASS native Wii labels',len(rows),flush=True)
if __name__=='__main__':main()
