#!/usr/bin/env python3
"""Stage Wii/GCN license-card artwork from original Wii resources.

Default: PNGs, provenance and a proposed sprite table only. No compiler,
tex3ds, PAK writer or game-directory writes. Existing sprite UVs and texture
sizes stay unchanged. --convert is a separate later asset stage.
"""
import argparse
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'vendor/gclib'))
import numpy as np
from PIL import Image, ImageFilter, ImageOps
from cook_race_hud import font_strings
from cook_race_items import decode_tpl
from menu_layout import controller_animations, pane_nodes, render_layout
from verify_menu_retail import BASE, EXPECTED_HASH

SOURCE_SHA = 'a450c31811f00557571099cf5aa4095aa5992a0b9a2bac859036552dd5f4d108'
ICON_PANES = ('n_', 'r_')
TROPHY_PANES = ('cc50_', 'cc100_', 'cc150_', 'cc_mirror_')
# Only the header's interior changes. The surrounding bevel, central group
# divider, CC rows and all 32 result cells remain original source pixels.
GROUPS = [('Wii', (98, 68, 164, 82), [105, 122, 139, 156]),
          ('GCN', (166, 68, 232, 82), [173, 190, 207, 224])]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def resample(image, size):
    return image.convert('RGBa').resize(size, Image.Resampling.LANCZOS).convert('RGBA')


def header_art(source, font, gamecube_label="GCN"):
    groups = [(gamecube_label if text == "GCN" else text, rect, samples)
              for text, rect, samples in GROUPS]
    assert source.size == (250, 166)
    before = np.asarray(source.convert('RGBA'))
    after = before.copy()
    glyphs = font_strings(font, [g[0] for g in groups])
    for text, (left, top, right, bottom), samples in groups:
        # Interpolate original interior colors, retaining the authored blue
        # and green shade ramp while removing the three inner cell dividers.
        for y in range(top, bottom):
            for channel in range(4):
                after[y, left:right, channel] = np.rint(np.interp(
                    np.arange(left, right), samples, before[y, samples, channel]))
    image = Image.fromarray(after)
    for text, (left, top, right, bottom), _ in groups:
        glyph = glyphs[text]
        glyph = glyph.crop(glyph.getchannel('A').getbbox())
        height = 12
        size = (round(glyph.width * height / glyph.height), height)
        glyph = resample(glyph, size)
        image.alpha_composite(glyph, ((left + right - size[0]) // 2,
                                      (top + bottom - height) // 2))
    changed = np.any(np.asarray(image) != before, axis=2)
    allowed = np.zeros(changed.shape, dtype=bool)
    for _, (l, t, r, b), _ in groups:
        allowed[t:b, l:r] = True
    assert not np.any(changed & ~allowed)
    return image, int(changed.sum())


def scrolling_art(source):
    # Keep the native bevel, portrait surround and blue engine-class rail.
    # Clear only the part replaced by the scrolling column and header.
    art = source.copy()
    bounds = (98, 68, 232, 149)
    art.paste((0, 0, 0, 0), bounds)
    changed = np.any(np.asarray(art) != np.asarray(source), axis=2)
    mask = np.zeros((166, 250), dtype=bool)
    mask[68:149, 98:232] = True
    assert not np.any(changed & ~mask)
    return art, int(changed.sum())


def scrolling_label(glyph):
    glyph = glyph.crop(glyph.getchannel('A').getbbox())
    width = min(42, round(glyph.width * 11 / glyph.height))
    glyph = resample(glyph, (width, 11))
    # Match the softened type rendered into the existing card panels.
    return resample(resample(glyph, (max(1, round(width * .66)), 7)), (width, 11))


def scrolling_labels(source, font, path):
    labels = ('SNES', 'N64', 'GBA', 'GCN', 'DS', 'Wii', '3DS', 'Wii U',
              'SW', 'SW2', 'Tour', 'GP', 'DKR', 'NGC', 'GC')
    atlas = Image.new('RGBA', (256, 128))
    for index, (label, glyph) in enumerate(font_strings(font, labels).items()):
        assert labels[index] == label
        glyph = scrolling_label(glyph)
        x, y = index % 5 * 48, index // 5 * 16
        atlas.alpha_composite(glyph, (x + (48 - glyph.width) // 2, y + 2))
    # Repeating gutters let linear filtering sample the neighbouring column
    # across the seam, without bleeding from other parts of the atlas.
    tile = source.crop((114, 83, 131, 149))
    strip = Image.new('RGBA', (51, 68))
    for x in (0, 17, 34):
        strip.paste(tile, (x, 1))
    strip.paste(strip.crop((0, 1, 51, 2)), (0, 0))
    strip.paste(strip.crop((0, 66, 51, 67)), (0, 67))
    atlas.paste(strip.convert('RGBa').filter(ImageFilter.GaussianBlur(.5)).convert('RGBA'), (0, 55))
    head = source.crop((105, 68, 106, 83)).convert('L')
    head = ImageOps.autocontrast(head, cutoff=0).point(lambda v: 150 + 105 * v // 255)
    head = Image.merge('RGBA', (head, head, head, Image.new('L', head.size, 255)))
    atlas.paste(head.resize((8, 15)), (56, 56))
    path.parent.mkdir(parents=True, exist_ok=True)
    atlas.save(path)


def switch_header_art(font, output):
    import subprocess
    from devkitpro import tool
    atlas = Image.new('RGBA', (128, 32))
    for i, glyph in enumerate(font_strings(font, ['NS', 'NS2', 'TOUR', 'ARC']).values()):
        ink = scrolling_label(glyph)
        atlas.alpha_composite(ink, ((i % 2) * 48 + (48 - ink.width) // 2, 2 + (i // 2) * 16))
    png = output / 'license_switch_prefixes.png'
    texture = png.with_suffix('.t3x')
    atlas.save(png)
    subprocess.run([str(tool('tex3ds')), '-f', 'rgba8', '-z', 'lz11', '-o', str(texture), str(png)], check=True)
    data = texture.read_bytes()
    lines = ['// Generated by tools/configure_rd_license_headers.py --switch-header.',
             '#pragma once', '#include <cstdint>', 'namespace mkw {',
             'inline constexpr char LicenseSwitchTexturePath[]="textures/ui_license_switch_prefixes.t3x";',
             'inline constexpr std::uint8_t LicenseSwitchTextureData[]{']
    lines.extend('    '+','.join(map(str, data[i:i+24]))+',' for i in range(0,len(data),24))
    lines.extend(('};', '}', ''))
    (output/'rd_license_switch_art.hpp').write_text('\n'.join(lines))


def rgba8_tpl(image, path):
    """Lossless temporary source override for the existing BRLYT renderer."""
    w, h = image.size
    pixels = np.zeros(((h + 3) // 4 * 4, (w + 3) // 4 * 4, 4), dtype=np.uint8)
    pixels[:h, :w] = np.asarray(image)
    body = bytearray()
    for y in range(0, pixels.shape[0], 4):
        for x in range(0, pixels.shape[1], 4):
            tile = pixels[y:y+4, x:x+4].reshape(16, 4)
            body.extend(tile[:, [3, 0]].tobytes())
            body.extend(tile[:, [1, 2]].tobytes())
    head = struct.pack('>5I', 0x20af30, 1, 12, 20, 0)
    head += struct.pack('>HHIIIIIIfBBBB', h, w, 6, 64, 0, 0, 1, 1, 0., 0, 0, 0, 0)
    path.write_bytes(head.ljust(64, b'\0') + body)
    assert decode_tpl(path).tobytes() == image.tobytes()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--gamecube-label', choices=('NGC', 'GCN', 'GC'), default='GCN')
    parser.add_argument('--convert', action='store_true', help='Later only: run tex3ds into staging, never publish')
    parser.add_argument('--scrolling', action='store_true', help='Remove the old baked results grid')
    parser.add_argument('--switch-header', action='store_true', help='Cook NS, NS2, TOUR and ARC labels for the scrolling card')
    args = parser.parse_args()
    out = args.output.resolve()
    for forbidden in (ROOT/'sd-card', ROOT/'releases'):
        assert not out.is_relative_to(forbidden.resolve()), 'Use a staging directory'
    out.mkdir(parents=True, exist_ok=True)
    source = ROOT/'assets/rd-ui/Title/button/timg/tt_license_icon_004.tpl'
    font = ROOT.parent/'mkw-3ds-build/builder/assets/race-ui/Font/kart_kanji_font.brfnt'
    if args.switch_header:
        switch_header_art(font, out)
        return
    assert sha(source) == SOURCE_SHA
    original = decode_tpl(source)
    art, changed = scrolling_art(original) if args.scrolling else header_art(original, font, args.gamecube_label)
    original.save(out/'source.png')
    art.save(out/'header-source.png')
    tpl = out/'header-source.tpl'
    rgba8_tpl(art, tpl)
    sprite_table = (ROOT/'include/mkw/menu_assets.hpp').read_text()
    panels = sprite_table.split('inline constexpr UiPanelInfo UiPanels[]={', 1)[1].split('};', 1)[0]
    rel = ROOT.parent/'mkw-3ds-build/builder/build/itembox-retail.rel'
    assert sha(rel) == EXPECTED_HASH
    raw = rel.read_bytes()
    palette = [[list(struct.unpack_from('>4h', raw, 0x8088fd18-BASE+slot*24+i*8))
                for i in range(3)] for slot in range(6)]
    inputs = {str(source): sha(source), str(font): sha(font), str(rel): EXPECTED_HASH}
    def record(path):
        inputs[str(path)] = sha(path)
    records = []
    staged = {}
    for position in ('center', 'top', 'bottom'):
        relative = ('MenuOther/control/blyt/common_w076_license_icon_center.brlyt'
                    if position == 'center' else f'Title/button/blyt/common_w076_license_icon_tex_{position}.brlyt')
        path = ROOT.parent/'mkw-3ds-build/builder/assets/menu-ui'/relative
        bindings = next((c for c in (path.parent.parent/'ctrl').glob('*.brctr')
                         if not c.name.startswith('._') and controller_animations(c)['layout'] == path.stem), None)
        bound = controller_animations(bindings) if bindings else None
        if bindings:
            record(bindings)
        for kind in ('used', 'empty'):
            for state in (('',) if position == 'center' else ('free', 'select')):
                key = f'license_{position}_{kind}' + ('_'+state if state else '')
                animations, groups = [], []
                if bound and state:
                    for group in bound['groups']:
                        wanted = {'Select': state.title(), 'Loop': 'Loop', 'SelectIn': 'SelectStop',
                                  'OK': 'OKStop', 'Active': 'Active'}.get(group['name'])
                        for entry in group['animations']:
                            if entry['name'] == wanted:
                                animations.append(path.parent.parent/'anim'/entry['file'])
                                groups.append(group['panes'])
                c0, c1, base = palette[5 if state == 'free' else 1]
                colors = {'fuchi_pattern': [c0, c1, [255]*4], 'color_base': [base, base, [255]*4]} if state else {}
                overrides = {'mii': {'visible': False}}
                exclude = TROPHY_PANES + ICON_PANES
                if args.scrolling:
                    exclude += ('bronze_color', 'silver_color', 'gold_color')
                row = re.search(r'^\{"'+re.escape(key)+r'",([^}]+)\},$', panels, re.M)
                x, y, w, h = (round(float(field.rstrip('f'))) for field in row[1].split(','))
                rect = [x, y, x+w, y+h]
                keepEmptyGrid = args.scrolling and kind == 'empty'
                image, bounds, panes = render_layout(path, record, animations, bounds=rect,
                    exclude=exclude, pane_overrides=overrides, material_overrides=colors,
                    animation_groups=groups if animations else None,
                    texture_overrides=None if keepEmptyGrid else {'waku': tpl})
                # Use the original projected card as the reference for the
                # protected artwork, including its post-resize pixels.
                old, _, old_panes = render_layout(path, record, animations, bounds=rect,
                    exclude=exclude, pane_overrides=overrides, material_overrides=colors,
                    animation_groups=groups if animations else None)
                assert old_panes == panes and bounds == rect
                mask = np.any(np.asarray(image) != np.asarray(old), axis=2)
                assert bool(mask.any()) != keepEmptyGrid, key
                # Existing native result cells must be below the changed header.
                if not args.scrolling:
                    bottom = max(np.where(mask)[0]) + bounds[1]
                    assert bottom < panes['cc50_00']['rect'][1] + 1, (key, bottom)
                image.save(out/(key+'.png'))
                staged[key] = image
                w, h = image.size
                line = re.search(r'^\{"'+re.escape(key)+r'","textures/[^\n]+$', sprite_table, re.M).group()
                fields = line[1:-2].split(',')
                assert (float(fields[2][:-1]), float(fields[3][:-1])) == (w, h)
                u, v = (float(fields[k][:-1]) for k in (4, 5))
                capacity = int(fields[-1])
                candidates = []
                # Reuse the current forward-authored sprite table, including
                # fitted 3DS raster sizes. Do not inspect production textures.
                for tw in (8, 16, 32, 64, 128, 256, 512, 1024):
                    for th in (8, 16, 32, 64, 128, 256, 512, 1024):
                        cw, ch = round(u*tw), round(v*th)
                        if tw*th*4 != capacity or cw < 1 or ch < 1:
                            continue
                        if abs(cw-u*tw) > .0001 or abs(ch-v*th) > .0001:
                            continue
                        native_ratio = w/h*(400/608)/(240/456)
                        score = abs(np.log((cw/ch)/native_ratio))
                        candidates.append((score, (tw, th), (cw, ch)))
                assert candidates, key
                _, pad, raster = min(candidates)
                canvas = Image.new('RGBA', pad)
                fitted = resample(image, raster)
                if args.scrolling and not keepEmptyGrid:
                    baseline = resample(old, raster)
                    l, t, r, b = panes['waku']['rect']
                    px = ((np.arange(raster[0]) + .5) * w / raster[0] + bounds[0] - l) * 250 / (r-l)
                    py = ((np.arange(raster[1]) + .5) * h / raster[1] + bounds[1] - t) * 166 / (b-t)
                    inside = (px[None, :] >= 98) & (px[None, :] < 232) & (py[:, None] >= 68) & (py[:, None] < 149)
                    fitted = Image.composite(fitted, baseline, Image.fromarray(inside.astype(np.uint8)*255))
                    assert np.array_equal(np.asarray(fitted)[~inside], np.asarray(baseline)[~inside])
                canvas.paste(fitted, (0, 0))
                target = out/'textures'/('ui_'+key+'.png')
                target.parent.mkdir(exist_ok=True)
                canvas.save(target)
                records.append(dict(key=key, path=f'textures/ui_{key}.t3x', png=str(target),
                    bounds=bounds, width=w, height=h, padded=list(pad), raster=list(raster), u=u, v=v,
                    textureBytes=capacity, spriteRow=line, sha256=sha(target), changedPixels=int(mask.sum())))
    (out/'sprite-rows.inc').write_text('\n'.join(r['spriteRow'] for r in records)+'\n')
    # Enlarged source card preview, no emulator or synthetic gameplay claim.
    art.resize((750, 498), Image.Resampling.NEAREST).save(out/'preview.png')
    if args.scrolling:
        label_png = out/'textures/ui_license_scroll.png'
        scrolling_labels(original, font, label_png)
    if args.convert:
        import subprocess
        from devkitpro import tool
        for row in records:
            png = Path(row['png'])
            subprocess.run([str(tool('tex3ds')), '-f', 'rgba8', '-z', 'lz11', '-o', str(png.with_suffix('.t3x')), str(png)], check=True)
        if args.scrolling:
            subprocess.run([str(tool('tex3ds')), '-f', 'rgba8', '-z', 'lz11', '-o',
                            str(label_png.with_suffix('.t3x')), str(label_png)], check=True)
    receipt = dict(gameCubeLabel=args.gamecube_label, sourceHashes=inputs, sourceTextureSha256=SOURCE_SHA, font='original Wii kart_kanji_font',
        sourceChangedPixels=changed, headerRectangles=[(args.gamecube_label if g[0] == 'GCN' else g[0], g[1]) for g in GROUPS],
        resultGridPixelsUnchanged=not args.scrolling,
        clearedSourceRectangle=[98, 68, 232, 149] if args.scrolling else None,
        emptyCardsKeepNativeGrid=bool(args.scrolling),
        cookedPixelsOutsideGridMatchOriginal=bool(args.scrolling),
        allPanePosesUnchanged=True, cupIconsRemovedInComposer=True,
        panelCount=len(records), panels=records, sourceHeaderUpdated=False, spriteUVsAndCapacityUnchanged=True,
        assetsConverted=args.convert, programBuilt=False, published=False)
    (out/'receipt.json').write_text(json.dumps(receipt, ensure_ascii=False, indent=2)+'\n')
    print('PASS', len(records), 'staged card PNGs; pane poses unchanged')


if __name__ == '__main__':
    main()
