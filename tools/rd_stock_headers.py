"""Re-emit fresh Wii converter metadata using the RD program's header conventions.

Data comes from local conversion output and reviewed draw policies. The caller
must check the resulting header against the manifest before installing it.
"""
import json
from pathlib import Path
import re
import struct

DRAW_HEADERS = frozenset({'course_phase_ranges.hpp', 'road_sampler_ranges.hpp'})
NAMES = DRAW_HEADERS | frozenset({
    'course_mii_billboards.hpp', 'lakitu_assets.hpp',
    'menu_name_glyphs.hpp', 'native_mii_icon_body.hpp', 'nw4r_sin_table.hpp',
    'race_voice_tables.hpp', 'staff_crowd_data.hpp',
})


def draw_policy(name: str, root: Path) -> str:
    """Compile the reviewed stock draw rules independently of the local mesh cook.

    The runtime checks mesh dimensions before applying a rule. Recalculating
    offsets against today's cooker can produce different, incompatible ranges.
    """
    if name not in DRAW_HEADERS:
        raise ValueError(f'Unknown draw policy {name}')
    policy = json.loads((root / 'project/rd-draw-policy.json').read_text(encoding='utf-8'))
    phase = name == 'course_phase_ranges.hpp'
    tables, rows = [], []
    for model in policy['models']:
        spans = model['phase' if phase else 'road']
        if not spans:
            continue
        mesh = f'course_{model["course"]:02d}_000.gmdl'
        prefix = f'{{"{mesh}",{model["vertices"]},{model["indices"]},'
        previous = 0
        for span in spans:
            if len(span) != (2 if phase else 3) or any(type(n) is not int or n < 0 for n in span):
                raise ValueError(f'Invalid draw rule for {mesh}')
            first, count = span[:2]
            if first < previous or not count or count % 3 or first % 3 or first + count > model['indices']:
                raise ValueError(f'Invalid draw range for {mesh}')
            previous = first + count
            if phase:
                rows.append(prefix + f'{first},{count}}},')
        if not phase:
            table = f'R{len(tables)}'
            body = ','.join('{' + ','.join(map(str, span)) + '}' for span in spans)
            tables.append(f'inline constexpr Range {table}[]={{{body}}};')
            rows.append(prefix + f'{model["submeshes"]},{table},{len(spans)} }},')
    if not rows:
        raise ValueError(f'Empty draw policy for {name}')
    if phase:
        lines = [
            '// Generated against packaged HW81 meshes and original DrawOpa materials.',
            '#pragma once', '#include <cstring>', 'namespace mkw::coursePhase {',
            'struct Range {const char* name;unsigned vertices,indices,first,count;};',
            'inline constexpr Range Ranges[]={', *rows, '};',
            'template<class Model> void apply(Model& model,const char* path){',
            "const char* name=std::strrchr(path,'/');name=name?name+1:path;",
            'for(const auto& r:Ranges)if(model.vertexCount==r.vertices&&model.indexCount==r.indices&&!std::strcmp(name,r.name))',
            'for(auto& s:model.submeshes)if(s.first==r.first&&s.count==r.count)s.lighting|=1u<<26;',
            '}', '}',
        ]
    else:
        lines = [
            '// Generated from HW62 course meshes and original KCL; see hw64/generate_policy.py.',
            '#pragma once', '#include <cstdint>', 'namespace mkw::roadSampling {',
            'struct Range {uint32_t first,count;int32_t texture;};',
            'struct Mesh {const char* name;uint32_t vertices,indices,submeshes;const Range* ranges;unsigned count;};',
            *tables, 'inline constexpr Mesh Meshes[]={', *rows, '};', '}',
        ]
    return '\n'.join(lines) + '\n'


def font_metrics(path: Path) -> dict[int, tuple[int, int, int]]:
    """Read BRFNT CWDH widths and CMAP Unicode mapping without decoding pixels."""
    data = path.read_bytes()
    if len(data) < 16 or data[:6] != b'RFNT\xfe\xff':
        raise ValueError(f'Expected a big-endian BRFNT: {path}')
    offset = struct.unpack_from('>H', data, 12)[0]
    if offset < 16 or offset >= len(data):
        raise ValueError(f'Invalid BRFNT section offset in {path}')
    widths, mapping = {}, {}
    try:
        while offset < len(data):
            tag, size = struct.unpack_from('>4sI', data, offset)
            if size < 8 or offset + size > len(data):
                raise ValueError(f'Invalid section size in {path}')
            section = memoryview(data)[offset + 8:offset + size]
            offset += size
            if tag == b'CWDH':
                first, last = struct.unpack_from('>HH', section)
                for i in range(first, last + 1):
                    widths[i] = struct.unpack_from('>bBb', section, 8 + (i - first) * 3)
            elif tag == b'CMAP':
                first, last, mode = struct.unpack_from('>HHH', section)
                if mode == 0:
                    start, = struct.unpack_from('>H', section, 12)
                    mapping.update((i, start + i - first) for i in range(first, last + 1))
                elif mode == 1:
                    for i in range(first, last + 1):
                        mapping[i], = struct.unpack_from('>H', section, 12 + 2 * (i - first))
                elif mode == 2:
                    count, = struct.unpack_from('>H', section, 12)
                    mapping.update(struct.unpack_from('>HH', section, 14 + 4 * i) for i in range(count))
                else:
                    raise ValueError(f'Unknown CMAP format {mode} in {path}')
        if not widths or not mapping:
            raise ValueError(f'Missing glyph metrics in {path}')
        return {code: widths[index] for code, index in mapping.items() if index != 0xffff}
    except (KeyError, struct.error) as exc:
        raise ValueError(f'Inconsistent BRFNT metrics in {path}') from exc


def _name_glyphs(text, root):
    font = root / 'assets/race-ui/Font/kart_kanji_font.brfnt'
    if not font.is_file():
        font = root / 'assets/rd-ui/Font/kart_kanji_font.brfnt'
    if not font.is_file():
        raise ValueError('Extract Scene/UI/Font.szs to assets/race-ui/Font/ first')
    metrics = font_metrics(font)
    # The original menu layout uses advances. The generic text cooker also
    # accounts for overhanging ink, which changes width, UV and padded size.
    result = []
    for line in text.splitlines():
        match = re.match(r'^\{"name_glyph_([a-f0-9]{4})",', line)
        if not match or int(match[1], 16) not in metrics:
            raise ValueError('Missing or invalid BRFNT glyph in menu_name_glyphs.hpp')
        width = metrics[int(match[1], 16)][2]
        fields = line.split(',', 6)
        if not re.fullmatch(r'\d{1,4}(?:\.0+)?f', fields[3]):
            raise ValueError('Invalid glyph height')
        height = int(float(fields[3].removesuffix('f')))
        padded_w, padded_h = (max(8, 1 << (n - 1).bit_length()) for n in (width, height))
        fields[2] = f'{width:.8f}f'
        fields[4] = f'{width / padded_w:.8f}f'
        if width <= 0 or height <= 0 or not re.search(r',\d+\},$', fields[6]):
            raise ValueError('Invalid glyph dimensions or byte count')
        fields[6] = re.sub(r',\d+\},$', f',{padded_w * padded_h * 4}}},', fields[6])
        result.append(','.join(fields))
    return '\n'.join(result) + '\n'


def _billboards(text, root, wii):
    # generate_runtime_tables sorted the names. The program manifest uses the
    # original BRRES node order within each first-seen assignment.
    head, sep, body = text.partition('CourseMiiBillboards[]={\n')
    entries, end, tail = body.partition('};\n')
    if not sep or not end:
        raise ValueError('Missing CourseMiiBillboards array')
    rows = {}
    for line in entries.splitlines():
        resource, model, node, mode = json.loads('[' + line[1:-2] + ']')
        if (resource, model, node) in rows:
            raise ValueError(f'Duplicate Mii assignment for {resource}/{model}/{node}')
        rows[resource, model, node] = line
    configs = json.loads((root / 'config/course-mii-assignments.json').read_text(encoding='utf-8'))
    order = []
    seen = set()
    for source in configs['textures']:
        resource = source['resource']
        if resource in seen:
            continue
        p = wii / 'assets/courses' / source['course'] / (resource + '.brres')
        if not p.is_file():
            continue
        seen.add(resource)
        data = p.read_bytes()
        if not data.startswith(b'bres'):
            raise ValueError(f'Expected BRRES: {p}')

        def dictionary(offset):
            count, = struct.unpack_from('>I', data, offset + 4)
            for i in range(count):
                name, target = struct.unpack_from('>II', data, offset + 32 + 16 * i)
                start = offset + name
                yield data[start:data.index(b'\0', start)].decode('latin1'), offset + target

        base, = struct.unpack_from('>H', data, 12)
        models = dict(dictionary(base + 8))['3DModels(NW4R)']
        for model, mdl in dictionary(models):
            nodes, = struct.unpack_from('>I', data, mdl + 20)
            if not nodes:
                continue
            for node, _ in dictionary(mdl + nodes):
                row = rows.pop((resource, model, node), None)
                if row:
                    order.append(row)
    if rows:
        raise ValueError(f'Missing original BRRES or node for {next(iter(rows))}')
    comment = '// Generated from the original course BRRES node records, modes Y=5 / PERSP_ROT=4.\n'
    if comment not in head:
        head = head.replace('struct CourseMiiBillboard', comment + 'struct CourseMiiBillboard')
    return head + sep + '\n'.join(order) + '\n' + end + tail


def _trig(text):
    start = 'inline constexpr float SinCosTable[257][4]='
    header, sep, body = text.partition(start)
    if not sep:
        raise ValueError('Missing SinCosTable')
    if '// NW4R math::SinCosFIdx' not in header:
        header = header.replace('namespace mkw::ef {',
                                '// NW4R math::SinCosFIdx table (sin, cos, next sin - sin, next cos - cos) for 256\n'
                                '// steps of a full turn, as stored in Mario Kart Wii main.dol: six-decimal values.\n'
                                'namespace mkw::ef {')
    arrays = re.findall(r'\{[^{}]+\}', body)
    if len(arrays) != 257:
        raise ValueError('Invalid NW4R table length')
    return header + sep + '{\n' + ''.join('    ' + row + ',\n' for row in arrays) + '};\n}\n'


def _voice(text):
    # Restore the original writer's line wrapping and nine significant digits,
    # which round-trip each float32 volume without changing its binary value.
    comments = {
        'Range': '// fn_1_353B04 (8085fa88): per character, local (808d7298) and other racers (808d7358),\n'
                 '// voice type -> first and last sound id of its RandomCharacterPicker.',
        'Remap': '// The character remap functions (table 808ab560), emulated for every type:\n'
                 '// [character][local][type] -> picker type, -1 for none.',
        'Priority': '// fn_1_355A34 (808619b8): table 808ab860, type -> {equal-priority rule, priority}.',
        'Volume3D': '// fn_1_355318 (8086129c): voice volume by character, 3D (808ab620) and 2D (808ab6e0).',
        'Goal': '// Goal voices (VO_xx_GOL_TOP / GOD / BAD, three variants each, 0: none); the\n'
                '// variant matches the goal voice group RaceSound loads (fn_1_356110).',
    }
    output = ['#pragma once', '// Audio::CharacterActor tables copied from USA StaticR (docs/AUDIO_SOURCE.md "Voices").',
              '// Do not edit; regenerate from the retail binary with the scratchpad tools noted there.',
              '#include <cstdint>', 'namespace mkw::voice {']
    for name in ('Range', 'Remap', 'Priority', 'Volume3D', 'Volume2D', 'Goal'):
        match = re.search(r'(inline constexpr [\w:]+ ' + name + r'(?:\[\d+\])+)\s*=\s*(\{[^;]+\});', text)
        if not match:
            raise ValueError(f'Missing race voice table {name}')
        if name in comments:
            output.append(comments[name])
        prefix = match[1] + ' = '
        values = re.sub(r'\s+', '', match[2]).replace(',}', '}')
        if name in ('Range', 'Remap'):
            rows = json.loads(values.replace('{', '[').replace('}', ']'))
            output.append(prefix + '{')
            for row in rows:
                raw = json.dumps(row, separators=(',', ':')).replace('[', '{').replace(']', '}')
                if name == 'Range':
                    raw = raw.replace('}},{{', '}},\n  {{')
                output.append(' ' + raw + ',')
            output.append('};')
        else:
            if name.startswith('Volume'):
                def literal(match):
                    f = format(float(match[1]), '.9g')
                    return f + ('f' if '.' in f or 'e' in f else '.0f')
                values = re.sub(r'([-+\d.eE]+)f', literal, values)
            output.append(prefix + values + ';')
    return '\n'.join(output) + '\n}\n'


def _lakitu(text):
    reverse = 'inline constexpr unsigned LakituReverseArrowSubmesh='
    lap = 'inline constexpr unsigned LakituLapNumberSubmesh='
    comment = '// Native board_reverse CLR0 C0 and C2; 60-tick loop.\n'
    if comment in text and lap in text and reverse in text:
        return text
    beginning, rev, after = text.partition(reverse)
    arrow, number, after = after.partition(lap)
    if not rev or not number or not after.endswith('\n}\n'):
        raise ValueError('Expected Lakitu CLR0 and lap tables')
    return beginning + number + after[:-2] + comment + rev + arrow + '}\n'


def repair(name: str, text: str, root: Path, *, wii=None) -> str:
    """Normalize one converter result. Never execute or install the candidate."""
    if name not in DRAW_HEADERS and not text.strip():
        raise ValueError(f'Empty stock header {name}')
    text = text.replace('\r\n', '\n')
    try:
        if name in DRAW_HEADERS:
            return draw_policy(name, root)
        if name == 'menu_name_glyphs.hpp':
            return _name_glyphs(text, wii or root)
        if name == 'course_mii_billboards.hpp':
            return _billboards(text, root, wii or root)
        if name == 'staff_crowd_data.hpp':
            if 'StaffCrowdJoints[]={' not in text:
                raise ValueError('Missing StaffCrowdJoints array')
            return text.replace('// Generated from original ending_demo node modes and exporter palette.',
                                '// Original ending_demo Mii node modes; palette remap from pinned exporter.')
        if name == 'native_mii_icon_body.hpp':
            if 'NativeMiiIconBody[]={' not in text or 'NativeMiiIconBodyIndices[]={' not in text:
                raise ValueError('Missing NativeMiiIconBody arrays')
            if not text.startswith('// Native IconBody.iqm'):
                rev = 'be72a29be54b04201372516aa64bab129e3ead7a'
                text = f'// Native IconBody.iqm bind pose, cfl-tool {rev}; 49 vertices / 72 triangles.\n' + text
            return text.replace('}}\n};\ninline constexpr unsigned char NativeMiiIconBodyIndices',
                                '}},\n};\ninline constexpr unsigned char NativeMiiIconBodyIndices')
        if name == 'nw4r_sin_table.hpp':
            return _trig(text)
        if name == 'race_voice_tables.hpp':
            return _voice(text)
        if name == 'lakitu_assets.hpp':
            return _lakitu(text)
        raise ValueError(f'No stock header recipe for {name}')
    except (OSError, KeyError, IndexError, struct.error) as exc:
        raise ValueError(f'Cannot rebuild {name}: {exc}') from exc
