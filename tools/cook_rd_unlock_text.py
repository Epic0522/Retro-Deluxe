#!/usr/bin/env python3
"""Project retail BMG unlock captions through the explicit eight-cup mapping."""
import hashlib,json,re
from pathlib import Path
from PIL import Image
from cook_retro_deluxe import ROOT
from menu_unlock_messages import entries
from cook_race_hud import font_strings
from cook_race_items import cook_image_sprite
from cook_menu_ui import font_style

REPLACEMENTS={
 'Mushroom and Flower Cups':'Wii Mushroom and Flower Cups',
 'Shell Cup and Banana Cup':'GCN Mushroom and Flower Cups',
 'Shell and Banana Cups':'GCN Mushroom and Flower Cups',
 'Mushroom Cup':'Wii Mushroom Cup','Flower Cup':'Wii Flower Cup',
 'Star Cup':'Wii Star Cup','Special Cup':'Wii Special Cup',
 'Shell Cup':'GCN Mushroom Cup','Banana Cup':'GCN Flower Cup',
 'Leaf Cup':'GCN Star Cup','Lightning Cup':'GCN Special Cup',
 'Retro Grand Prix':'GCN Grand Prix',
}
PATTERN=re.compile('|'.join(re.escape(s) for s in sorted(REPLACEMENTS,key=len,reverse=True)))
def mapped(text):return PATTERN.sub(lambda m:REPLACEMENTS[m[0]],text)
def main():
 out=ROOT/'build/rd-unlock-text';out.mkdir(parents=True,exist_ok=True)
 message_root=ROOT/'assets/rd-unlock-source'
 source=entries(message_root);rows=[];ink={}
 for row in source:
  title,body=mapped(row['title']),mapped(row['body'])
  title200,body200=title.replace('Mirror','200cc'),body.replace('Mirror','200cc')
  rows.append(dict(**row,mappedTitle=title,mappedBody=body,title200=title200,body200=body200))
  for text,native,style in [(title,row['title'],3),(body,row['body'],4),(title200,row['title'],3),(body200,row['body'],4)]:
   if text!=native or '\uf061' in text:ink[text,style]=True
 styles=[]
 for line in (ROOT/'include/mkw/menu_text_styles.hpp').read_text().splitlines():
  if not line.startswith('{0x'):continue
  codes=[int(s,16)for s in re.findall(r'0x([0-9a-fA-F]+)u',line)]
  rgba=lambda c:[c>>24&255,c>>16&255,c>>8&255,c&255]
  styles.append(([rgba(c)for c in codes[:2]],[rgba(codes[2]),rgba(codes[4])]))
 font=message_root/'kart_kanji_font.brfnt'
 extension=message_root/'tt_kart_extension_font.brfnt'
 glyph_metrics={};star=font_strings(extension,['\uf061'],metrics=glyph_metrics)['\uf061']
 fallbacks={'\uf061':(star,glyph_metrics['\uf061']['origin'],glyph_metrics['\uf061']['advance'])}
 raw=font_strings(font,list(dict.fromkeys(line for text,style in ink for line in text.split('\n')if line)),fallback_glyphs=fallbacks)
 lines=[];files=[]
 for i,(text,style)in enumerate(ink):
  parts=text.split('\n');height=max(raw[p].height for p in parts if p)
  image=Image.new('RGBA',(max(raw[p].width for p in parts if p),height*len(parts)))
  for y,p in enumerate(parts):
   if p:image.alpha_composite(raw[p],((image.width-raw[p].width)//2,y*height))
  image=font_style(image,*styles[style-1]);name=f'rd_unlock_{i:03d}_s{style}'
  native_width,native_height=image.size
  if max(image.size)>1024:
   scale=1024/max(image.size);image=image.resize((round(image.width*scale),round(image.height*scale)),Image.Resampling.LANCZOS)
  r=cook_image_sprite(image,'ui_'+name,out)
  if image.size!=(native_width,native_height):r.update(width=native_width,height=native_height,rasterWidth=image.width,rasterHeight=image.height)
  lines.append('{'+','.join([json.dumps(name),json.dumps(r['path']),f"{r['width']}.f",f"{r['height']}.f",f"{r['u']:.9f}f",f"{r['v']:.9f}f",json.dumps(text),'0',str(style),str(r['padded'][0]*r['padded'][1]*4)])+'},')
  files.append(dict(text=text,style=style,**r,sha256=hashlib.sha256((out/r['path']).read_bytes()).hexdigest()))
 header=['#pragma once','namespace mkw {','struct RdUnlockText {unsigned condition,bit;const char* title;const char* body;const char* title200;const char* body200;};','inline constexpr RdUnlockText RdUnlockTexts[]={']
 for row in rows:header.append('{'+','.join([str(row['condition']),str(row['bit']),*[json.dumps(row[k])for k in ['mappedTitle','mappedBody','title200','body200']]])+'},')
 header+=['};','}'];(ROOT/'include/mkw/rd_unlock_text.hpp').write_text('\n'.join(header)+'\n')
 (ROOT/'include/mkw/rd_unlock_text.inc').write_text('\n'.join(lines)+'\n')
 path=ROOT/'include/mkw/menu_assets.hpp';s=path.read_text();anchor='#include <mkw/rd_settings_text.inc>'
 if '#include <mkw/rd_unlock_text.inc>'not in s:s=s.replace(anchor,anchor+'\n#include <mkw/rd_unlock_text.inc>')
 path.write_text(s)
 (out/'receipt.json').write_text(json.dumps(dict(font_sha256=hashlib.sha256(font.read_bytes()).hexdigest(),extension_font_sha256=hashlib.sha256(extension.read_bytes()).hexdigest(),rows=rows,files=files,sourceBmg={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest()for p in [message_root/'Common.bmg',message_root/'Menu.bmg']}),ensure_ascii=False,indent=2)+'\n')
 print('Mapped',len(rows),'retail notices;',len(files),'new source-font captions')
if __name__=='__main__':main()
