#!/usr/bin/env python3
"""Cook added RD menu ink through the existing Wii caption/font pipeline."""
import argparse,hashlib,json,re
from pathlib import Path
from PIL import Image
from cook_roster import ROOT
from cook_race_hud import font_strings
from cook_race_items import cook_image_sprite,decode_tpl
from cook_menu_footer import footer_ink
from cook_menu_ui import font_style

HELP=['Original versions.','Remake versions.','Alternate versions.','Mirror or 200cc.','Save settings.','Manage added features.','Race at 200cc with faster karts and items.','Full course map.','Nearby map.','Touch to switch maps.','Auto-expand for rear threats.','GameCube prefix.','Choose platforms.']
SHORT={'Originals':[12],'Remakes':[12],'Alts':[12],'Extra':[12],'On':[7,30,31],'Off':[7,30,31],'200cc':[7,30,31],'RD Settings':[2,20,21],'Retro Deluxe Settings':[20,21],'Minimaps':[12],'Overview':[7,30,31],'Local':[7,30,31],'Manual':[7,30,31],'Auto':[7,30,31],'Display Range':[2]}
def license_200_sprite(image,out):
 # The license's retail 100cc label uses 33×28 texels at 121×51 logical units.
 # Resample the two-channel font mask in premultiplied RGBA.
 key='rd_license_class_200'
 ink=image.convert('RGBa').resize((33,28),Image.Resampling.LANCZOS).convert('RGBA')
 r=cook_image_sprite(ink,'ui_'+key,out)
 r.update(width=image.width,height=image.height)
 row='{'+','.join([json.dumps(key),json.dumps(r['path']),f"{r['width']}.f",f"{r['height']}.f",
                   f"{r['u']:.9f}f",f"{r['v']:.9f}f",'""','0','0',str(r['padded'][0]*r['padded'][1]*4)])+'},'
 return row,dict(text='',style=0,**r,sha256=hashlib.sha256((out/r['path']).read_bytes()).hexdigest())

def main():
 parser=argparse.ArgumentParser(description=__doc__)
 parser.add_argument('--platform-ui',type=Path,help='Stage only the added platform button and footer textures')
 args=parser.parse_args()
 out=args.platform_ui or ROOT/'build/rd-settings-text';out.mkdir(parents=True,exist_ok=True)
 font=ROOT/'assets/rd-settings-source/kart_kanji_font.brfnt'
 styles=[]
 for line in (ROOT/'include/mkw/menu_text_styles.hpp').read_text().splitlines():
  if not line.startswith('{0x'):continue
  codes=[int(s,16)for s in re.findall(r'0x([0-9a-fA-F]+)u',line)]
  rgba=lambda c:[c>>24&255,c>>16&255,c>>8&255,c&255]
  styles.append(([rgba(c)for c in codes[:2]],[rgba(codes[2]),rgba(codes[4])]))
 rows=[];files=[]
 def emit(key,text,image,style):
  r=cook_image_sprite(image,'ui_'+key,out);rows.append('{'+','.join([json.dumps(key),json.dumps(r['path']),f"{r['width']}.f",f"{r['height']}.f",f"{r['u']:.9f}f",f"{r['v']:.9f}f",json.dumps(text),'0',str(style),str(r['padded'][0]*r['padded'][1]*4)])+'},')
  files.append(dict(text=text,style=style,**r,sha256=hashlib.sha256((out/r['path']).read_bytes()).hexdigest()))
 header=ROOT/'include/mkw/rd_settings_text.inc'
 if args.platform_ui:
  menu=(ROOT/'src/menu_ui.cpp').read_text()
  def captions(source,name):
   body=re.search(r'\b'+name+r'\[\]\s*=\s*\{(.*?)\};',source,re.S).group(1)
   return [json.loads(token) for token in re.findall(r'"(?:\\.|[^"\\])*"',body)]
  footer=[]
  for name in ('RdSettingsHelp','RdMinimapHelp','RdPlatformsHelp','RdFeaturesHelp','RdN64EffectsHelp'):
   footer.extend(captions(menu,name))
  footer.append(json.loads(re.search(r'\bRdCourseScopeHelp=("[^"]+");',menu).group(1)))
  assert len(footer)==len(set(footer))
  scope=(ROOT/'include/mkw/rd_course_scope.hpp').read_text()
  effects=(ROOT/'include/mkw/rd_platform_runtime.hpp').read_text()
  buttons=['Platforms','Platform Features','Display Range','N64 Effects','GameCube','Switch',
           'NGC','GC','NS','NS2','Hide Wii Badge','Course','All']
  buttons+=captions(scope,'CoursePlatforms')+captions(effects,'N64EffectNames')
  for i,(text,image) in enumerate(font_strings(font,buttons).items()):
   emit(f'rd_platform_button_{i:02}',text,image,0)
  for i,(text,image) in enumerate(font_strings(font,footer,full_ink=True).items()):
   emit(f'footer_caption_rd_platform_{i:02}',text,footer_ink(image),33)
  marker='// Platform settings buttons and description captions.\n'
  header.write_text(header.read_text().split(marker,1)[0]+marker+'\n'.join(rows)+'\n')
  (out/'receipt.json').write_text(json.dumps(dict(fontSha256=hashlib.sha256(font.read_bytes()).hexdigest(),files=files),indent=2)+'\n')
  print('Cooked',len(buttons),'button captions and',len(footer),'footer captions')
  return
 raw=font_strings(font,HELP,full_ink=True)
 for i,text in enumerate(HELP):emit(f'footer_caption_rd_{i:02}',text,footer_ink(raw[text]),33)
 raw=font_strings(font,list(SHORT)+['Karts and Bikes'])
 for i,(text,ids)in enumerate(SHORT.items()):
  for style in [0,*ids]:emit(f'rd_settings_{i:02}_s{style}',text,raw[text] if style==0 else font_style(raw[text],*styles[style-1]),style)
 # Match cook_menu_ui's engine BMG second-line scale (50 percent).
 row,record=license_200_sprite(raw['200cc'],out);rows.append(row);files.append(record)
 first=raw['200cc'];second=raw['Karts and Bikes'];second=second.resize((round(second.width*.5),round(second.height*.5)),Image.Resampling.LANCZOS)
 block=Image.new('RGBA',(max(first.width,second.width),first.height+second.height));block.alpha_composite(first,((block.width-first.width)//2,0));block.alpha_composite(second,((block.width-second.width)//2,first.height))
 for style in [0,3,5,6,7,12]:emit(f'rd_200cc_caption_s{style}','200cc\nKarts and Bikes',block if style==0 else font_style(block,*styles[style-1]),style)
 # Exactly two copies of the existing 100cc double-mushroom asset.
 source=ROOT/'assets/rd-settings-source/tt_class_kinoko_2.tpl'
 original=decode_tpl(source);pair=original.crop(original.getbbox()).resize((42,42),Image.Resampling.LANCZOS)
 # Two translated copies give four cap centres at a parallelogram's corners.
 # Draw the rear pair first, then the front pair, as with the 150cc cluster.
 icon=Image.new('RGBA',(64,64));icon.alpha_composite(pair,(4,6));icon.alpha_composite(pair,(20,16));emit('class_200','',icon,0)
 marker='// Platform settings buttons and description captions.\n'
 platform_rows=header.read_text().partition(marker) if header.exists() else ('','','')
 header.write_text('// Generated using existing retail font/materials and 100cc mushrooms.\n'+'\n'.join(rows)+'\n'+platform_rows[1]+platform_rows[2])
 header=ROOT/'include/mkw/menu_assets.hpp';s=header.read_text();anchor='#include <mkw/menu_footer_text.inc>'
 if '#include <mkw/rd_settings_text.inc>'not in s:s=s.replace(anchor,anchor+'\n#include <mkw/rd_settings_text.inc>')
 header.write_text(s)
 (out/'receipt.json').write_text(json.dumps(dict(font=str(font.relative_to(ROOT)),font_sha256=hashlib.sha256(font.read_bytes()).hexdigest(),mushroomSource=str(source.relative_to(ROOT)),mushroom_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),files=files),indent=2)+'\n')
 print('Cooked',len(files),'RD full-string and mushroom resources')
if __name__=='__main__':main()
