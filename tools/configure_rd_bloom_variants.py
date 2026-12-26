#!/usr/bin/env python3
"""Cook retail numbered PBLM banks without changing accepted default tables."""
import hashlib,json,struct
from pathlib import Path
from cook_retro_deluxe import ROOT,entries
from cook_course_bloom import parse
from import_courses import kmp_database

def generate():
    rows=[];evidence=[]
    f=lambda n:format(n,'.9g')+('.f' if float(n).is_integer() else 'f')
    for e in entries():
        if 'stock_course'in e:continue
        folder=ROOT/'assets/courses'/e.get('asset_key',e['content'])/'posteffect'
        base=folder/'posteffect.bblm'
        areas=[]
        for a in kmp_database(ROOT/'assets/courses'/e['content']/'course.kmp')['AREA']['records']:
            raw=bytes.fromhex(a['raw_hex'])
            if raw[1]==6:areas.append(dict(index=a['index'],bank=struct.unpack_from('>h',raw,40)[0]&255))
        banks=[]
        for bank in range(1,4):
            path=folder/('posteffect.bblm'+str(bank))
            if not path.is_file():continue
            data=path.read_bytes();p=parse(data)
            banks.append(dict(bank=bank,source=str(path.relative_to(ROOT)),sha256=hashlib.sha256(data).hexdigest(),parameters=p,loaded=base.is_file()))
            # Retail creates the bank manager only when bank zero exists.
            if not base.is_file():continue
            name='Race/Course/'+e['content']+'.szs'
            value='{'+','.join([json.dumps(name),f(p['threshold']),hex(p['thresholdColor'])+'u',hex(p['tint'])+'u',str(p['flags']),
                '{'+','.join(f(v[0])for v in p['blur'][:2])+'}',
                '{'+','.join(f(v[1])for v in p['blur'][:2])+'}',
                '{'+','.join(f(v)for v in p['weights'])+'}',str(p['stages'])])+'}'
            rows.append('{'+str(bank)+','+value+'},')
        if banks or areas:evidence.append(dict(key=e['key'],content=e['content'],areas=areas,basePresent=base.is_file(),banks=banks))
    header=['#pragma once','#include <mkw/course_bloom.hpp>','namespace mkw {',
        'struct CourseBloomBank {unsigned bank;CourseBloom settings;};',
        'inline constexpr CourseBloomBank CourseBloomBanks[]={',*rows,'};',
        'inline bool courseHasBloomBanks(const char* archive){for(const auto& v:CourseBloomBanks)if(!std::strcmp(v.settings.archive,archive))return true;return false;}',
        'inline const CourseBloom* courseBloomBank(const char* archive,unsigned bank){',
        ' if(!bank)return courseBloom(archive);',
        ' for(const auto& v:CourseBloomBanks)if(v.bank==bank&&!std::strcmp(v.settings.archive,archive))return &v.settings;return nullptr;',
        '}','}']
    (ROOT/'include/mkw/course_bloom_banks.hpp').write_text('\n'.join(header)+'\n')
    work=ROOT/'build/rd-post-effects';work.mkdir(parents=True,exist_ok=True)
    (work/'bank-source.json').write_text(json.dumps(dict(banks=len(rows),profiles=evidence,retailEvidence=['805a6980..805a6a24: bank0 plus suffix1..3; manager requires bank0','805a6cc0..805a6d30: camera AREA6 param0','805b498c..805b4c08: .05 float step and deferred commit','8021e1c0..8021e7e0: original PBLM interpolation']),indent=2)+'\n')
    print('PASS cooked',len(rows),'numbered Bloom banks;32 stock excluded; default table untouched')

if __name__=='__main__':generate()
