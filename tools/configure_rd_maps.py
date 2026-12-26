#!/usr/bin/env python3
"""Emit map metadata for the successfully baked RD maps."""
import json
from cook_retro_deluxe import entries,ROOT


def main():
    rows=[]
    f=lambda v:format(v,'.9g')+('.f' if float(v).is_integer() else 'f')
    for entry in entries():
        path=ROOT/'build/rd-maps'/(entry['content']+'.json')
        if not path.is_file():
            rows.append('{}')
            continue
        p=json.loads(path.read_text())
        fields=[json.dumps(p['texture']),json.dumps(p['overview']),*(f(v)for v in p['frame']),
                *(str(v)for v in p['size']),*(str(v)for v in p['overviewSize']),f(p['unitsPerPixel']),
                '{'+','.join(f(v)for v in p['startLeft'])+'}','{'+','.join(f(v)for v in p['startRight'])+'}']
        rows.append('{'+','.join(fields)+'}')
    lines=['#pragma once','#include <mkw/race_map_assets.hpp>','namespace mkw {',
           'inline constexpr RaceMapCourse RdMapCourses[]={',',\n'.join(rows),'};','}']
    (ROOT/'include/mkw/rd_map_assets.hpp').write_text('\n'.join(lines)+'\n')
    print('Map metadata',sum(r!='{}' for r in rows),'/',len(rows))


if __name__=='__main__':main()
