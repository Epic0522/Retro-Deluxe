"""Turn the Wii UI cook's C++ metadata into the matching RD release layout.

These transforms only describe UI elements. They read the player's generated
tables and font metrics and never require a reference copy of the RD headers.
The build checks each emitted header against the release SHA-256 manifest.
"""
import json
from pathlib import Path
import re
import string

NAMES = frozenset({
    'battle_map_assets.hpp', 'menu_assets.hpp', 'menu_footer_text.inc',
    'menu_movie_assets.hpp', 'menu_record_text.inc', 'race_assets.hpp',
    'race_flow_layout.hpp', 'race_intro_layout.hpp',
})


def _once(text, marker, replacement):
    if text.count(marker) != 1:
        raise ValueError(f'Expected one UI marker {marker[:60]!r}')
    return text.replace(marker, replacement, 1)


def _insert_rows(text, declaration, rows):
    marker = declaration + '[]={\n'
    start = text.index(marker) + len(marker)
    end = text.index('\n};', start)
    return text[:end] + '\n' + '\n'.join(rows) + text[end:]


def _caption(key, width, caption):
    # Footer atlas captions occupy one 28px row in a power-of-two texture.
    padded = 1 << (width - 1).bit_length()
    return ('{"' + key + '","textures/ui_' + key + '.t3x",'
            f'{width}.f,28.f,{width/padded:.9f}f,0.875000000f,'
            f'{json.dumps(caption)},0,33,{padded*32*4}}},\n')


def _menu(text):
    # The free-roam and optimized caption cookers may have run already.
    # Place their definitions once, in release atlas order.
    text = re.sub(r'^\{"(?:title_(?:blur_)?scene(?:_\d+)?|variant_caption_Optimized(?: \(Route 1\))?|rule_value_caption_Meltdown)",.*\n',
                  '', text, flags=re.M)
    # Some converter revisions already emit settings and rule animations.
    # Normalize their position to the frozen RD atlas order.
    text = text.replace('#include <mkw/rd_settings_text.inc>\n', '')
    text = re.sub(r'^\{"rule_(?:base|option|chosen)(?:_(?:selectin|ok)","text_light_0[12]",|","text_light_0[12]","","(?:SelectIn|OK)",).*\n',
                  '', text, flags=re.M)
    sprites = 'inline constexpr UiSpriteInfo UiSprites[]={\n'
    text = _once(text, sprites, sprites +
                 '{"rd_title_atlas","textures/ui_rd_title_atlas.t3x",512.f,512.f,1.f,1.f,"",0,0,1048576},\n'
                 '{"title_crt_mask","textures/ui_title_crt_mask.t3x",100.f,120.f,0.78125f,0.9375f,"",0,0,65536},\n')
    license_icon = '{"license_icon_n_0_kinoko","textures/'
    text = _once(text, license_icon,
                 '{"license_scroll","textures/ui_license_scroll.t3x",256.f,128.f,1.f,1.f,"",0,0,131072},\n' + license_icon)
    text = _once(text, '#include <mkw/menu_footer_text.inc>', """#include <mkw/rd_cup_icons.inc>
#include <mkw/rd_menu_labels.inc>
#include <mkw/menu_footer_text.inc>
#include <mkw/rd_settings_text.inc>
#include <mkw/rd_graphics_text.inc>
#include <mkw/rd_unlock_text.inc>
#include <mkw/rd_gamecube_names.inc>
#include <mkw/rd_switch_menu_labels.inc>
#include <mkw/rd_world_menu_labels.inc>
#include <mkw/rd_course_variant_labels.inc>
{"license_switch_prefixes","textures/ui_license_switch_prefixes.t3x",128.f,32.f,1.f,1.f,"",0,0,16384},
#include <mkw/rd_arcade_menu_labels.inc>
#include <mkw/rd_rules_text.inc>
#include <mkw/rd_free_roam_caption.inc>
{"variant_caption_Optimized","textures/ui_rd_variant_Optimized.t3x",189.f,51.f,0.523437500f,0.562500000f,"Optimized",0,0,16384},
{"variant_caption_Optimized (Route 1)","textures/ui_rd_variant_OptimizedRoute.t3x",380.f,51.f,0.527343750f,0.562500000f,"Optimized (Route 1)",0,0,32768},
{"rule_value_caption_Meltdown","textures/ui_rule_value_325e111f0fcf34f0.t3x",188.f,51.f,0.921875000f,1.000000000f,"Meltdown",0,0,4096},
{"footer_caption_rd_?","textures/ui_footer_rd_8a8de823d5ed3e12.t3x",18.f,28.f,0.562500000f,0.875000000f,"?",0,33,4096},""")
    help_start = text.index('inline constexpr const char* UiHelpMode[]=')
    help_end = text.index('};', help_start)
    if '"Explore the course at your own pace."' not in text[help_start:help_end]:
        text = text[:help_end] + ',"Explore the course at your own pace."' + text[help_end:]

    # Keep each selected rule's measured pane, enabling the matching light
    # for the focus and confirmation animations.
    panes, glows = [], []
    for control in ('rule_base', 'rule_option', 'rule_chosen'):
        for action, light in [('SelectIn', 'text_light_02'), ('OK', 'text_light_01')]:
            if control == 'rule_base' and action == 'OK':
                continue
            prefix = f'{{"{control}_select","{light}",'
            pos = text.index(prefix)
            fields = text[pos:text.index('\n', pos)].split(',')
            fields[0] = f'{{"{control}_{action.lower()}"'
            fields[12] = '1.00000000f'
            panes.append(','.join(fields))
            offset = '-226.00001550f,-1.00000011f' if control == 'rule_base' else '0.00000000f,-0.00000000f'
            colors = '0xffffff00u,0xffffffffu' if action == 'SelectIn' else '0xe4ffae00u,0xaaff00ffu'
            glows.append(f'{{"{control}","{light}","","{action}",0,0,{offset},{{{colors}}}}},')
    text = _insert_rows(text, 'UiPanes', panes)
    return _insert_rows(text, 'UiGlows', glows)


def _movies(text):
    # Mirror the existing half-size, every-other-frame movie conversion.
    def resize(match):
        name, w, h, frames, rate = match.groups()
        fps = round(float(rate) / 2, 3)
        return f'{{"movies/{name}.gmv",{int(w)//2},{int(h)//2},{(int(frames)+1)//2},{fps:.8f}f}},'

    text = re.sub(r'^\{"movies/(\w+)\.gmv",(\d+),(\d+),(\d+),([0-9.]+)f\},$', resize, text, flags=re.M)
    class_top = next((line for line in text.splitlines() if line.startswith('{"movies/class_top.gmv"')), None)
    if not class_top:
        raise ValueError('Missing class movie entry')
    streams = ['#include <mkw/rd_movie_streams.inc>', '#include <mkw/rd_battle_movie_streams.inc>', class_top]
    for kind, count in [('courses', 5), ('cups', 3)]:
        streams += [f'{{"movies/rd_new_{kind}_{i:02}.gmv",256,256,240,29.97000000f}},' for i in range(count)]
    streams.append('{"movies/free_roam.gmv",256,128,240,30.f},')
    text = _insert_rows(text, 'UiMovieStreams', streams)
    text = _once(text, 'struct UiMovieRegionInfo {', """inline constexpr unsigned UiMovie200Stream=93;
inline constexpr unsigned UiFreeRoamMovieStream=sizeof(UiMovieStreams)/sizeof(UiMovieStreams[0])-1;
inline constexpr std::uint64_t uiMenuMovieTicks(unsigned stream,std::uint64_t ticks){
 return stream==UiMovie200Stream?ticks+ticks/2:ticks;
}
inline constexpr unsigned UiBattleMovieStreamBase=UiMovie200Stream-12;
struct UiMovieRegionInfo {""")
    text = _once(text, 'UiMovieRegions[]={', """UiMovieRegions[]={
{"mode_movie_4",UiFreeRoamMovieStream,0.f,0.f,1.f,1.f},
{"class_movie_6",UiMovie200Stream,0.f,0.257812500f,1.f,0.386718750f},""")
    return _insert_rows(text, 'UiMovieRegions',
                        ['#include <mkw/rd_movie_regions.inc>', '#include <mkw/rd_battle_movie_regions.inc>'])


def _intro_names(root):
    # The intro layout was frozen in the 410-entry asset order. Its names
    # predate the dynamic route labels in the playable runtime catalog.
    project = root / 'project'
    rows = json.loads((project / 'rd-shadow-lights.json').read_text(encoding='utf-8'))['entries']
    layout = json.loads((project / 'deluxe-official-catalog.json').read_text(encoding='utf-8'))
    entries = {e['key']: e for cat in layout['categories'] for e in cat['entries']}
    names, cups = [], []
    for row in rows:
        key = row['content'].removeprefix('rd_').replace('_', ':')
        name = row['name']
        if key == 'dx:149:0':
            name += ' (Rooftops)'
        elif key in {'dx:161:0', 'dx:171:0', 'dx:176:0'}:
            name = name.replace('(Dynamic)', '(Original)')
        elif key == 'dx:173:0':
            name = name.removesuffix(' (Dynamic)')
        elif key in {'dx:161:5', 'dx:163:4', 'dx:171:4'}:
            name = name.split(' (Dynamic')[0] + f' (Route{key.split(":")[-1]})'
        names.append(name)
    # One cup label for each four primary positions, before the arenas.
    for row in rows[::4]:
        if row['content'].startswith('rd_bt_'):
            break
        key = row['content'].removeprefix('rd_').replace('_', ':')
        cups.append(entries[key]['cup_name'])
    return names, cups


def _font(text, root, intro):
    from rd_stock_headers import font_metrics
    metrics = font_metrics(root / 'assets/race-ui/Font/kart_kanji_font.brfnt')
    if intro:
        chars = " '()-./" + string.digits + string.ascii_uppercase[:-1] + '_' + string.ascii_lowercase
        prefix, slot, height, texture_h = 'Intro', 0, 53, 256
    else:
        chars = ''.join(chr(i) for i in range(32, 127))
        prefix, slot, height, texture_h = 'FlowAward', 45, 51, 512
    # Use the cook_race_flow.pack_atlas shelf order, without decoding pixels.
    # RD intro glyphs have an extra texel on each edge for the outline.
    glyphs = {}
    for char in chars:
        if ord(char) not in metrics:
            raise ValueError(f'Missing glyph {char!r} in kart_kanji_font.brfnt')
        left, width, advance = metrics[ord(char)]
        glyphs[char] = (width + (2 if intro and width else 0), left, advance)
    x = y = 1
    origins = {}
    for char in sorted(chars, key=lambda c: (-max(glyphs[c][0], 1), c)):
        step = max(glyphs[char][0], 1) + 2
        if x - 1 + step > 512:
            x, y = 1, y + height + 2
        origins[char] = x, y
        x += step
    marker = f'inline constexpr FlowGlyph {prefix}Glyphs[]={{'
    start = text.index(marker)
    end = text.index('\n', text.index(f'inline constexpr FlowFont {prefix}Font', start))
    lines = [marker]
    for char in chars:
        code = "u" + ("'\\''" if char == "'" else repr(char)) if intro else f'char16_t({ord(char)})'
        numbers = ','.join(map(str, origins[char] + glyphs[char]))
        lines.append(f'{{{code},{numbers}}},')
    lines += ['};', f'inline constexpr FlowFont {prefix}Font{{{slot},512,{texture_h},{height},42,{height},{height},{prefix}Glyphs,{len(chars)}}};']
    return text[:start] + '\n'.join(lines) + text[end:]


def _intro(text, root, wii):
    text = _font(text, wii, True)
    courses, cups = _intro_names(root)
    for table, names in [('IntroCourseNames', courses), ('IntroCupNames', cups)]:
        start = text.index(table + '[]=')
        end = text.index(';\n', start)
        text = text[:start] + table + '[]={' + ','.join(map(json.dumps, names)) + '}' + text[end:]
    return _once(text, '"150cc","Mirror"};', '"150cc","Mirror","200cc"};')


def repair(name: str, text: str, root: Path, *, wii=None) -> str:
    """Transform one locally cooked UI table. The caller verifies its digest."""
    if name == 'battle_map_assets.hpp':
        text = _once(text, '#include <mkw/race_map_assets.hpp>',
                     '#include <mkw/race_map_assets.hpp>\n#include <mkw/rd_map_assets.hpp>')
        return _once(text, 'return index<RaceMapCourses.size()?&RaceMapCourses[index]:index-32<BattleMapCourses.size()?&BattleMapCourses[index-32]:nullptr;',
                     'return index<std::size(RdMapCourses)&&RdMapCourses[index].texture?&RdMapCourses[index]:nullptr;')
    if name == 'race_assets.hpp':
        return _once(text, '    {nullptr,0,0,0,0},\n    {"textures/hud_item_20.t3x"',
                     '    {"textures/hud_item_19.t3x",1,1,64,64},\n    {"textures/hud_item_20.t3x"')
    if name == 'menu_footer_text.inc':
        if text.count('"footer_caption_000"') != 1:
            raise ValueError('Missing or duplicate footer_caption_000 entry')
        return (text + _caption('footer_caption_rd_fever', 439, 'Items refill automatically. No item boxes.')
                + _caption('footer_caption_rd_roam_item', 289, 'Choose an item to receive.')
                + _caption('footer_caption_rd_item_switch', 510, 'Choose which items can appear in this VS race.'))
    if name == 'menu_record_text.inc':
        if text.count('"menu_record_class_0"') != 1:
            raise ValueError('Missing or duplicate menu_record_class_0 entry')
        return text + _caption('menu_record_class_4', 159, '200cc Trophy: ')
    if name == 'menu_assets.hpp':
        return _menu(text)
    if name == 'menu_movie_assets.hpp':
        return _movies(text)
    if name == 'race_flow_layout.hpp':
        return _font(text, wii or root, False)
    if name == 'race_intro_layout.hpp':
        return _intro(text, root, wii or root)
    raise ValueError(f'Unknown RD UI header {name}')
