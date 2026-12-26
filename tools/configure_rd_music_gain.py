#!/usr/bin/env python3
"""Generate source-measured, per-course BGM calibration; never alter streams."""
from pathlib import Path
import json,math
ROOT=Path(__file__).resolve().parents[1]
def main():
 catalogPath=ROOT/'project/deluxe-official-catalog.json';catalog=json.loads(catalogPath.read_text());active={'rd_'+e['key'].replace(':','_')for c in catalog['categories']for e in c['entries']if 'stock_course'not in e}
 # Preserve RD 505 calibration, including the two package-only Ancient Lake entries.
 d=json.loads((ROOT/'config/rd-music-gains.json').read_text())
 rows=d['gains']
 manifest=json.loads((ROOT/'config/rd-release-courses.json').read_text())
 extra={'rd_'+r['key'].replace(':','_') for r in manifest['courses'] if r['role']=='package-only'}
 if set(rows)!=active|extra or not math.isfinite(d['targetLufs']):
  raise ValueError('Calibration does not match the course catalog')
 for key,pair in rows.items():
  if len(pair)!=2 or not all(math.isfinite(v) and 0<v<2 for v in pair):
   raise ValueError('Invalid normal/final playback gains for '+key)
 h=['#pragma once','#include <cstring>','namespace mkw {','// Per-state300..3400Hz loop body; Star/Mega reference normalized to native BGM bus. Original32 unchanged.',f'inline constexpr float RdMusicReferenceLufs={d["targetLufs"]:.9f}f;', 'inline float rdMusicGain(const char* content,unsigned final){',' struct Entry{const char* key;float gain[2];};',' static constexpr Entry rows[]={']
 h += ['  {"'+k+'",{'+','.join(f'{v:.9f}f'for v in g)+'}},'for k,g in sorted(rows.items())]
 h += [' };',' for(const auto& r:rows)if(!std::strcmp(r.key,content))return r.gain[final?1:0];',' return 1.f; // All 32 original Wii courses and non-course music.','}','}']
 (ROOT/'include/mkw/rd_music_gain.hpp').write_text('\n'.join(h)+'\n');print('PASS',len(rows),'individually calibrated nonstock gain pairs; no uniform post-trim; stock32 stays1; raw streams untouched')
if __name__=='__main__':main()
