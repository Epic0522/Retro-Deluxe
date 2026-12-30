"""Build the RD program with devkitARM and the source release's pinned inputs."""
import hashlib
import json
import shutil
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import build_scene_shaders
import devkitpro as sdk

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / 'build'
SLOT_HEADERS = ('course_catalog.hpp', 'course_effect_roots.hpp', 'rd_map_assets.hpp',
                'course_lighting.hpp', 'course_bloom.hpp', 'course_shadow_lights.hpp')
OBJ = BUILD / 'rd-objects'
GAME = ROOT / 'sd-card/3ds/rd-3ds'
ARM = ['-march=armv6k', '-mtune=mpcore', '-mfloat-abi=hard', '-mtp=soft']
WRAPS = ['linearAlloc', 'linearMemAlign', 'linearRealloc', 'linearGetSize',
         'linearFree', 'linearSpaceFree', 'fopen']


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def preflight(headers, mapped=False):
    tools = [sdk.arm('arm-none-eabi-' + n) for n in ('gcc', 'g++', 'ar')]
    tools += [sdk.tool('3dsxtool'), sdk.tool('picasso'), sdk.root() / 'libctru/lib/libctru.a']
    issues = [f'Missing {p} (check DEVKITPRO)' for p in tools if not p.is_file()]
    sources = (ROOT / 'docs/MANUAL-PROGRAM-SOURCES.txt').read_text().splitlines()
    if not sources or len(sources) != len(set(sources)):
        issues.append('Empty or duplicate entries in docs/MANUAL-PROGRAM-SOURCES.txt')
    issues += ['Missing source ' + s for s in sources if not (ROOT / s).is_file()]
    from rd_headers import LIGHTS, catalog_lighting, matches
    files = json.loads((ROOT / 'config/generated-inputs.json').read_text())['files']
    for name, expected in files.items():
        if mapped and name.removeprefix('mkw/') in SLOT_HEADERS:
            continue
        path = next((base / name for base in (headers, ROOT / 'include')
                     if (base / name).is_file()), None)
        if path is None:
            issues.append(f'Missing generated input {name}')
        elif not matches(path.read_bytes(), expected):
            if path.name in LIGHTS:
                try:
                    if path.read_bytes().replace(b'\r\n', b'\n') == catalog_lighting(ROOT)[path.name]:
                        continue
                except (ImportError, OSError, ValueError) as exc:
                    issues.append(f'{path.name}: {exc}')
                    continue
            issues.append(f'Generated input differs from the RD manifest: {path}')
    return issues


def run(*args):
    subprocess.run([str(x) for x in args], cwd=ROOT, check=True)


def compile_set(sources, compiler, flags, jobs, includes, label):
    # Invalidate all objects in this group after an SDK, flag or header change.
    signature = hashlib.sha256(subprocess.check_output([compiler, '--version']))
    signature.update(json.dumps([str(compiler), *flags]).encode())
    if label == 'RD':
        signature.update(bytes.fromhex(digest(BUILD / 'shader_data.hpp')))
    for directory in includes:
        for path in sorted(directory.rglob('*')):
            if path.suffix in ('.h', '.hh', '.hpp', '.inc', '.inl', '.ipp', '.tpp') and not path.name.startswith('._'):
                signature.update(str(path).encode() + bytes.fromhex(digest(path)))

    def compile_one(source):
        obj = OBJ / (source.as_posix() + '.o')
        stamp = obj.with_suffix('.sha256')
        key = signature.hexdigest() + digest(ROOT / source)
        if obj.is_file() and stamp.is_file() and stamp.read_text() == key:
            return obj
        obj.parent.mkdir(exist_ok=True, parents=True)
        temporary = obj.with_suffix('.tmp.o')
        extra = ['-flto=auto'] if source.suffix == '.cc' else []
        run(compiler, *flags, *extra, '-c', source, '-o', temporary)
        stamp.unlink(missing_ok=True)
        temporary.replace(obj)
        stamp.write_text(key)
        return obj

    print(f'{label}: {len(sources)} source files', flush=True)
    objects = []
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for obj in pool.map(compile_one, sources):
            objects.append(obj.relative_to(ROOT))
            if len(objects) % 25 == 0 or len(objects) == len(sources):
                print(f'  {len(objects)}/{len(sources)}', flush=True)
    return objects


def libraries(jobs):
    folder = BUILD / 'native-mii'
    folder.mkdir(exist_ok=True)
    shader = folder / 'vshader.shbin'
    run(sdk.tool('picasso'), '-o', shader, 'vendor/cfl-mii/source/vshader.v.pica')
    (folder / 'vshader_shbin.h').write_text(
        '#include <3ds/types.h>\nstatic const u8 vshader_shbin[] __attribute__((aligned(4)))={'
        + ','.join(map(str, shader.read_bytes())) +
        '};\nstatic const u32 vshader_shbin_size=sizeof(vshader_shbin);\n')
    specs = json.loads((ROOT / 'docs/MANUAL-LIBRARY-FLAGS.json').read_text())
    for vendor, key, archive in [('citro3d', 'hardware_sdk', 'libcitro3d.a'),
                                 ('cfl-mii', 'native_mii', 'libCFL.a')]:
        flags = [flag.replace('<SOURCE_ROOT>', '.').replace('<DEVKITPRO>', sdk.root().as_posix())
                 .replace('<EXTERNAL_OUTPUT>', 'build') for flag in specs[key]['flags']]
        includes = [ROOT / flag[2:] for flag in flags if flag.startswith('-I')]
        src = ROOT / 'vendor' / vendor / 'source'
        sources = sorted(p.relative_to(ROOT) for p in src.rglob('*')
                         if p.suffix in ('.c', '.S', '.s') and not p.name.startswith('._'))
        objects = compile_set(sources, sdk.arm('arm-none-eabi-gcc'), flags, jobs, includes + [src], vendor)
        temp = BUILD / (archive + '.tmp')
        temp.unlink(missing_ok=True)
        run(sdk.arm('arm-none-eabi-ar'), 'rcs', temp, *objects)
        temp.replace(BUILD / archive)


def build(headers, jobs, art=None, version=505, *, slot_headers=None, game=GAME):
    issues = preflight(headers, mapped=slot_headers is not None)
    if slot_headers:
        for name in SLOT_HEADERS:
            if not (slot_headers / 'mkw' / name).is_file():
                issues.append('Missing slot header ' + name)
    if issues:
        raise ValueError('\n'.join(issues) + '\nSee docs/BUILD.md for generated input requirements.')
    if art and not all((art / n).is_file() for n in ('banner.bnr', 'icon.icn')):
        raise ValueError('CIA artwork must include banner.bnr and icon.icn')
    print('Building and validating shaders...', flush=True)
    build_scene_shaders.build(ROOT)
    libraries(jobs)
    includes = [ROOT / 'vendor/kinoko/include', ROOT / 'vendor/kinoko/source', headers,
                ROOT / 'include', ROOT / 'vendor/cfl-mii/include', ROOT / 'vendor/citro3d/include',
                sdk.root() / 'libctru/include']
    flags = ARM + ['-std=gnu++23', '-O2', '-g', '-ffp-contract=off', '-mword-relocations',
                   '-ffunction-sections', '-fdata-sections', '-fno-exceptions', '-fno-rtti',
                   '-fcheck-new', '-fno-strict-aliasing', '-D__3DS__', '-DREVOLUTION',
                   '-DMKW_RELEASE', '-DKINOKO_QUIET', '-Wno-psabi', '-Wno-attributes', f'-ffile-prefix-map={ROOT}/=']
    if slot_headers:
        flags.append('-DMKW_SLOT_BUILD')
        includes.insert(0, slot_headers)
    flags += ['-I' + path.as_posix() for path in includes] + ['-Ibuild']
    sources = [Path(s) for s in (ROOT / 'docs/MANUAL-PROGRAM-SOURCES.txt').read_text().splitlines()]
    cxx = sdk.arm('arm-none-eabi-g++')
    objects = compile_set(sources, cxx, flags, jobs, includes + [ROOT / 'src'], 'RD')
    (BUILD / 'objects.rsp').write_text(''.join(f'"{p.as_posix()}"\n' for p in objects))
    elf = BUILD / 'rd-3ds.elf'
    print('Linking RD...', flush=True)
    run(cxx, *ARM, f'-flto={jobs}', '-O2', '-g', '-ffp-contract=off', '-specs=3dsx.specs', '-Wno-psabi',
        '-Wl,--gc-sections', *['-Wl,--wrap=' + name for name in WRAPS], '@build/objects.rsp',
        'build/libCFL.a', 'build/libcitro3d.a', '-L' + str(sdk.root() / 'libctru/lib'),
        '-lctru', '-lm', '-o', elf)
    game.mkdir(parents=True, exist_ok=True)
    tmp = BUILD / 'rd-3ds.3dsx'
    run(sdk.tool('3dsxtool'), elf, tmp)
    with tmp.open('rb') as stream:
        if tmp.stat().st_size < 32 or stream.read(4) != b'3DSX':
            raise ValueError('3dsxtool did not produce a valid 3DSX header')
    program = game / tmp.name
    tmp.replace(program)
    print('Built', program, digest(program), flush=True)
    if art:
        template = (ROOT / 'tools/release/mkw-3ds.rsf').read_text()
        block = 'RomFs:\n  RootPath: $(APP_ROMFS)\n'
        if template.count(block) != 1:
            raise ValueError('Unexpected RomFS block in RSF')
        rsf = BUILD / 'external-sd.rsf'
        rsf.write_text(template.replace(block, ''))
        cia = BUILD / 'Mario-Kart-Retro-Deluxe.cia'
        tool = shutil.which('makerom') or sdk.tool('makerom')
        staging = BUILD / 'rd-external-sd.tmp.cia'
        print('Packaging CIA...', flush=True)
        run(tool, '-f', 'cia', '-target', 't', '-exefslogo', '-elf', elf, '-rsf', rsf,
            '-icon', art / 'icon.icn', '-banner', art / 'banner.bnr', '-ver', version,
            '-DAPP_REMASTER=0', '-o', staging)
        staging.replace(cia)
        print('Built', cia, digest(cia), flush=True)
