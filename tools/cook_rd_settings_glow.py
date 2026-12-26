#!/usr/bin/env python3
"""Restore native radio text-light metadata without recooking menu textures."""
import argparse
import json
import re
from pathlib import Path
import cook_menu_ui as native

ROOT=Path(__file__).resolve().parents[1]

def main():
 parser=argparse.ArgumentParser()
 parser.add_argument('--source-root',type=Path,required=True)
 parser.add_argument('--receipt',type=Path,required=True)
 args=parser.parse_args()
 native.ROOT=args.source_root
 native.UI=args.source_root/'assets/menu-ui/MenuSingle'
 native.OUT=ROOT/'sd-card/3ds/rd-3ds'
 for family,layout in [('rule_base','common_w023_rule_menu'),('rule_option','common_w024_rule_icon'),('rule_chosen','common_w024_rule_icon')]:
  for group in ['SelectIn','OK']:
   native.bake_ok_glows(family,'MenuSingle/control/blyt/'+layout+'.brlyt',[],[],group)
 assert not native.records,'Native radio glows should only use existing text glyphs'
 header=ROOT/'include/mkw/menu_assets.hpp'
 source=header.read_text()
 pane_rows=[]
 for panel,panes in native.pane_records.items():
  family=panel.rsplit('_',1)[0]
  for name,pane in panes.items():
   old=re.search(r'^\{"'+re.escape(family)+r'_select","'+re.escape(name)+r'",(.*)$',source,re.M)
   assert old,(panel,name)
   fields=old.group(1).split(',')
   x,y,right,bottom=pane['rect'];fw,fh=pane['fontSize']
   values=[json.dumps(panel),json.dumps(name),*[f'{v:.8f}f'for v in[x,y,right-x,bottom-y,fw,fh]],str(pane['textAlign']),str(pane['textPosition']),fields[8],fields[9],f'{pane["alpha"]:.8f}f',f'{pane["z"]:.8f}f','{0xffffffffu,0xffffffffu,0xffffffffu,0xffffffffu}',str(pane['visible']).lower()]
   pane_rows.append('{'+','.join(values)+'},')
 glow_rows=[]
 for glow in native.glow_records:
  colors=['0x'+''.join(f'{max(0,min(255,c)):02x}'for c in rgba)+'u'for rgba in glow['materialColors']]
  values=[*[json.dumps(glow[k])for k in['panel','pane','key','group']],str(glow['variant']),str(glow['blend']),*[f'{v:.8f}f'for v in glow['pivot']],'{'+','.join(colors)+'}']
  glow_rows.append('{'+','.join(values)+'},')
 for table,rows,prefixes in [('UiPanes',pane_rows,list(native.pane_records)),('UiGlows',glow_rows,['rule_base','rule_option','rule_chosen'])]:
  start=source.index('inline constexpr '+('UiPaneInfo'if table=='UiPanes'else'UiGlowInfo')+' '+table+'[]={')
  begin=source.index('\n',start)+1;end=source.index('\n};',begin)
  existing=[row for row in source[begin:end].splitlines()if not any(row.startswith('{'+json.dumps(prefix)+',')for prefix in prefixes)]
  source=source[:begin]+'\n'.join(existing+rows)+source[end:]
 header.write_text(source)
 args.receipt.write_text(json.dumps(dict(sourceRoot=str(args.source_root),sources=native.evidence,glows=native.glow_records,panes=native.pane_records,newTextures=0,paneRows=len(pane_rows),glowRows=len(glow_rows)),indent=2)+'\n')
 print('Restored',len(pane_rows),'native text-light panes and',len(glow_rows),'glow bindings; no texture changes')

if __name__=='__main__':main()
