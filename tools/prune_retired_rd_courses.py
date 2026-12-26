#!/usr/bin/env python3
"""Remove retired game files using forward cooker dependencies, never PAK readback."""
import argparse
import hashlib
import json
import re
import shutil
from pathlib import Path
import struct
from cook_retro_deluxe import ROOT, OUT, entries
from gx_material import GMDL_SUBMESH_BYTES
from model_sources import visual_entry


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(8*1024*1024), b''):
            h.update(block)
    return h.hexdigest()


def dependencies(content, bindings):
    files = set()
    def add(name):
        assert not Path(name).is_absolute() and '..' not in Path(name).parts
        files.add(name)
    def model(name):
        relative = 'models/'+name+'.gmdl'
        if relative in files:
            return
        add(relative)
        with (OUT/relative).open('rb') as stream:
            header = stream.read(24)
            magic, version, nv, ni, ns, nt = struct.unpack('<4s5I', header)
            assert magic == b'GMDL' and version in GMDL_SUBMESH_BYTES
            stream.seek(24+ns*GMDL_SUBMESH_BYTES[version])
            names = stream.read(64*nt)
        for n in range(nt):
            add('textures/'+names[n*64:(n+1)*64].split(b'\0')[0].decode()+'.t3x')
    add('Race/Course/'+content+'.szs')
    add('packs/'+content+'.pak')
    add('packs/'+content+'.json')
    for suffix in ('.list', '_sky.list', '_visuals.list'):
        name = 'models/'+content+suffix
        add(name)
        path = OUT/name
        if not path.is_file():
            continue
        if suffix != '_visuals.list':
            for mesh in path.read_text().split():
                model(mesh)
        else:
            for line in path.read_text().splitlines():
                resource, label, mesh, bank = visual_entry(line)
                model(mesh)
                if bank != '-':
                    add('models/'+bank+'.dobj')
    add('models/'+content+'_water.bin')
    map_info = json.loads((ROOT/'build/rd-maps'/(content+'.json')).read_text())
    add(map_info['texture']);add(map_info['overview'])
    for row in bindings['maps']:
        if 'rd_'+row['key'].replace(':','_') == content:
            add(row['texture'])
            if row['theme'] >= 0:
                add(bindings['patterns'][row['theme']]['texture'])
    for profile in json.loads((ROOT/'build/rd-effects'/content/'course-effects.json').read_text()):
        name = 'textures/'+profile['bank']
        add(name)
        data = (ROOT/'build/rd-effects'/content/profile['bank']).read_bytes()
        count = struct.unpack_from('<I', data, 12)[0]
        for i in range(count):
            add('textures/'+data[20+40*i:52+40*i].split(b'\0')[0].decode()+'.t3x')
    return files


def plan():
    work = ROOT/'build/rd-dx81-primary'
    policy = json.loads((ROOT/'project/dx81-primary-policy.json').read_text())
    old = json.loads((work/'before/project/deluxe-official-catalog.json').read_text())
    old_bindings = json.loads((work/'before/build/rd-art-overview/bindings.json').read_text())
    new_bindings = json.loads((ROOT/'build/rd-art-overview/bindings.json').read_text())
    removed = {'rd_'+r['removed'].replace(':','_') for r in policy['replacements']}
    active = entries()
    required = set().union(*(dependencies(e['content'], new_bindings) for e in active))
    retired = set().union(*(dependencies(content, old_bindings) for content in removed))
    # Audio ownership comes from the declared source routes, not track names.
    def music(row):
        if 'stock_course' in row:
            return set()
        return {row[k] for k in ('music_normal','music_final') if row.get(k)}
    active_audio = set().union(*(music(e) for e in active))
    old_rows = [e for c in old['categories'] for e in c['entries']]
    old_rows = [e for e in old_rows if 'rd_'+e['key'].replace(':','_') in removed]
    retired_audio = set().union(*(music(e) for e in old_rows))
    def catalog_audio(path):
        result = []
        for line in path.read_text().splitlines():
            if not line.startswith('{"'):
                continue
            strings = [json.loads(s) for s in re.findall(r'"(?:[^"\\]|\\.)*"', line)]
            result.append(set(filter(None, strings[-2:])))
        return result
    old_audio = catalog_audio(work/'before/include/mkw/course_catalog.hpp')
    new_audio = catalog_audio(ROOT/'include/mkw/course_catalog.hpp')
    assert len(old_audio) == policy['before_count'] and len(new_audio) == policy['after_count']
    active_audio |= set().union(*new_audio)
    for index, key in enumerate(policy['legacy_keys']):
        if 'rd_'+key.replace(':','_') in removed:
            retired_audio |= old_audio[index]
    # The accepted movie atlases stay intact. Only unused standalone retired
    # streams can be removed; their existing build intermediates are preserved.
    movie_text = (ROOT/'include/mkw/menu_movie_assets.hpp').read_text()+(ROOT/'include/mkw/rd_movie_streams.inc').read_text()
    for content in removed:
        movie = 'movies/'+content+'.gmv'
        if movie not in movie_text:
            retired.add(movie)
    names = sorted((retired-required) | (retired_audio-active_audio))
    roots = [OUT, ROOT/'releases/RD-3DS-DeluxeX-Official-Test/SD卡根目录/3ds/rd-3ds']
    actions = []
    for root in roots:
        for name in names:
            path = root/name
            if path.is_file():
                actions.append(dict(root=str(root.relative_to(ROOT)), path=name, bytes=path.stat().st_size, sha256=sha(path)))
    result = dict(policy_sha256=sha(ROOT/'project/dx81-primary-policy.json'), removed_courses=sorted(removed),
        active_courses=len(active), shared_paths_preserved=sorted(retired & required),
        actions=actions, payloadReadback=False, originalInputsChanged=False)
    (work/'removal-plan.json').write_text(json.dumps(result, ensure_ascii=False, indent=2)+'\n')
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply', action='store_true')
    args = parser.parse_args()
    result = plan()
    if args.apply:
        # All active native archives and their packs must already be published.
        for prefix in {r['root'] for r in result['actions']}:
            root = ROOT/prefix
            for e in entries():
                for name in ('Race/Course/'+e['content']+'.szs', 'packs/'+e['content']+'.pak'):
                    assert (root/name).is_file(), str(root/name)
        for row in result['actions']:
            path = ROOT/row['root']/row['path']
            assert path.stat().st_size == row['bytes'] and sha(path) == row['sha256']
            if path.suffix == '.gmv':
                preserved = ROOT/'build/rd-dx81-primary/preserved-previews'/row['root']/row['path']
                preserved.parent.mkdir(parents=True, exist_ok=True)
                shutil.move(path, preserved)
                row['preserved_preview'] = str(preserved.relative_to(ROOT))
            else:
                path.unlink()
        result['applied'] = True
        assert all(not (ROOT/r['root']/r['path']).exists() for r in result['actions'])
        (ROOT/'build/rd-dx81-primary/removal.json').write_text(json.dumps(result, ensure_ascii=False, indent=2)+'\n')
    print('Removed' if args.apply else 'Planned', len(result['actions']), 'game files;',
          len(result['shared_paths_preserved']), 'shared dependency names preserved; no PAK readback')


if __name__ == '__main__':
    main()
