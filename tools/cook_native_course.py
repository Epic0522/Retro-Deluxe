"""Build the native physics archive without duplicated converted scenery.

Native ResourceManager consumes course KMP/KCL, object BRRES animations and
object collision data. Course/sky/map meshes, EGG posteffects and particles use
GMDL/MPK resources instead. Keep every other original payload byte-for-byte.
"""
import hashlib
import struct
from pathlib import Path

from cook_course_lighting import archive

SCENERY = {'course_model.brres', 'course_d_model.brres', 'vrcorn_model.brres',
           'vrcorn_d_model.brres', 'map_model.brres'}


def presentation_signature(target):
    root = Path(__file__).resolve().parents[1]
    inputs = [root / 'project/course-overrides' / target.stem / 'course.kmp',
              root / 'build/rd-previews' / (target.stem + '.icam')]
    inputs.extend(sorted((root / 'project/course-overrides' / target.stem / 'Common').glob('*.bin')))
    digest = hashlib.sha256()
    for path in inputs:
        digest.update(path.read_bytes() if path.is_file() else b'absent')
    return digest.hexdigest()


def pack_u8(files):
    tree = {}
    for name, data in sorted(files.items()):
        node = tree
        parts = name.split('/')
        for part in parts[:-1]:
            node = node.setdefault(part, {})
        node[parts[-1]] = data
    entries = []
    strings = bytearray(b'\0')

    def add(name, value, parent):
        index = len(entries)
        string = len(strings) if name else 0
        if name:
            strings.extend(name.encode() + b'\0')
        entry = [string, parent, 0, None]
        entries.append(entry)
        if isinstance(value, dict):
            entry[0] |= 1 << 24
            for child, payload in value.items():
                add(child, payload, index)
            entry[2] = len(entries)
        else:
            entry[2] = len(value)
            entry[3] = value
    add('', tree, 0)
    header_size = len(entries) * 12 + len(strings)
    data_offset = (0x20 + header_size + 31) & ~31
    result = bytearray(data_offset)
    struct.pack_into('>4I', result, 0, 0x55aa382d, 0x20, header_size, data_offset)
    for index, (info, offset, size, data) in enumerate(entries):
        if data is not None:
            offset = len(result)
            result.extend(data)
            result.extend(b'\0' * (-len(result) % 32))
        struct.pack_into('>3I', result, 0x20 + index * 12, info, offset, size)
    start = 0x20 + len(entries) * 12
    result[start:start + len(strings)] = strings
    return bytes(result)


def cook_native_course(source, target):
    original = {str(Path(name)): data for name, data in archive(source).items()}
    files = {name: data for name, data in original.items()
             if name not in SCENERY and name.split('/')[0] not in ('effect', 'posteffect')}
    if not {'course.kmp', 'course.kcl'} <= files.keys():
        raise ValueError('Missing native course input')
    override = Path(__file__).resolve().parents[1] / 'project/course-overrides' / target.stem / 'course.kmp'
    if override.is_file():
        files['course.kmp'] = override.read_bytes()
    for common in sorted((override.parent / 'Common').glob('*.bin')):
        files['Common/' + common.name] = common.read_bytes()
    camera = Path(__file__).resolve().parents[1] / 'build/rd-previews' / (target.stem + '.icam')
    if camera.is_file():
        files['course_intro.bin'] = camera.read_bytes()
    raw = pack_u8(files)
    # Native DvdArchive also accepts uncompressed U8, avoiding a second heap
    # buffer while the same archive is decompressed.
    compressed = raw
    temporary = target.with_suffix('.tmp')
    temporary.parent.mkdir(parents=True, exist_ok=True)
    temporary.write_bytes(compressed)
    temporary.replace(target)
    return {'cooker_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
            'presentation_signature': presentation_signature(target),
            'input_bytes': source.stat().st_size, 'native_bytes': len(compressed),
            'expanded_bytes': len(raw), 'retained_files': len(files),
            'removed': sorted(original.keys() - files.keys())}
