#!/usr/bin/env python3
"""Cook the merged RT/CT/BT cup icons in Pulsar's source order."""
import json
from cook_retro_deluxe import ROOT,entries
from cook_race_items import decode_tpl,cook_image_sprite


def main():
    out=ROOT/'build/rd-cups';out.mkdir(parents=True,exist_ok=True)
    lines=[];records=[]
    rows=entries()
    race_cups=(sum(e['category']!='bt' and not e['variant'] for e in rows)+3)//4
    battle_cups=(sum(e['category']=='bt' and not e['variant'] for e in rows)+3)//4
    for index in range(race_cups+battle_cups):
        source_index=index if index<race_cups else 79+index-race_cups
        source_root=ROOT/'assets/deluxe-cup-source/button/timg' if index<race_cups else ROOT/'assets/rd-ui/UIAssets/button/timg'
        source=source_root/f'icon_{source_index:03d}.tpl'
        r=cook_image_sprite(decode_tpl(source),f'ui_rd_cup_{index}',out)
        records.append(dict(index=index,source=str(source.relative_to(ROOT)),**r))
        lines.append('{'+','.join([json.dumps(f'rd_cup_icon_{index}'),json.dumps(r['path']),*(str(r[k])+'.f'for k in ['width','height']),*(format(r[k],'.9f')+'f'for k in ['u','v']),'""','0','0',str(r['padded'][0]*r['padded'][1]*4)])+'},')
    (ROOT/'include/mkw/rd_cup_icons.inc').write_text('\n'.join(lines)+'\n')
    header=ROOT/'include/mkw/menu_assets.hpp';s=header.read_text()
    if '#include <mkw/rd_cup_icons.inc>' not in s:s=s.replace('#include <mkw/menu_record_text.inc>','#include <mkw/menu_record_text.inc>\n#include <mkw/rd_cup_icons.inc>')
    header.write_text(s)
    (out/'receipt.json').write_text(json.dumps(records,indent=2)+'\n')
    print('RD cup icons',len(records))


if __name__=='__main__':main()
