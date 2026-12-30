#!/usr/bin/env python3
"""Generate RD lighting/fog/bloom tables from the selected course resources."""
import json
from pathlib import Path
from cook_course_lighting import archive,parse_blight,parse_blmap,parse_bfg,header
from cook_course_bloom import parse as parse_bloom


def main():
    from cook_retro_deluxe import entries,ROOT,OUT
    common=archive(OUT/'Race/Common.szs')
    get_common=lambda name:common.get(name) or common['./'+name]
    rows=[];blooms=[];errors=[]
    for entry in entries():
        folder=ROOT/'assets/courses'/entry.get('asset_key',entry['content'])/'posteffect'
        try:
            if 'stock_course' in entry:
                original={str(Path(name)):data for name,data in archive(Path(entry['archive'])).items()}
                read=lambda name:original.get('posteffect/'+name)
            else:
                read=lambda name:(folder/name).read_bytes() if (folder/name).is_file() else None
            light=read('posteffect.blight');lmap=read('posteffect.blmap');fog=read('posteffect.bfg')
            result=parse_blight(light or get_common('lightset/default.blight'))
            result['textures']=parse_blmap(lmap or get_common('lightset/default.blmap'))['textures']
            result['fog']=parse_bfg(fog) if fog else [{'type':4,'start':1000.,'end':100000.,'color':[255]*4,'enabled':False,'fade':0.}]
            name='Race/Course/'+entry['content']+'.szs';rows.append((name,result))
            bloom=read('posteffect.bblm')
            if bloom:blooms.append((name,parse_bloom(bloom)))
        except Exception as error:errors.append(dict(key=entry['key'],error=str(error)))
    (ROOT/'build/rd-full/lighting.json').write_text(json.dumps(dict(lighting=rows,bloom=blooms,errors=errors),indent=2)+'\n')
    if errors:raise ValueError(str(errors))
    (ROOT/'include/mkw/course_lighting.hpp').write_text(header(rows))
    (ROOT/'include/mkw/course_bloom.hpp').write_text(bloom_header(blooms))
    print('Lighting',len(rows),'bloom',len(blooms))
    from configure_rd_bloom_variants import generate
    generate()
    from configure_rd_dof import generate as generate_dof
    generate_dof()


def bloom_header(blooms):
    f=lambda v:format(v,'.9g')+('.f' if float(v).is_integer() else 'f')
    lines=['#pragma once','#include <cstdint>','#include <cstring>','namespace mkw {',
        'struct CourseBloom {const char* archive;float threshold;uint32_t thresholdColor,tint;unsigned flags;float strength[2],intensity[2],weight[2];unsigned stages=2;bool enabled()const{return weight[0]>0||((flags&1)&&weight[1]>0);}};',
        'inline constexpr CourseBloom CourseBlooms[]={']
    if not blooms:
        lines.append('{"",0,0,0,0,{},{},{}},')
    for name,p in blooms:
        lines.append('{'+','.join([json.dumps(name),f(p['threshold']),hex(p['thresholdColor'])+'u',hex(p['tint'])+'u',str(p['flags']),
            '{'+','.join(f(pair[0])for pair in p['blur'][:2])+'}',
            '{'+','.join(f(pair[1])for pair in p['blur'][:2])+'}',
            '{'+','.join(f(v)for v in p['weights'])+'}',str(p['stages'])])+'},')
    lines+=['};','inline const CourseBloom* courseBloom(const char* archive){for(const auto& b:CourseBlooms)if(!std::strcmp(b.archive,archive))return &b;return nullptr;}','}']
    return '\n'.join(lines)+'\n'


if __name__=='__main__':main()
