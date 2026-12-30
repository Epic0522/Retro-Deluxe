#!/usr/bin/env python3
"""Build Retro Deluxe from local inputs. See docs/BUILD.md for stage boundaries."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

if sys.version_info < (3, 11):
    raise SystemExit("Retro Deluxe requires Python 3.11 or newer.")

import build_rd_program as program
from build_rd_program import ROOT, BUILD, GAME, digest
import devkitpro as sdk

DATA = ROOT / 'data'
EXTRACTED = DATA / 'extracted'
COURSES = DATA / 'course-inputs'
MANUAL = DATA / 'manual-courses'
VENV = ROOT / '.venv' / ('Scripts/python.exe' if os.name == 'nt' else 'bin/python')
PREFIXES = ('Race/', 'Scene/', 'sound/', 'thp/', 'Boot/', 'rel/')
PAKS = ('menu.pak', 'race.pak', 'courses-0.pak', 'courses-1.pak', 'resources.pak')


def read(path):
    return json.loads(path.read_text(encoding='utf-8'))


def run(*args, cwd=ROOT, **kwargs):
    print('+', *args, flush=True)
    subprocess.run([str(v) for v in args], cwd=cwd, check=True, **kwargs)


def py(tool, *args, **kwargs):
    interpreter = VENV if VENV.is_file() else sys.executable
    run(interpreter, ROOT / 'tools' / (tool + '.py'), *args, **kwargs)


def require(paths, hint):
    missing = [str(p) for p in paths if not p.is_file()]
    if missing:
        raise ValueError(f'{len(missing)} missing files. {hint}\n' + '\n'.join(missing[:10]))


def copy_verified(source, target, expected):
    if target.is_file() and digest(target) == expected:
        return
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=target.parent) as scratch:
        tmp = Path(scratch) / target.name
        shutil.copyfile(source, tmp)
        if digest(tmp) != expected:
            raise ValueError(f'File does not match its manifest: {source}')
        tmp.replace(target)


def dependency(key, offline):
    spec = read(ROOT / 'dependencies.json')[key]
    folder = ROOT / spec.get('path', 'vendor/' + key)
    marker = {'cfl_tool': 'data/IconBody.iqm', 'gclib': 'gclib/yaz0_yay0.py',
              'noclip': 'src/rres/brres.ts'}[key]
    if not (folder / marker).is_file():
        if offline or folder.exists():
            raise ValueError(f'Provide {folder / marker} from {spec["url"]} at {spec["commit"]}')
        # Publish complete checkouts only. Leave existing local edits untouched.
        with tempfile.TemporaryDirectory(dir=folder.parent) as scratch:
            checkout = Path(scratch) / 'checkout'
            run('git', 'init', '-q', checkout)
            run('git', 'fetch', '--depth=1', spec['url'], spec['commit'], cwd=checkout)
            run('git', 'checkout', '--detach', spec['commit'], cwd=checkout)
            require([checkout / marker], 'Incomplete dependency checkout')
            if key == 'noclip':
                run('git', 'apply', ROOT / 'patches/noclip-brres.patch', cwd=checkout)
            checkout.rename(folder)
    if key != 'cfl_tool' and (folder / '.git').exists():
        actual = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=folder, text=True).strip()
        if actual != spec['commit']:
            raise ValueError(f'Unexpected revision for {folder}. Expected {spec["commit"]}')
    if key == 'noclip':
        patch = ROOT / 'patches/noclip-brres.patch'
        # Check the supplied patch without modifying an existing checkout.
        if subprocess.run(['git', 'apply', '--reverse', '--check', patch], cwd=folder).returncode:
            raise ValueError('Check patches/noclip-brres.patch in vendor/noclip before converting.')


def python_setup(offline):
    dependency('gclib', offline)
    stamp = BUILD / 'rd-python.txt'
    key = digest(ROOT / 'requirements.txt') + digest(ROOT / 'dependencies.json')
    if not VENV.is_file():
        if offline:
            raise ValueError('Prepare .venv and requirements.txt before using --offline.')
        run(sys.executable, '-m', 'venv', ROOT / '.venv')
        stamp.unlink(missing_ok=True)
    if not offline and (not stamp.exists() or stamp.read_text() != key):
        run(VENV, '-m', 'pip', 'install', '-r', 'requirements.txt')
        stamp.write_text(key)
    run(VENV, '-c', 'import Crypto.Cipher.AES, gclib.yaz0_yay0, PIL, numpy')


def exporters(offline):
    dependency('noclip', offline)
    stamp = BUILD / 'rd-node.txt'
    key = digest(ROOT / 'package-lock.json') + digest(ROOT / 'package.json')
    if not offline and (not stamp.exists() or stamp.read_text() != key or
                        not (ROOT / 'node_modules/esbuild').is_dir()):
        run(shutil.which('npm') or 'npm', 'ci', '--no-audit', '--no-fund')
        stamp.write_text(key)
    for name in ('brres', 'driver', 'joints', 'award_scene'):
        run('node', 'tools/bundle_cooker.mjs', f'tools/export_{name}.ts')


def local_path(option, candidates, prompt, interactive):
    if option:
        return option
    for path in candidates:
        if path.exists():
            return path
    if interactive and sys.stdin.isatty():
        value = input(prompt + ' (drag here or paste path): ').strip().strip('"').strip("'")
        if value:
            return Path(value.replace('\\ ', ' ')).expanduser().resolve()
    raise ValueError(f'{prompt} required. See docs/BUILD.md.')


def validate_disc(folder):
    info = read(folder / 'disc-files.json')['identity']
    expected = read(ROOT / 'tools/release/usa-disc.json')
    if any(info.get(k) != v for k, v in expected['identity'].items()):
        raise ValueError('Expected an unmodified US RMCE01 disc, revision 0.')
    return info, expected['files']


def extract(args):
    disc = args.disc
    listing = EXTRACTED / 'disc-files.json'
    if not disc and (not listing.exists() or not (EXTRACTED / 'rel/StaticR.rel').is_file()):
        images = [p for base in (DATA, ROOT) for p in base.glob('*')
                  if p.suffix.lower() in ('.iso', '.wbfs') and p.is_file()]
        disc = local_path(None, images if len(images) == 1 else [], 'RMCE01 ISO or WBFS (--disc)', args.prompt)
    if disc:
        require([disc], 'Check --disc')
        with tempfile.TemporaryDirectory(dir=BUILD) as scratch:
            py('extract_disc', disc, scratch, '--list-only')
            identity, _ = validate_disc(Path(scratch))
        receipt = EXTRACTED / ('extraction-receipt-' + '-'.join(x[:-1] for x in PREFIXES) + '.json')
        reuse = (listing.is_file() and receipt.is_file() and
                 read(receipt)['identity'] == identity and
                 all((EXTRACTED / f['name']).is_file() and
                     (EXTRACTED / f['name']).stat().st_size == f['bytes'] for f in read(receipt)['files']))
        if not reuse:
            py('extract_disc', disc, EXTRACTED, *(v for prefix in PREFIXES for v in ('--prefix', prefix)))
    _, hashes = validate_disc(EXTRACTED)
    for name, sha in hashes.items():
        path = EXTRACTED / name
        if not path.is_file() or digest(path) != sha:
            raise ValueError(f'Invalid or missing disc input {path}. Re-extract with --disc.')
    print('Verified RMCE01 disc inputs.', flush=True)


def courses(args):
    retail = EXTRACTED / 'Race/Course'
    autoadd = BUILD / 'auto-add'
    manual = args.manual_dir or MANUAL
    if args.manual_dir and not manual.is_dir():
        raise ValueError(f'Manual input directory does not exist: {manual}')
    manual.mkdir(parents=True, exist_ok=True)
    decoder = shutil.which(str(args.wszst))
    common = ['--output', COURSES, '--retail-courses', retail, '--autoadd', autoadd,
              '--wszst', decoder or args.wszst, '--jobs', min(args.jobs, 3)]
    if args.allow_updated_courses:
        common.append('--allow-updated-courses')
    if args.keys:
        common += ['--keys', *args.keys]
    if decoder and retail.is_dir() and not (autoadd / 'itembox.brres').is_file():
        demos = [retail / (name + '.szs') for name in ('loser_demo', 'ring_mission', 'winningrun_demo')]
        require(demos, 'Make a complete Race/Course extraction to generate auto-add.')
        run(decoder, 'autoadd', '--DEST', autoadd, retail, *demos)
    try:
        # When there are local files, import them first. Never go online after
        # an explicit --manual-dir or --offline request.
        if args.offline or args.manual_dir or any(p.suffix.lower() in ('.wbz', '.szs', '.zip')
                                                  for p in manual.iterdir()):
            try:
                py('fetch_rd_courses', *common, '--manual-dir', manual)
            except subprocess.CalledProcessError as error:
                if error.returncode != 1 or args.offline or args.manual_dir:
                    raise
                print('Import incomplete. Resuming online for remaining courses.', flush=True)
                py('fetch_rd_courses', *common)
        else:
            py('fetch_rd_courses', *common)
        py('fetch_rd_courses', *common, '--verify-only')
    except subprocess.CalledProcessError:
        checklist = BUILD / 'manual-courses.html'
        py('fetch_rd_courses', *common, '--manual-list', checklist)
        raise ValueError(f'Course preparation failed. See {checklist} and docs/MANUAL-COURSE-DOWNLOADS.md. '
                         'Keep data/course-inputs and rerun to resume. To build the usable subset, run '
                         'python3 tools/build_rd.py --from-downloads '
                         'with the same --allow-updated-courses setting and your disc/extraction.') from None


def prepare(args):
    cfl = local_path(args.cfl, [DATA / 'CFL_Res.dat', ROOT / 'CFL_Res.dat', GAME / 'mii/CFL_Res.dat'],
                     'Your 3DS CFL_Res.dat (--cfl)', args.prompt)
    require([cfl], 'Check --cfl')
    from stage_native_mii_resource import validate
    validate(cfl.read_bytes())
    music = args.music or ROOT / 'asset'
    expected = read(ROOT / 'config/rd-music.json')
    require([music / name for name in expected], 'Pass --music a folder containing audio/rd and audio/tracks.')
    python_setup(args.offline)
    extract(args)
    require([EXTRACTED / p for p in ('rel/StaticR.rel', 'Scene/UI/Font.szs', 'sound/revo_kart.brsar',
                                    'Boot/Strap/us/English.szs')], 'Complete your extraction with --disc.')
    copy_verified(EXTRACTED / 'rel/StaticR.rel', BUILD / 'itembox-retail.rel', digest(EXTRACTED / 'rel/StaticR.rel'))
    py('stage_native_mii_resource', cfl)
    copy_verified(BUILD / 'native-mii-resource/mii/CFL_Res.dat', GAME / 'mii/CFL_Res.dat', digest(cfl))
    print(f'Checking {len(expected)} local music files...', flush=True)
    for name, sha in expected.items():
        copy_verified(music / name, GAME / name, sha)
    dependency('cfl_tool', args.offline)
    py('generate_native_icon')
    courses(args)


def convert(args):
    stock = read(ROOT / 'project/wii-stock-assets.json')
    pack = ROOT / stock['race_pack']
    require([pack, GAME / 'models/roster.json', GAME / 'models/garage.json',
             BUILD / 'driver-effects/receipt.json', BUILD / 'battle-balloon-assets/receipt.json'],
            'Prepare the Wii base and roster first. See docs/BUILD.md and docs/MANUAL-RESOURCE-STAGES.md.')
    if digest(pack) != stock['race_pack_sha256']:
        raise ValueError('Stock race.pak must match project/wii-stock-assets.json. Keep the Wii base separate.')
    exporters(args.offline)
    py('unpack_szs', EXTRACTED / 'Race/Common.szs', 'assets/common')
    py('unpack_szs', EXTRACTED / 'Scene/UI/Font.szs', 'assets/race-ui/Font')
    if not (BUILD / 'audio/audio/manifest.json').is_file():
        py('cook_audio')
    py('generate_startline_policy')
    py('cook_retro_deluxe', '--keys', 'all', '--jobs', args.jobs)
    py('configure_retro_deluxe')
    from fetch_rd_courses import MANIFEST, load_manifest, course_stem
    keys = [course_stem(r['key']) for r in load_manifest(MANIFEST) if r['role'] == 'playable']
    require([BUILD / 'rd-maps' / (key + '.json') for key in keys] +
            [BUILD / 'rd-effects' / key / 'course-effects.json' for key in keys],
            'Prepare the remaining RD maps and effects before packing. See docs/MANUAL-BUILD.md.')
    py('configure_rd_maps')
    py('cook_race_extras', '--out', 'build/generated/mkw')


def pack():
    loose = BUILD / 'loose-resources'
    require([BUILD / p for p in ('rd-labels/receipt.json', 'rd-cups/receipt.json',
                                 'driver-effects/receipt.json', 'battle-balloon-assets/receipt.json')],
            'Prepare interface and racer assets as described in docs/MANUAL-BUILD.md.')
    if any(not (loose / name).is_dir() for name in ('Race', 'textures', 'models')):
        raise ValueError('Prepare build/loose-resources/{Race,textures,models} per docs/MANUAL-BUILD.md.')
    out = BUILD / 'rd-packs'
    out.mkdir(exist_ok=True)
    py('pack_menu_assets', '--output', BUILD / 'base-menu.pak')
    py('pack_rd_shared', '--base', BUILD / 'base-menu.pak', '--output', out / 'menu.pak')
    runtime = BUILD / 'runtime-files.json'
    with runtime.open('wb') as stream:
        py('resource_manifest', stdout=stream)
    py('pack_race_assets', runtime, BUILD / 'race.pak', '--exclude-menu', out / 'menu.pak')
    py('pack_racer_lod', '--base', BUILD / 'race.pak', '--overlay', GAME, '--output', BUILD / 'race-lod.pak')
    py('pack_mii_racers', '--base', BUILD / 'race-lod.pak', '--overlay', BUILD / 'mii-racers',
       '--output', out / 'race.pak')
    py('pack_rd_courses', '--keys', 'all')
    py('pack_rd_sd', 'courses')
    py('pack_rd_sd', 'resources', '--root', loose)
    for name in PAKS:
        with (out / name).open('rb') as stream:
            if stream.read(4) != b'MPK1':
                raise ValueError(f'Invalid pack {name}')
    print('Five packs ready in', out)


def stage_sd():
    """Export only release inputs, never the whole working SD tree or any saves."""
    destination = BUILD / 'rd-sd/3ds/rd-3ds'
    files = {name: BUILD / 'rd-packs' / name for name in PAKS}
    files['rd-3ds.3dsx'] = GAME / 'rd-3ds.3dsx'
    for name, source in read(BUILD / 'runtime-files.json').items():
        path = Path(name)
        if path.is_absolute() or '..' in path.parts or path.drive:
            raise ValueError(f'Invalid runtime path {name}')
        if path.parts[0] in ('audio', 'movies') or path.as_posix() in ('mii/CFL_Res.dat', 'mii/parts.mpr'):
            files[path.as_posix()] = Path(source)
    files.update({name: GAME / name for name in read(ROOT / 'config/rd-music.json')})
    for p in (GAME / 'movies').glob('*'):
        if p.suffix in ('.gmv', '.wav') and not p.name.startswith('.'):
            files.setdefault('movies/' + p.name, p)
    require(files.values(), 'Incomplete SD resources')
    for name, source in files.items():
        copy_verified(source, destination / name, digest(source))
    print('Staged SD files in', destination, flush=True)


def check(args):
    import rd_slots
    csv = args.slots or rd_slots.DEFAULT
    mapped = args.from_downloads or args.slots or (args.stage == 'auto' and csv.exists())
    if mapped:
        if args.from_downloads:
            print(f'Playable slot files present: {len(rd_slots.downloaded(args.from_downloads))} (presence only)')
        elif csv.exists():
            print(f'Assigned slots: {len(rd_slots.read_slots(csv))}. Unassigned slots are optional.')
    issues = [] if args.pack_only else program.preflight(args.headers, mapped=bool(mapped))
    for issue in issues:
        print(issue)
    if not args.pack_only:
        print(f'Program check: {len(issues)} issue(s)')
    if mapped:
        print('Course conversion and shared assets are not checked. See docs/COURSES.md.')
        return int(bool(issues))
    music = args.music or ROOT / 'asset'
    expected = read(ROOT / 'config/rd-music.json')
    print('Local music files present:', sum((music / n).is_file() for n in expected), '/', len(expected))
    from fetch_rd_courses import load_manifest, MANIFEST, course_stem
    inputs = [COURSES / (course_stem(r['key']) + '.szs') for r in load_manifest(MANIFEST)
              if r['role'] != 'package-only']
    print('Course inputs present:', sum(p.is_file() for p in inputs), '/', len(inputs))
    print('Resource counts above check presence only. See docs/BUILD.md for preparation and packing.')
    return int(bool(issues))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--stage', choices=('auto', 'prepare', 'courses', 'headers', 'convert', 'pack', 'program', 'all'),
                        default='auto', help='auto uses data/slots.csv, builds a prepared program or creates a blank slot table')
    mapping = parser.add_mutually_exclusive_group()
    mapping.add_argument('--from-downloads', type=Path, nargs='?', const=COURSES, metavar='DIR',
                         help='Build playable slots already staged by the downloader (default data/course-inputs)')
    parser.add_argument('--allow-updated-courses', action='store_true',
                        help='Accept structurally valid updates from trusted sources during download or slot import')
    parser.add_argument('--header-source', type=Path, help='Local Wii converter output or generated headers to import')
    mapping.add_argument('--slots', type=Path, help='Use a local slot CSV with --stage auto')
    parser.add_argument('--pack-only', action='store_true', help='Generate slot packs and headers without compiling the program')
    parser.add_argument('--init-slots', action='store_true', help='Create an empty slot CSV without overwriting')
    parser.add_argument('--extracted', type=Path, help='Existing RMCE01 extraction for a slot build')
    parser.add_argument('--check', action='store_true', help='Check program inputs and report local resource counts')
    parser.add_argument('--disc', type=Path, help='US RMCE01 ISO or WBFS')
    parser.add_argument('--cfl', type=Path, help='Your 3DS CFL_Res.dat')
    parser.add_argument('--music', type=Path, help='Music package root containing audio/')
    parser.add_argument('--headers', type=Path, default=BUILD / 'generated', help='Generated include root containing mkw/')
    parser.add_argument('--offline', action='store_true', help='Use already installed dependencies and local inputs only')
    parser.add_argument('--manual-dir', type=Path, help='Use only local course downloads in this folder')
    parser.add_argument('--keys', nargs='+', help='Limit --stage courses to selected keys')
    parser.add_argument('--wszst', default='wszst')
    parser.add_argument('--jobs', type=int, default=min(os.cpu_count() or 1, 4))
    parser.add_argument('--cia-art', type=Path, help='Also build a CIA with prepared icon.icn and banner.bnr')
    parser.add_argument('--cia-version', type=int, default=505)
    parser.add_argument('--prompt', action='store_true', help='Ask for missing disc and CFL paths')
    args = parser.parse_args()
    if not 1 <= args.jobs <= 32 or not 0 <= args.cia_version <= 65535:
        parser.error('Expected 1–32 jobs and a 16-bit CIA version')
    if args.keys and args.stage != 'courses':
        parser.error('--keys requires --stage courses')
    for key, value in vars(args).items():
        if isinstance(value, Path):
            setattr(args, key, value.expanduser().resolve())
    os.chdir(ROOT)
    os.environ['PYTHONUTF8'] = '1'
    sys.path.insert(0, str(ROOT / 'vendor/gclib'))
    os.environ['PYTHONPATH'] = str(ROOT / 'vendor/gclib') + os.pathsep + os.environ.get('PYTHONPATH', '')
    os.environ['PATH'] = os.pathsep.join([str(sdk.root() / 'tools/bin'), str(sdk.root() / 'devkitARM/bin'),
                                         os.environ.get('PATH', '')])
    stage = args.stage
    if args.allow_updated_courses and not (stage in ('courses','prepare') or args.from_downloads):
        parser.error('Use --allow-updated-courses with --stage courses, --stage prepare or --from-downloads')
    if args.from_downloads and args.init_slots:
        parser.error('Choose --from-downloads or --init-slots')
    if stage not in ('auto', 'headers') and (args.slots or args.from_downloads):
        parser.error('Use slot inputs with --stage auto or --stage headers')
    if stage != 'auto' and (args.init_slots or args.extracted or args.pack_only):
        parser.error('Slot options require --stage auto')
    if args.pack_only and (args.cia_art or args.init_slots):
        parser.error('--pack-only requires a slot table and cannot create a CIA')
    if args.pack_only and not args.slots and not args.from_downloads:
        args.slots = DATA / 'slots.csv'
    if args.check:
        return check(args)
    BUILD.mkdir(exist_ok=True)
    from rd_headers import repair
    if stage == 'headers':
        repair(args.headers, args.header_source, mapped=bool(args.slots or args.from_downloads))
        return 0
    if stage == 'auto':
        import rd_slots
        if args.init_slots:
            return rd_slots.template(args.slots or rd_slots.DEFAULT)
        if args.from_downloads or args.slots or rd_slots.DEFAULT.exists():
            args.slots = args.slots or rd_slots.DEFAULT
            if args.extracted and args.disc:
                parser.error('Choose --disc or --extracted')
            return rd_slots.build(args, sys.modules[__name__])
        if args.extracted or args.disc or args.cfl or args.music or args.manual_dir or (not args.header_source and program.preflight(args.headers)):
            return rd_slots.template(rd_slots.DEFAULT)
        stage = 'program'
    print('Retro Deluxe build:', stage, flush=True)
    if stage == 'all':
        print('The full run also needs prepared Wii, UI, map, effect and generated inputs. See docs/BUILD.md.', flush=True)
    if stage in ('prepare', 'all'):
        prepare(args)
    elif stage == 'courses':
        if args.disc:
            python_setup(args.offline)
            extract(args)
        else:
            dependency('gclib', args.offline or bool(args.manual_dir))
        courses(args)
    elif stage in ('convert', 'pack'):
        python_setup(args.offline)
    if stage in ('convert', 'all'):
        if stage == 'convert':
            py('fetch_rd_courses', '--output', COURSES, '--verify-only')
        convert(args)
    if stage in ('program', 'all'):
        repair(args.headers, args.header_source)
        program.build(args.headers, args.jobs, args.cia_art, args.cia_version)
        if stage == 'program':
            print('Program only. Use matching RD SD resources.')
    if stage in ('pack', 'all'):
        pack()
        if stage == 'all':
            stage_sd()
    print(f'Completed stage: {stage}', flush=True)
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit('Stopped. Verified course inputs remain available.')
    except (OSError, ValueError, EOFError, subprocess.CalledProcessError) as exc:
        sys.exit(f'Build stopped: {exc}\nSee docs/BUILD.md.')
