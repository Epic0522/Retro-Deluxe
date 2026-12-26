#!/usr/bin/env python3
"""Inventory a local Retro Deluxe distribution using its Pulsar v3 configuration."""
import argparse
import hashlib
import json
import re
import struct
import xml.etree.ElementTree as ET
from pathlib import Path, PurePosixPath


def digest(path):
    value = hashlib.sha256()
    with path.open('rb') as source:
        for block in iter(lambda: source.read(1024 * 1024), b''):
            value.update(block)
    return value.hexdigest()


def require(condition, message):
    if not condition:
        raise ValueError(message)


def bmg_messages(data):
    require(len(data) >= 32 and data[:8] == b'MESGbmg1', 'Invalid BMG header')
    size, count = struct.unpack_from('>II', data, 8)
    require(size <= len(data) and data[16] == 2, 'Invalid BMG length or encoding')
    blocks = {}
    position = 32
    for _ in range(count):
        require(position + 8 <= size, 'Truncated BMG block')
        tag, length = struct.unpack_from('>4sI', data, position)
        require(length >= 8 and position + length <= size, 'Invalid BMG block size')
        blocks[tag] = data[position:position + length]
        position += length
    require(all(tag in blocks for tag in (b'INF1', b'DAT1', b'MID1')), 'Missing BMG blocks')
    info, strings, identifiers = (blocks[tag] for tag in (b'INF1', b'DAT1', b'MID1'))
    entries, stride = struct.unpack_from('>HH', info, 8)
    require(stride >= 4 and 16 + entries * stride <= len(info), 'Invalid BMG entry table')
    require(16 + entries * 4 <= len(identifiers), 'Truncated BMG identifiers')
    messages = {}
    for index in range(entries):
        identifier = struct.unpack_from('>I', identifiers, 16 + index * 4)[0]
        position = 8 + struct.unpack_from('>I', info, 16 + index * stride)[0]
        text = bytearray()
        controls = []
        while True:
            require(position + 2 <= len(strings), 'Unterminated BMG string')
            word = strings[position:position + 2]
            if word == b'\0\0':
                break
            if word == b'\0\x1a':
                require(position + 3 <= len(strings), 'Truncated BMG command')
                length = strings[position + 2]
                require(length >= 4 and position + length <= len(strings), 'Invalid BMG command size')
                controls.append(strings[position:position + length].hex())
                position += length
            else:
                text.extend(word)
                position += 2
        require(identifier not in messages, 'Duplicate BMG identifier')
        messages[identifier] = {'text': text.decode('utf-16be'), 'controls': controls}
    return messages


def read_config(path, category):
    data = path.read_bytes()
    require(len(data) >= 36 and data[:4] == b'PULS', 'Invalid Pulsar header')
    version = struct.unpack_from('>i', data, 4)[0]
    offsets = struct.unpack_from('>3i', data, 8)
    require(version == 3, f'Unsupported Pulsar version {version}')
    require(list(offsets) == sorted(set(offsets)) and offsets[0] >= 36, 'Invalid section offsets')
    require(offsets[-1] + 32 <= len(data), 'Truncated Pulsar sections')
    sections = []
    for offset, tag, expected_version in zip(offsets[:2], (b'INFO', b'CUPS'), (1, 3)):
        magic, section_version, size = struct.unpack_from('>4sII', data, offset)
        require(magic == tag and section_version == expected_version, 'Unsupported section')
        require(size >= 12 and offset + size <= len(data), 'Invalid section length')
        sections.append((offset, size))
    require(sections[0][0] + sections[0][1] <= offsets[1], 'Overlapping INFO/CUPS')
    start, size = sections[1]
    require(start + size <= offsets[2] and size >= 28, 'Invalid CUPS extent')
    cup_count, regular_mode = struct.unpack_from('>HB', data, start + 12)
    total_variants = struct.unpack_from('>I', data, start + 24)[0]
    stored_count = ((cup_count + 1) & ~1) * 4
    count = cup_count * 4
    expected_size = 28 + stored_count * 10 + total_variants * 2
    require(size == expected_size, 'Unsupported CUPS layout')
    raw_tracks = [struct.unpack_from('>BBHI', data, start + 28 + i * 8) for i in range(stored_count)]
    require(sum(track[2] for track in raw_tracks) == total_variants, 'Variant count mismatch')
    variant_start = start + 28 + stored_count * 8
    variants = [struct.unpack_from('>BB', data, variant_start + i * 2) for i in range(total_variants)]
    alphabet_start = variant_start + total_variants * 2
    alphabetical = list(struct.unpack_from('>' + str(stored_count) + 'H', data, alphabet_start))
    require(sorted(alphabetical[:count]) == list(range(count)), 'Invalid alphabetical permutation')
    bmg_start = offsets[2]
    bmg_size = struct.unpack_from('>I', data, bmg_start + 8)[0]
    messages = bmg_messages(data[bmg_start:bmg_start + bmg_size])
    trailer = data[bmg_start + bmg_size:].decode('utf-8-sig')
    require(trailer.startswith('FILE'), 'Missing creator filename table')
    filenames = {}
    for line in trailer.splitlines():
        match = re.fullmatch(r'([0-9a-fA-F]+)=(.*)', line.strip())
        if not match:
            continue
        key, fields = int(match[1], 16), match[2].split('|')
        # CupsConfig::LoadFileNames skips editor-only lines without a pipe.
        if len(fields) < 2:
            continue
        filename = fields[0].strip()
        require(filename and '/' not in filename and '\\' not in filename and filename not in ('.', '..'), 'Unsafe track filename')
        require(key not in filenames, 'Duplicate creator filename')
        filenames[key] = filename
    tracks = []
    variant_offset = 0
    for index, (slot, music_slot, variant_count, crc) in enumerate(raw_tracks[:count]):
        choices = [(slot, music_slot)] + variants[variant_offset:variant_offset + variant_count]
        variant_offset += variant_count
        for variant, (native_slot, music) in enumerate(choices):
            key = index | (variant << 12)
            require(key in filenames, f'Missing filename {category}/{key:x}')
            identifier = 0x20000 + key
            require(identifier in messages and messages[identifier]['text'].strip(), f'Missing track name {identifier:x}')
            require(native_slot < 42 and music < 59, 'Invalid native slot')
            tracks.append({'key': f'{category}:{index}:{variant}', 'category': category, 'index': index,
                           'cup_index': index // 4, 'cup_row': index % 4, 'local_config_pulsar_id': 0x100 + index,
                           'variant': variant, 'native_slot': native_slot, 'music_slot': music,
                           'main_track_crc32': f'{crc:08x}', 'filename': filenames[key],
                           'name': messages[identifier]['text'], 'name_controls': messages[identifier]['controls']})
    return {'category': category, 'cups': cup_count, 'tracks': count, 'stored_tracks': stored_count,
            'variants': total_variants, 'regular_mode': regular_mode,
            'alphabetical_stored_indices': alphabetical, 'entries': tracks}


def overlay_index(pack):
    xml = pack / 'xml/RetroDeluxe6.xml'
    tree = ET.parse(xml)
    patch = tree.getroot().find("patch[@id='RDLoadPack']")
    require(patch is not None, 'Missing enabled pack patch')
    index = {}
    mappings = []
    for element in patch:
        if element.tag not in ('folder', 'file'):
            continue
        external = PurePosixPath(element.attrib['external'])
        require(external.parts[:2] == ('/', 'RetroDeluxe6') and '..' not in external.parts, 'Unsupported external root')
        source = pack.joinpath(*external.parts[2:])
        disc = element.attrib['disc'].strip('/')
        mappings.append({'kind': element.tag, 'external': source.relative_to(pack).as_posix(), 'disc': disc, 'present': source.exists()})
        if not source.exists():
            continue
        files = sorted(source.rglob('*')) if element.tag == 'folder' else [source]
        for file in files:
            if not file.is_file() or file.name.startswith('._') or file.name == '.DS_Store':
                continue
            relative = file.relative_to(source).as_posix() if element.tag == 'folder' else ''
            virtual = '/'.join(part for part in (disc, relative) if part)
            index[virtual.lower()] = file
    return index, mappings


def inventory(pack, output):
    pack = pack.resolve()
    version = (pack / 'version.txt').read_text().strip()
    files = [file for file in sorted(pack.rglob('*')) if file.is_file() and not file.name.startswith('._') and file.name != '.DS_Store']
    receipts = [{'path': file.relative_to(pack).as_posix(), 'bytes': file.stat().st_size, 'sha256': digest(file)} for file in files]
    overlay, mappings = overlay_index(pack)
    categories = [read_config(pack / f'Binaries/Config{category}.pul', category.lower()) for category in ('RT', 'CT', 'BT')]
    archive_paths = set()
    for category in categories:
        for entry in category['entries']:
            virtual = f"Race/Course/{entry['filename']}.szs"
            require(virtual.lower() in overlay, f'Missing course archive {virtual}')
            archive = overlay[virtual.lower()]
            entry['archive'] = archive.relative_to(pack).as_posix()
            archive_paths.add(entry['archive'])
            entry['music_candidates'] = [name for name in (f"sound/strm/{entry['filename']}_N.brstm", f"sound/strm/{entry['filename']}_F.brstm") if name.lower() in overlay]
    summary = {'version': version, 'files': len(files), 'bytes': sum(row['bytes'] for row in receipts),
               'course_archives': len(archive_paths), 'categories': [{key: category[key] for key in ('category', 'cups', 'tracks', 'variants')} for category in categories]}
    output.mkdir(parents=True, exist_ok=True)
    for name, value in {'source-files.json': {'root': str(pack), 'files': receipts},
                        'catalog.json': {'source_version': version, 'categories': categories},
                        'overlays.json': {'patch': 'RDLoadPack', 'mappings': mappings},
                        'summary.json': summary}.items():
        (output / name).write_text(json.dumps(value, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps(summary, ensure_ascii=False))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('pack', type=Path)
    parser.add_argument('--output', type=Path, required=True)
    arguments = parser.parse_args()
    inventory(arguments.pack, arguments.output)


if __name__ == '__main__':
    main()
