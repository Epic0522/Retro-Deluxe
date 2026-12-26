#!/usr/bin/env python3
"""Append only the two new Mushroom Bridge labels, preserving existing IDs."""
import json
from pathlib import Path
from cook_retro_deluxe import ROOT
from cook_race_hud import font_strings
from cook_race_items import cook_image_sprite

def main():
 texts=['Original Alt','GCN Mushroom Bridge (Original Alt)'];font=ROOT/'assets/rd-ui/Font/kart_kanji_font.brfnt';rendered=font_strings(font,texts)
 out=ROOT/'build/rd-bridge-labels';out.mkdir(exist_ok=True);records=[];lines=[]
 for i,text in enumerate(texts):
  result=cook_image_sprite(rendered[text],f'ui_rd_bridge_label_{i}',out);records.append(dict(text=text,**result))
  lines.append('{'+','.join([json.dumps(f'rd_bridge_label_{i}'),json.dumps(result['path']),*(str(result[k])+'.f'for k in ['width','height']),*(format(result[k],'.9f')+'f'for k in ['u','v']),json.dumps(text),'0','0',str(result['padded'][0]*result['padded'][1]*4)])+'},')
 header=ROOT/'include/mkw/rd_menu_labels.inc';s='\n'.join(x for x in header.read_text().splitlines()if 'rd_bridge_label_'not in x);header.write_text(s+'\n'+'\n'.join(lines)+'\n');(out/'receipt.json').write_text(json.dumps(records,indent=2)+'\n');print('PASS two bridge labels appended; existing labels retained')
if __name__=='__main__':main()
