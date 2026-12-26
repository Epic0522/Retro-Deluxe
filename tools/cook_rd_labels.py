#!/usr/bin/env python3
"""Cook imported RD names with the original Wii font and menu raster scale."""
import json,math
from pathlib import Path
from PIL import Image
from cook_retro_deluxe import entries,ROOT
from cook_race_hud import font_strings
from cook_race_items import cook_image_sprite
from configure_retro_deluxe import variant_labels


def main():
    rows=entries()
    labels=list(dict.fromkeys([e.get('display_name',e['name'])for e in rows]+[
        e.get('cup_name', 'Battle'+f" Cup {e['cup_index']+1}")for e in rows]+[
        'Y Change variant','Retro Deluxe '+(ROOT/'VERSION').read_text().strip(),'Versions','Original','Remake']+
        [e['name']for e in rows if not e['variant']]+variant_labels(rows)+
        [kind+' '+str(n) for kind in ['Original','Remake','Alt'] for n in range(1,9)]))
    font=ROOT/'assets/race-ui/Font/kart_kanji_font.brfnt'
    if not font.exists():font=ROOT.parent/'mkw-3ds-build/builder/assets/race-ui/Font/kart_kanji_font.brfnt'
    rendered=font_strings(font,labels)
    out=ROOT/'build/rd-labels';out.mkdir(parents=True,exist_ok=True)
    records=[];lines=[]
    for i,text in enumerate(labels):
        image=rendered[text]
        logical=image.size
        raster=(max(1,math.ceil(logical[0]*18/51)),18)
        image=image.convert('RGBa').resize(raster,Image.Resampling.LANCZOS).convert('RGBA')
        result=cook_image_sprite(image,f'ui_rd_label_{i:04d}',out)
        result['width'],result['height']=logical
        records.append(dict(text=text,**result))
        lines.append('{'+','.join([json.dumps(f'rd_label_{i:04d}'),json.dumps(result['path']),*(str(result[k])+'.f'for k in ['width','height']),*(format(result[k],'.9f')+'f'for k in ['u','v']),json.dumps(text,ensure_ascii=False),'0','0',str(result['padded'][0]*result['padded'][1]*4)])+'},')
    (ROOT/'include/mkw/rd_menu_labels.inc').write_text('\n'.join(lines)+'\n')
    header=ROOT/'include/mkw/menu_assets.hpp';s=header.read_text()
    if '#include <mkw/rd_menu_labels.inc>' not in s:s=s.replace('#include <mkw/menu_record_text.inc>','#include <mkw/menu_record_text.inc>\n#include <mkw/rd_menu_labels.inc>')
    header.write_text(s)
    (out/'receipt.json').write_text(json.dumps(records,ensure_ascii=False,indent=2)+'\n')
    # A shorter catalog must not leave old numbered textures in the overlay.
    active={r['path'] for r in records}
    for path in (out/'textures').glob('ui_rd_label_*.t3x'):
        if str(path.relative_to(out)) not in active:
            path.unlink()
            image=path.with_suffix('.png')
            if image.is_file():image.unlink()
    print('RD menu names',len(records))


if __name__=='__main__':main()
