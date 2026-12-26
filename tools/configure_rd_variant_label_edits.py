#!/usr/bin/env python3
"""Apply approved variant captions; --metadata-only never encodes textures."""
from pathlib import Path
import argparse,json,math,re,subprocess
from PIL import Image
from cook_retro_deluxe import ROOT,entries
from cook_race_hud import font_strings
from devkitpro import tool

def main():
 p=argparse.ArgumentParser();p.add_argument('--metadata-only',action='store_true');p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
 plan=json.loads((ROOT/'project/rd-course-menu-edits-20261106.json').read_text());rows={e['key']:e for e in entries()};approved=list(dict.fromkeys(plan['hdKeys']+plan.get('lapKeys',[])+plan.get('extraCaptionKeys',[])));targets={rows[k]['display_name']for k in approved};generic={rows[k]['variant_label']for k in approved};texts=targets|generic
 font=ROOT.parent/'mkw-3ds-build/builder/assets/race-ui/Font/kart_kanji_font.brfnt';rendered=font_strings(font,sorted(texts))
 header=ROOT/'include/mkw/rd_menu_labels.inc';lines=header.read_text().splitlines();oldlines=lines[:];out=[];records=[];seen=set()
 families={rows[k]['family_name']:rows[k]['display_name']for k in plan['hdKeys']+plan.get('lapKeys',[])}
 for line in lines:
  strings=[json.loads(s)for s in re.findall(r'"(?:[^"\\]|\\.)*"',line)];assert len(strings)==3,line
  key,path,text=strings
  text=plan.get('captionRenames',{}).get(text,text)
  for family,caption in families.items():
   if text.startswith(family+' (')and text not in targets and text.endswith(('(Alt1)','(Original2)','(Original Alt)')):text=caption;break
  if text in texts:
   image=rendered[text];w,h=image.size;raster=(max(1,math.ceil(w*18/51)),18);pad=tuple(max(8,1<<(v-1).bit_length())for v in raster)
   line='{'+','.join([json.dumps(key),json.dumps(path),f'{w}.f',f'{h}.f',f'{raster[0]/pad[0]:.9f}f',f'{raster[1]/pad[1]:.9f}f',json.dumps(text),'0','0',str(pad[0]*pad[1]*4)])+'},'
   records.append(dict(key=key,path=path,text=text,logical=[w,h],raster=list(raster),padded=list(pad)));seen.add(text)
  out.append(line)
 for text in sorted(generic-seen):
  suffix=re.sub(r'[^a-z0-9]+','_',text.lower());image=rendered[text];w,h=image.size;raster=(max(1,math.ceil(w*18/51)),18);pad=tuple(max(8,1<<(v-1).bit_length())for v in raster);key='rd_variant_'+suffix;path='textures/ui_rd_variant_'+suffix+'.t3x'
  out.append('{'+','.join([json.dumps(key),json.dumps(path),f'{w}.f',f'{h}.f',f'{raster[0]/pad[0]:.9f}f',f'{raster[1]/pad[1]:.9f}f',json.dumps(text),'0','0',str(pad[0]*pad[1]*4)])+'},')
  records.append(dict(key=key,path=path,text=text,logical=[w,h],raster=list(raster),padded=list(pad)));seen.add(text)
 assert seen==texts,(seen,texts)
 header.write_text('\n'.join(out)+'\n')
 if not a.metadata_only:
  for r in records:
   image=rendered[r['text']].convert('RGBa').resize(tuple(r['raster']),Image.Resampling.LANCZOS).convert('RGBA');canvas=Image.new('RGBA',tuple(r['padded']));canvas.paste(image,(0,0));png=a.output/Path(r['path']).with_suffix('.png');png.parent.mkdir(parents=True,exist_ok=True);canvas.save(png);subprocess.run([str(tool('tex3ds')),'-f','rgba8','-z','lz11','-o',str(png.with_suffix('.t3x')),str(png)],check=True,stdout=subprocess.DEVNULL)
 (a.output/'label-plan.json').write_text(json.dumps(dict(metadataOnly=a.metadata_only,font=str(font),rows=records,textureEncodingRun=not a.metadata_only,needsEncodingBeforePublication=a.metadata_only),ensure_ascii=False,indent=2)+'\n')
 print('PASS',len(records),'variant label definitions;', 'metadata only, no textures generated'if a.metadata_only else 'textures prepared')
if __name__=='__main__':main()
