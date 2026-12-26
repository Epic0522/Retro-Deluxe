#!/usr/bin/env python3
"""Merge validated DX8.1 LE-CODE member records into the current official catalog."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil

ROOT = Path(__file__).resolve().parents[1]
ORIGINAL, REMAKE, ALT = 1, 2, 4


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def payload(files):
    return {name.removeprefix('./'): sha for name, sha in files.items()
            if not Path(name).name.startswith('._') and Path(name).name != '.DS_Store'}


def source_type(group, member):
    label = member['name'].removeprefix(group['title']).strip().lower()
    if label == '(original)' or not label or label == '(summer)':
        return ORIGINAL
    if (group['title'].startswith('Wii ') and not group['title'].startswith('Wii U ')) or label in {'(night)', '(winter)', '(autumn)', '(spring)', '(detroit)'}:
        return ALT
    return REMAKE


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('inventory', type=Path)
    args = parser.parse_args()
    work = args.inventory.resolve()
    catalog_path = ROOT / 'project/deluxe-official-catalog.json'
    if json.loads(catalog_path.read_text()).get('dx81_primary_policy'):
        raise ValueError('DX8.1-primary catalog is active; reimport would restore retired DX10 courses')
    # Re-running an import starts from its recorded base, never from appended variants.
    before = work / 'before/project/deluxe-official-catalog.json'
    catalog = json.loads(before.read_text())
    category = next(c for c in catalog['categories'] if c['category'] == 'dx')
    bases = {e['index']: e for e in category['entries'] if not e['variant']}
    groups = json.loads((work / 'extract-groups.json').read_text())
    members = {r['slot']: r for r in json.loads((work / 'member-fingerprints.json').read_text())}
    current = {r['base_index']: payload(r['files']) for r in json.loads((work / 'current-fingerprints.json').read_text())}
    music = {r['slot']: r for r in json.loads((work / 'music-extraction-receipt.json').read_text())['members']}
    # LE-CODE stores the retail normal-stream sound ID, not a course index.
    streams = [0x7d,0x77,0x79,0x8b,0x7b,0x7f,0x81,0x83,0x75,0x87,0x8d,0x8f,0x91,0x93,0x89,0x85,
               0xa5,0xa7,0xa9,0xab,0xad,0xb1,0xb3,0xaf,0x99,0x97,0x9f,0x9d,0xa3,0xa1,0x9b,0x95,
               0xb5,0xb7,0xbb,0xb9,0xbd,0xbf,0xc1,0xc3,0xc5,0xc7]
    music_slots = {sound: i for i, sound in enumerate(streams)}
    for base in bases.values():
        base['variant_type'] = ORIGINAL
    added, mapping = [], []
    categorized = set()
    audio_root = ROOT / 'sd-card/3ds/rd-3ds/audio/tracks'
    audio_root.mkdir(parents=True, exist_ok=True)
    inputs = ROOT / 'data/deluxe-8.1/Tracks'
    inputs.mkdir(parents=True, exist_ok=True)
    for group in groups:
        base = bases[group['base_index']]
        source_members = group['members']
        parent_files = current[base['index']]
        exact = [m for m in source_members if payload(members[m['slot']]['files']) == parent_files]
        scores = []
        for member in source_members:
            files = payload(members[member['slot']]['files'])
            score = sum(weight for name, weight in [('course_model.brres',4),('course.kcl',3),('vrcorn_model.brres',1)]
                        if name in files and files[name] == parent_files.get(name))
            scores.append((score, member))
        best_score, closest = max(scores, key=lambda row: row[0])
        if 'stock_course' in base:
            base_type = ORIGINAL
        elif exact or best_score >= 3:
            base_type = source_type(group, exact[0] if exact else closest)
        else:
            # Dad identified the retained DX10 versions as the remake baseline.
            base_type = ORIGINAL if group['title'] == 'Wii U Animal Crossing' else REMAKE
        if group.get('force_alt') and base['index'] in categorized:
            base_type = base['variant_type']
        base['variant_type'] = base_type
        categorized.add(base['index'])
        base['display_name'] = base['name'] + (' (Original)' if base_type == ORIGINAL else ' (Remake)' if base_type == REMAKE else ' (Alt)')
        for member in source_members:
            slot = member['slot']
            source = members[slot]
            source_files = payload(source['files'])
            archive = Path(source['path'])
            if not archive.is_absolute():
                archive = ROOT / archive
            audio = Path(music[slot]['normal'])
            if not audio.is_absolute():
                audio = ROOT / audio
            if digest(archive) != source['sha256'] or digest(audio) != music[slot]['sha256']:
                raise ValueError('Changed extracted input at LE slot ' + hex(slot))
            destination = audio_root / f'{slot:03x}.brstm'
            if not destination.exists() or digest(destination) != music[slot]['sha256']:
                shutil.copy2(audio, destination)
            normal = f'audio/tracks/{slot:03x}.brstm'
            same = member in exact
            if same:
                base.update(music_normal=normal, music_final='', source_le_slot=slot,
                            source_variant_name=member['name'])
                key = base['key']
                kind = base_type
            else:
                kind = ALT if group.get('force_alt') else source_type(group, member)
                # Preserve a differing older remake as an alt of the current remake.
                if (kind == REMAKE and base_type == REMAKE) or len(source_members) == 1:
                    kind = ALT
                variant = 1 + sum(e['index'] == base['index'] for e in added)
                entry = dict(base)
                for field in ['stock_course','asset_key','resource_source','deluxe_archive','deluxe_archive_sha256']:
                    entry.pop(field, None)
                target = inputs / f'{slot:03x}.szs'
                if not target.exists() or digest(target) != source['sha256']:
                    shutil.copy2(archive, target)
                label = member['name']
                if kind == ALT and (source_type(group, member) == REMAKE or len(source_members) == 1):
                    suffix = member['name'][len(group['title']):].strip(' ()')
                    label = base['name'] + ' (DX8.1 ' + (suffix + ' ' if suffix else '') + 'Alt)'
                entry.update(key=f"dx:{base['index']}:{variant}", variant=variant,
                             name=label, display_name=label, filename=f'{slot:03x}',
                             archive=str(target), archive_sha256=source['sha256'],
                             native_slot=member['property'], music_slot=music_slots[member['music']],
                             music_normal=normal, music_final='', variant_type=kind,
                             source_le_slot=slot, source_variant_name=member['name'],
                             source_edition='DX8.1')
                added.append(entry)
                key = entry['key']
            mapping.append(dict(base=base['index'], slot=slot, key=key, type=kind,
                                source_name=member['name'], reused_current=same,
                                normal=normal, normal_sha256=music[slot]['sha256'],
                                different_files=sorted(name for name in parent_files.keys() | source_files.keys()
                                                       if parent_files.get(name) != source_files.get(name))))
    category['entries'].extend(added)
    category['variants'] = len(added)
    output = json.dumps(catalog, ensure_ascii=False, indent=2) + '\n'
    temporary = catalog_path.with_suffix('.json.next')
    temporary.write_text(output)
    temporary.replace(catalog_path)
    result = dict(added=len(added), reused=sum(row['reused_current'] for row in mapping),
                  original=sum(e['variant_type']==ORIGINAL for e in added),
                  remakes=sum(e['variant_type']==REMAKE for e in added),
                  alts=sum(e['variant_type']==ALT for e in added), mapping=mapping)
    (work / 'import-receipt.json').write_text(json.dumps(result, ensure_ascii=False, indent=2)+'\n')
    print({key: value for key, value in result.items() if key != 'mapping'})


if __name__ == '__main__':
    main()
