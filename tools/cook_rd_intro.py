#!/usr/bin/env python3
"""Extend the retained original intro layout with RD names and source-font glyphs."""
import json,re
from cook_retro_deluxe import ROOT,entries
from configure_retro_deluxe import course_display_name
from cook_race_flow import font_glyphs,pack_atlas,texture_file


def main():
    rows=entries();p=ROOT/'include/mkw/race_intro_layout.hpp';s=p.read_text()
    names=[course_display_name(e) for e in rows]
    cups=list(dict.fromkeys(e['cup_name'] for e in rows if e['category']!='bt' and not e['variant']))
    strings=re.findall(r'"((?:[^"\\]|\\.)*)"',s)
    chars=''.join(names+cups+[json.loads('"'+v+'"')for v in strings])+'0123456789'
    info,glyphs=font_glyphs(ROOT/'assets/rd-ui/Font/kart_kanji_font.brfnt',chars.replace('%',''),preserve_ink='1')
    atlas,rects=pack_atlas({c:g['image']for c,g in glyphs.items()})
    if max(atlas.size)>1024:raise ValueError('Intro font exceeds the supported texture size')
    out=ROOT/'build/rd-intro';(out/'textures').mkdir(parents=True,exist_ok=True)
    texture_file(atlas,'intro_font',out,'la4')
    lines=['inline constexpr FlowGlyph IntroGlyphs[]={']
    for c in sorted(glyphs):
        x,y,_,_=rects[c];g=glyphs[c];escaped='\\'+c if c in "'\\"else c
        lines.append(f"{{u'{escaped}',{x},{y},{g['width']},{g['left']},{g['advance']}}},")
    lines+=['};',f'inline constexpr FlowFont IntroFont{{0,{atlas.width},{atlas.height},{info["cellH"]},{info["width"]},{info["height"]},{info["linefeed"]},IntroGlyphs,{len(glyphs)}}};']
    a=s.index('inline constexpr FlowGlyph IntroGlyphs[]=');b=s.index('inline constexpr const char* IntroCourseNames[]=',a)
    s=s[:a]+'\n'.join(lines)+'\n'+s[b:]
    s=re.sub(r'inline constexpr const char\* IntroCourseNames\[\]=\{[^\n]*',lambda _: 'inline constexpr const char* IntroCourseNames[]={'+','.join(json.dumps(v,ensure_ascii=False)for v in names)+'};',s)
    s=re.sub(r'inline constexpr const char\* IntroCupNames\[\]=\{[^\n]*',lambda _: 'inline constexpr const char* IntroCupNames[]={'+','.join(json.dumps(v)for v in cups)+'};',s)
    p.write_text(s)
    (out/'receipt.json').write_text(json.dumps(dict(glyphs=len(glyphs),size=atlas.size,courses=len(names),cups=len(cups)),indent=2)+'\n')
    print('RD intro',len(names),'names',len(glyphs),'glyphs',atlas.size)


if __name__=='__main__':main()
