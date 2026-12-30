"""Rebuild RD metadata from local Wii converter outputs and reviewed RD recipes."""
from functools import lru_cache
import hashlib
import json
from pathlib import Path
import shutil
import tempfile

from build_rd_program import ROOT, SLOT_HEADERS

LIGHTS = {'course_lighting.hpp', 'course_bloom.hpp'}


def matches(data, pin):
    digest = hashlib.sha256(data.replace(b'\r\n', b'\n')).hexdigest()
    return digest == pin['sha256']


def metadata(root, out, missing):
    """No mesh or game files are needed to render these reviewed declarations."""
    from rd_stock_headers import DRAW_HEADERS, draw_policy
    for name in DRAW_HEADERS.intersection(missing):
        (out/name).write_text(draw_policy(name, root))
    layout = json.loads((root/'project/rd-header-layout.json').read_text())
    if 'course_catalog.hpp' in missing:
        from configure_retro_deluxe import emit
        profile = json.loads((root/'project/deluxe-official-catalog.json').read_text())
        rows = sorted((dict(e, asset_index=e['legacy_index'], content='rd_'+e['key'].replace(':','_'))
                       for c in profile['categories'] for e in c['entries']), key=lambda r:r['runtime_index'])
        sky = {r['content'] for r in rows} - set(layout['no_sky'])
        emit(profile, rows, out, sky_keys=sky)
    if 'course_effect_roots.hpp' in missing:
        lines = ['#pragma once', 'namespace mkw {',
                 'template<class Effects> bool courseEffectRootsPresent(const Effects& effects,unsigned course){',
                 'switch(course){']
        for item in layout['effects']:
            checks = '&&'.join(f'effects.find({json.dumps(n)})>=0' for n in item['roots']) or 'true'
            lines.append(f"case {1000+item['asset']}: return {checks};")
        lines.extend(['default: return false;', '}', '}', '}'])
        (out/'course_effect_roots.hpp').write_text('\n'.join(lines)+'\n')
    if 'course_shadow_lights.hpp' in missing:
        from configure_rd_shadow_lights import write_sources
        recipe = json.loads((root/'project/rd-shadow-lights.json').read_text())
        write_sources(recipe['entries'], out/'course_shadow_lights.hpp')
    if 'scene_shadow_lights.hpp' in missing:
        from configure_rd_scene_shadow_lights import generate
        generate(output=out/'scene_shadow_lights.hpp')


@lru_cache(maxsize=1)
def catalog_lighting(root):
    # One invocation can repair and then preflight. Keep only the two small
    # emitted tables in memory, never trust a manifest supplied by a build.

    from fetch_rd_courses import load_manifest, course_stem, check_decoded, read_u8, u8_members
    rows = sorted((course_stem(e['key'])+'.szs', e)
                  for e in load_manifest(root/'config/rd-release-courses.json')
                  if e['role'] != 'package-only')
    courses = root/'data/course-inputs'
    missing = [n for n,_ in rows if not (courses/n).is_file()]
    if missing:
        raise ValueError(f'{len(missing)} missing catalog inputs. Use --from-downloads to build a subset.')
    from cook_course_lighting import archive, lighting_from_files, header
    from configure_rd_lighting import bloom_header, parse_bloom
    common = root/'data/extracted/Race/Common.szs'
    disc = json.loads((root/'tools/release/usa-disc.json').read_text())
    if hashlib.sha256(common.read_bytes()).hexdigest() != disc['files']['Race/Common.szs']:
        raise ValueError('Expected Common.szs from the US RMCE01 revision 0 disc.')
    lightset = {Path(name).as_posix(): value for name, value in archive(common).items()}
    lights, blooms = [], []
    for name, row in rows:
        data = read_u8(courses/name)
        try:
            check_decoded(data, row)
        except ValueError as exc:
            raise ValueError(f'{name}: {exc} Use --from-downloads for updated courses.') from exc
        files = {k.decode('latin1'): data[pos:pos+size]
                 for k, (pos, size) in u8_members(data).items() if k.startswith(b'posteffect/')}
        key = 'Race/Course/'+name
        lights.append((key, lighting_from_files(files, lightset['lightset/default.blight'],
                                              lightset['lightset/default.blmap'])))
        if 'posteffect/posteffect.bblm' in files:
            blooms.append((key, parse_bloom(files['posteffect/posteffect.bblm'])))
    return {'course_lighting.hpp': header(lights).encode(),
            'course_bloom.hpp': bloom_header(blooms).encode()}


def candidates(root, headers, source, name):
    if source:
        for suffix in ('build/generated/mkw', 'include/mkw', 'mkw', ''):
            yield source/suffix/name
    yield headers/'mkw'/name
    yield root/'include/mkw'/name


def repair(headers, source=None, *, mapped=False, root=ROOT):
    """Write only verified inputs. Leave unmatched candidates intact for diagnosis."""
    if source and not source.is_dir():
        raise ValueError(f'Header source is not a directory: {source}')
    wii = source if source and (source / 'assets').is_dir() else root
    pins = json.loads((root/'config/generated-inputs.json').read_text())['files']
    required = {Path(k).name:v for k,v in pins.items() if not mapped or Path(k).name not in SLOT_HEADERS}
    pending, issues, verified = {}, {}, {}
    target = headers/'mkw'
    for name, pin in required.items():
        paths = [p for p in candidates(root,headers,source,name) if p.is_file()]
        for p in paths:
            raw = p.read_bytes()
            if matches(raw,pin):
                if p != target/name:
                    verified[name] = raw
                break
        else:
            pending[name] = paths
    with tempfile.TemporaryDirectory() as d:
        out = Path(d)
        metadata(root,out,pending)
        if LIGHTS.intersection(pending):
            try:
                # The historical tables include two retired archives. For
                # today's catalog compare to a fresh render of pinned inputs.
                for name, data in catalog_lighting(root).items():
                    if name in pending:
                        verified[name] = data
            except (ImportError, OSError, ValueError) as exc:
                for name in LIGHTS.intersection(pending):
                    issues[name] = str(exc)
        for name,paths in pending.items():
            if name in verified:
                continue
            generated = out/name
            if generated.exists():
                data = generated.read_bytes()
                if matches(data,required[name]):
                    verified[name] = data
                else:
                    issues[name] = 'generated table differs from RD. Check the source revision or use --from-downloads.'
                continue
            if name in issues:
                continue
            if not paths:
                issues[name] = 'missing converter input (see docs/MANUAL-RESOURCE-STAGES.md)'
                continue
            import rd_stock_headers
            import rd_ui_headers
            module = rd_stock_headers if name in rd_stock_headers.NAMES else rd_ui_headers
            for path in paths:
                try:
                    data = module.repair(name, path.read_text(encoding='utf-8-sig'), root, wii=wii).encode()
                    if not matches(data,required[name]):
                        raise ValueError('conversion did not match the release SHA-256')
                    verified[name] = data
                    issues.pop(name,None)
                    break
                except (ImportError, OSError, ValueError, KeyError, IndexError) as exc:
                    issues[name] = f'{path}: {exc}'
    installed = 0
    if verified:
        target.mkdir(exist_ok=True,parents=True)
        backup = None
        for name,data in verified.items():
            path = target/name
            if path.is_file() and path.read_bytes().replace(b'\r\n', b'\n') == data:
                continue
            if path.exists():
                if backup is None:
                    (root/'build').mkdir(exist_ok=True)
                    backup = Path(tempfile.mkdtemp(prefix='previous-headers-',dir=root/'build'))
                    print('Preserving previous files in',backup)
                shutil.copyfile(path,backup/name)
            with tempfile.NamedTemporaryFile(dir=target,delete=False) as tmp:
                tmp.write(data)
            Path(tmp.name).replace(path)
            installed += 1
    print(f'RD headers: {len(required)-len(issues)}/{len(required)} verified, {installed} installed.')
    for name,reason in issues.items():
        print(f'  {name}: {reason}')
    if issues:
        raise ValueError('Some RD inputs still need conversion. See docs/BUILD.md#repair-generated-headers.')
