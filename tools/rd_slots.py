"""Assign local Wii course archives to RD positions without fetching a catalog."""
import csv
import hashlib
import json
from pathlib import Path
import shutil
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CATALOG = Path('project/deluxe-official-catalog.json')
DEFAULT = ROOT / 'data/slots.csv'
SD = Path('3ds/rd-3ds')


def layout():
    profile = json.loads((ROOT / CATALOG).read_text(encoding='utf-8'))
    rows = sorted((e for c in profile['categories'] for e in c['entries']),
                  key=lambda e: e['runtime_index'])
    return profile, rows


def template(path):
    _, rows = layout()
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open('x', encoding='utf-8-sig', newline='') as stream:
        out = csv.writer(stream, lineterminator='\n')
        out.writerow(['key', 'cup', 'position', 'variant', 'file', 'label'])
        for e in sorted(rows, key=lambda e: (e['category'] == 'bt', e['index'], e['variant'])):
            if e['public_input']:
                cup = e.get('cup_name') or f"Battle {e['index']//4+1}"
                out.writerow([e['key'], cup, e['index'] % 4 + 1, e['variant'], '', ''])
    print(f'Created {path}. Fill file and optional label, then run the build again. See docs/COURSES.md.')


def read_slots(path):
    _, rows = layout()
    allowed = {e['key'] for e in rows if e['public_input']}
    selected, seen = {}, set()
    with path.open(encoding='utf-8-sig', newline='') as stream:
        reader = csv.DictReader(stream)
        fields = reader.fieldnames or []
        if not {'key', 'file'} <= set(fields) or len(fields) != len(set(fields)):
            raise ValueError('Expected a CSV with unique columns including key and file')
        for row in reader:
            key = row['key'].strip() if row['key'] else ''
            if None in row or row['file'] is None or key not in allowed or key in seen:
                raise ValueError(f'{path}:{reader.line_num}: malformed row, duplicate or unavailable key {key!r}')
            seen.add(key)
            name, label = row['file'].strip(), (row.get('label') or '').strip()
            if not name:
                if label:
                    raise ValueError(f'{key}: label has no file')
                continue
            source = (path.parent / Path(name).expanduser()).resolve()
            if source.suffix.lower() not in ('.szs', '.wbz') or not source.is_file():
                raise ValueError(f'{key}: expected a local .szs or .wbz file at {source}')
            label = label or source.stem
            if not label.isascii() or not label.isprintable() or len(label) > 80:
                raise ValueError(f'{key}: use an ASCII label up to 80 characters for the menu font')
            selected[key] = dict(file=str(source), label=label)
    return selected


def downloaded(directory):
    """Only slot-backed filenames from the downloader. Never scan arbitrary archives."""
    from fetch_rd_courses import course_stem
    selected = {}
    for row in layout()[1]:
        path = directory / (course_stem(row['key']) + '.szs')
        if row['public_input'] and path.is_file():
            selected[row['key']] = dict(file=str(path), label=row['display_name'] or row['name'])
    if not selected:
        raise ValueError(f'No playable downloads in {directory}. Run --stage courses first.')
    return selected


def verify_downloads(selected, allow_updated):
    from fetch_rd_courses import MANIFEST, load_manifest, check_course
    import struct
    entries = {r['key']: r for r in load_manifest(MANIFEST) if r['role'] == 'playable'}
    valid = {}
    for key, item in selected.items():
        try:
            digest = check_course(Path(item['file']), entries[key], allow_updated=allow_updated)
        except (ValueError, OSError, IndexError, RuntimeError, struct.error) as exc:
            print(f'{key}: skipped invalid download: {exc}', file=sys.stderr)
            continue
        if digest:
            print(f'{key}: WARNING: using updated course (decoded U8 SHA-256 {digest})')
        valid[key] = item
    if not valid:
        raise ValueError('No usable course downloads. Check the errors above.')
    print(f'Using {len(valid)}/{len(selected)} playable downloads present.', flush=True)
    return valid


def configure(selected):
    profile, rows = layout()
    labels = [None] * len(profile['RaceCourseNames'])
    platforms = []
    for row in rows:
        # Scope and driving rules belong to the slot, independent of the label.
        prefix = row['name'].split()[0]
        if row['name'].startswith('Wii U '):
            prefix = 'Wii U'
        elif prefix.startswith('GP'):
            prefix = 'GP'
        prefix = {'RMX':'Tour', 'Beta':'Wii'}.get(prefix, prefix)
        platforms.append(('SNES','N64','GBA','GCN','DS','Wii','3DS','Wii U','SW','SW2','Tour','GP','DKR').index(prefix))
        item = selected.get(row['key'])
        label = item['label'] if item else 'Empty'
        row.update(selectable=bool(item), name=label, display_name=label,
                   slot_content=f"rd_slot_{row['runtime_index']}", variant_type=1 if not row['variant'] else 4)
        row['asset_key'] = row['slot_content']
        if item and row['category'] == 'dx' and labels[row['index']] is None:
            labels[row['index']] = label
    profile['slot_platforms'] = platforms
    profile.update(RaceCourseNames=[label or 'Empty' for label in labels],
                   CourseVariantNames=[r['name'] for r in rows],
                   RaceCoursePreviewIndices=[-1] * len(labels), FullCupPreviews=[],
                   PreferredCourseVariants=[], TimedRouteCourses=[], TimeTrialOnlyCourses=[])
    return profile, [r for r in rows if r['selectable']]


def local_effects(extracted):
    from course_catalog import courses
    from fetch_rd_courses import read_u8, u8_members
    from unpack_szs import unpack
    common = extracted / 'Race/Common.szs'
    unpack(common, ROOT / 'assets/common')
    shutil.copyfile(common, ROOT / 'sd-card' / SD / 'Race/Common.szs')
    # The existing bank cooker uses the retail effect library for shared emitters.
    for course in courses():
        data = read_u8(extracted / course['archive'])
        for name, (offset, size) in u8_members(data).items():
            if name.startswith(b'effect/'):
                path = ROOT / 'assets/courses' / course['key'] / name.decode()
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data[offset:offset+size])


def convert(row, src, roots):
    import cook_retro_deluxe
    import cook_race_effects
    import cook_race_map
    import pack_rd_courses
    from fetch_rd_courses import read_u8, u8_members
    key, content = row['key'], row['slot_content']
    files = u8_members(read_u8(src))
    for name in (b'course.kcl', b'course.kmp', b'course_model.brres'):
        if name not in files or not files[name][1]:
            raise ValueError(f'{key}: missing {name.decode()}')
    index = row['runtime_index']
    entry = dict(key=key, content=content, category=row['category'], name=row['name'],
                 runtime_index=index, asset_index=row['legacy_index'], archive=str(src),
                 archive_sha256=hashlib.sha256(src.read_bytes()).hexdigest())
    result = cook_retro_deluxe.convert(entry, force=True)
    if not result['success']:
        raise ValueError(f"{key}: {result['error']}")
    course = dict(id=1000 + row['legacy_index'], key=content, name=row['name'], models=content,
                  archive=f'Race/Course/{content}.szs', kind='arena' if row['category']=='bt' else 'race')
    effects = ROOT / 'build/rd-effects' / content
    effects.mkdir(parents=True)
    cook_race_effects.cook(ROOT, effects, course_only=True, selected_course=course)
    bank = json.loads((effects / 'course-effects.json').read_text())[0]
    checks = '&&'.join(f'effects.find({json.dumps(n)})>=0' for n in bank['roots']) or 'true'
    roots.append(f"case {course['id']}: return {checks};")
    maps = ROOT / 'build/rd-maps'
    info = cook_race_map.cook_course(course['id'], course, maps)
    (maps / (content + '.json')).write_text(json.dumps(info))
    pack_rd_courses.pack_entry(entry)
    names = [course['archive'], f'packs/{content}.pak']
    for suffix in ('', '_sky', '_visuals'):
        name = f'models/{content}{suffix}.list'
        path = cook_retro_deluxe.OUT / name
        if not path.stat().st_size:
            path.write_bytes(b'\n')
        names.append(name)
    return names


def worker():
    import configure_rd_maps
    import configure_retro_deluxe
    from pack_rd_sd import write_pack
    job = json.loads((ROOT / 'job.json').read_text())
    selected = job['selected']
    if job['downloaded']:
        selected = verify_downloads(selected, job['allow_updated'])
    profile, rows = configure(selected)
    (ROOT / CATALOG).write_text(json.dumps(profile))
    game = ROOT / 'sd-card' / SD
    dest = ROOT / 'result' / SD
    dest.mkdir(parents=True)
    (game / 'Race').mkdir(parents=True)
    (ROOT / 'build/rd-maps/textures').mkdir(parents=True)
    if rows:
        print('Reading shared effects from the local Wii extraction...', flush=True)
        local_effects(Path(job['extracted']))
    roots = ['#pragma once', 'namespace mkw {',
             'template<class Effects> bool courseEffectRootsPresent(const Effects& effects,unsigned course){',
             'switch(course){']
    groups, size = [[]], 0
    for i, row in enumerate(rows, 1):
        key = row['key']
        print(f'[{i}/{len(rows)}] {key} {row["name"]}', flush=True)
        names = convert(row, Path(selected[key]['file']), roots)
        added = sum((game / name).stat().st_size + 256 for name in names)
        if size + added >= (1 << 31):
            if len(groups) == 2 or not size:
                raise ValueError('Too much data for two RD course packs. Select fewer slots.')
            groups.append([])
            size = 0
        groups[-1].extend(names)
        size += added
    for i, names in enumerate(groups):
        if names:
            write_pack(game, sorted(names), dest / f'slots-{i}.pak')
    roots += ['default:return false;', '}', '}', '}']
    (ROOT / 'include/mkw/course_effect_roots.hpp').write_text('\n'.join(roots)+'\n')
    import rd_sun
    import cook_course_lighting as lighting
    from configure_rd_lighting import bloom_header, parse_bloom
    rd_sun.generate(ROOT, rows, ROOT/'result')
    blooms = []
    for row in rows:
        content = row['slot_content']
        source = ROOT/'assets/courses'/content/'posteffect/posteffect.bblm'
        if source.is_file():
            blooms.append((f'Race/Course/{content}.szs', parse_bloom(source.read_bytes())))
    (ROOT/'include/mkw/course_bloom.hpp').write_text(bloom_header(blooms))
    lights = []
    if rows:
        lightset = ROOT / 'assets/common/lightset'
        default_light = (lightset / 'default.blight').read_bytes()
        default_map = (lightset / 'default.blmap').read_bytes()
        lights = [(f"Race/Course/{r['slot_content']}.szs",
                   lighting.course_lighting(Path(selected[r['key']]['file']), default_light, default_map))
                  for r in rows]
    (ROOT / 'include/mkw/course_lighting.hpp').write_text(lighting.header(lights))
    configure_rd_maps.main()
    configure_retro_deluxe.main()


def build(args, cli):
    selected = downloaded(args.from_downloads) if args.from_downloads else read_slots(args.slots)
    if not args.pack_only:
        from rd_headers import repair
        repair(args.headers, args.header_source, mapped=True)
    print(f'{len(selected)} assigned slots. No course downloads.', flush=True)
    issues = [] if args.pack_only else cli.program.preflight(args.headers, mapped=True)
    if issues:
        raise ValueError('\n'.join(issues) + '\nSee docs/COURSES.md for shared input requirements.')
    if not args.offline:
        cli.python_setup(False)
        if selected:
            cli.exporters(False)
    if args.disc:
        cli.extract(args)
    extracted = args.extracted or cli.EXTRACTED
    if selected:
        cli.require([extracted / 'Race/Common.szs', cli.BUILD / 'export_brres.mjs'], 'See docs/COURSES.md.')
    with tempfile.TemporaryDirectory(dir=cli.BUILD) as tmp:
        work = Path(tmp)
        for folder in ('tools', 'build', 'project', 'include/mkw'):
            (work / folder).mkdir(parents=True)
        # Cookers resolve their project root relative to __file__. Only copy
        # source inputs to keep the working SD tree and generated files intact.
        for pattern in ('tools/*.py', 'tools/course_cache_order.cpp', 'project/*.json', 'include/mkw/*.hpp'):
            for source in ROOT.glob(pattern):
                shutil.copyfile(source, work / source.relative_to(ROOT))
        shutil.copytree(ROOT / 'vendor/kinoko', work / 'vendor/kinoko')
        shutil.copytree(ROOT / 'config', work / 'config')
        if selected:
            shutil.copyfile(cli.BUILD / 'export_brres.mjs', work / 'build/export_brres.mjs')
        (work / 'project/rd-course-mii-library.json').write_text('{"version":1,"textures":[]}')
        for key, item in selected.items():
            source = Path(item['file'])
            if source.suffix.lower() == '.wbz':
                decoder = shutil.which(args.wszst)
                if not decoder:
                    raise ValueError(f'{key}: install wszst or supply .szs')
                autoadd = cli.BUILD / 'auto-add'
                retail = extracted / 'Race/Course'
                if not (autoadd / 'itembox.brres').is_file():
                    cli.run(decoder, 'autoadd', '--DEST', autoadd, retail,
                            *(retail / (n+'.szs') for n in ('loser_demo', 'ring_mission', 'winningrun_demo')))
                target = work / (key.replace(':', '_') + '.szs')
                cli.run(decoder, 'decompress', '--u8', '--autoadd-path', autoadd, '--dest', target, source)
                item['file'] = str(target)
        (work / 'job.json').write_text(json.dumps(dict(
            selected=selected, extracted=str(extracted), downloaded=bool(args.from_downloads),
            allow_updated=args.allow_updated_courses)))
        cli.run(cli.VENV if cli.VENV.is_file() else sys.executable, work / 'tools/rd_slots.py', '--worker', cwd=work)
        headers = work / 'result/headers/mkw'
        headers.mkdir(parents=True)
        for name in cli.program.SLOT_HEADERS:
            shutil.copyfile(work / 'include/mkw' / name, headers / name)
        if not args.pack_only:
            cli.program.build(args.headers, args.jobs, args.cia_art, args.cia_version,
                              slot_headers=headers.parent, game=work / 'result' / SD)
        dest = cli.BUILD / ('rd-slot-pack' if args.pack_only else 'rd-slots')
        if dest.exists():
            allowed = {SD / name for name in ('rd-3ds.3dsx', 'slots-0.pak', 'slots-1.pak')}
            allowed.update(Path('headers/mkw') / name for name in cli.program.SLOT_HEADERS)
            allowed.add(Path('sun.json'))
            if dest.is_symlink() or any(p.is_symlink() or (p.is_file() and p.relative_to(dest) not in allowed)
                                        for p in dest.rglob('*')):
                raise ValueError(f'Unexpected files in {dest}. Move them aside before rebuilding.')
            dest.rename(work / 'previous')
        try:
            (work / 'result').rename(dest)
        except OSError:
            if (work / 'previous').exists():
                (work / 'previous').rename(dest)
            raise
        if args.pack_only:
            print(f'Packs and headers ready at {dest}. Compile a matching program before installing.')
        else:
            print(f'Slot build ready at {dest / SD}. Use with matching RD shared assets.')


if __name__ == '__main__':
    if sys.argv[1:] == ['--worker'] and ROOT.parent.name == 'build' and (ROOT / 'job.json').is_file():
        worker()
    else:
        sys.exit('Use python3 tools/build_rd.py --init-slots or --slots FILE')
