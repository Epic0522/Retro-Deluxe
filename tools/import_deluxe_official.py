#!/usr/bin/env python3
"""Select Mario Kart series courses from the supplied Deluxe X distribution."""
import argparse
import json
import struct
from pathlib import Path
from import_retro_deluxe import bmg_messages, digest, read_config, require
from reuse_wii_courses import apply_wii_sources

ROOT = Path(__file__).resolve().parents[1]
PLATFORMS = {'SNES', 'N64', 'GBA', 'GCN', 'DS', 'Wii', '3DS', 'SW', 'SW2', 'Tour', 'RMX', 'GP', 'GP2', 'GPDX'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('distribution', type=Path)
    args = parser.parse_args()
    source = args.distribution.resolve() / 'mkwdx'
    config = source / 'Binaries/Config.pul'
    catalog = read_config(config, 'dx')
    data = config.read_bytes()
    bmg_offset = struct.unpack_from('>I', data, 16)[0]
    bmg_size = struct.unpack_from('>I', data, bmg_offset + 8)[0]
    messages = bmg_messages(data[bmg_offset:bmg_offset + bmg_size])
    selected = []
    excluded = []
    for entry in catalog['entries']:
        platform = entry['name'].split()[0]
        official = entry['index'] < 203 and (platform in PLATFORMS or entry['name'].startswith('Wii U '))
        requested_dkr = entry['index'] == 203 and entry['name'] == 'DKR Ancient Lake'
        if not official and not requested_dkr:
            excluded.append(entry)
            continue
        archive = source / 'Tracks' / f"{entry['index']}.szs"
        require(archive.is_file(), 'Missing selected archive ' + str(archive))
        variants = list(archive.parent.glob(f"{entry['index']}_*.szs"))
        require(not entry['variant'] and not variants, 'Unreviewed Deluxe variant mapping')
        selected.append({**entry, 'archive': str(archive), 'archive_sha256': digest(archive),
                         'source_index': entry['index'], 'index': len(selected),
                         'cup_index': len(selected) // 4, 'cup_row': len(selected) % 4,
                         'cup_name': messages[0x10000 + entry['cup_index']]['text'],
                         'source_cup_index': entry['cup_index']})
    # The MK series block ends at 202. Dad also selected Ancient Lake at 203.
    require([e['source_index'] for e in selected] == list(range(204)),
            'Official course block changed and needs review')
    apply_wii_sources(selected)
    previous = json.loads((ROOT / 'build/retro-deluxe-6.13.4/catalog.json').read_text())
    battle = next(c for c in previous['categories'] if c['category'] == 'bt')
    path = ROOT / 'project/deluxe-official-catalog.json'
    result = {'game': 'Retro Deluxe', 'course_source': 'Wii original 32 and Deluxe X 172 including requested DKR Ancient Lake',
              'source_root': str(source), 'config_sha256': digest(config),
              'music_root': str(source / 'CTBRSTM'), 'record_namespace': 'rd-dx1',
              'categories': [{'category': 'dx', 'cups': 51, 'tracks': len(selected),
                              'variants': 0, 'entries': selected}, battle],
              'excluded_races': [{'source_index': e['index'], 'name': e['name']} for e in excluded],
              'variant_status': 'Config has zero variants and no selected index_variant archives exist; standard editions selected',
              'battle_policy': 'Retain existing RD battle content without extending it',
              'ui_policy': 'Retain existing Wii UI, title and Retro Deluxe identity'}
    path.write_text(json.dumps(result, indent=2, ensure_ascii=False) + '\n')
    print('Selected', len(selected), 'official Mario Kart races;', len(excluded), 'other races excluded')


if __name__ == '__main__':
    main()
