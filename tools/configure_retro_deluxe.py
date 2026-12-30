#!/usr/bin/env python3
"""Generate the RD runtime catalog from the validated Pulsar content catalog."""
import json
import re
from pathlib import Path
from course_catalog import ROOT

ROUTE_LABELS = {
    'dx:149:0': 'Rooftops', 'dx:149:1': 'Beachfront', 'dx:149:2': 'Pier',
    'dx:149:3': 'Combined', 'dx:149:4': 'Intermission',
    'dx:208:0': 'Full', 'dx:208:1': 'Short loop',
}


def course_display_name(entry):
    if 'slot_content' in entry:
        return entry['name']
    route = ROUTE_LABELS.get(entry['key'])
    if route:
        return f"{entry['family_name']} ({route})"
    return entry.get('display_name', entry['name'])


def variant_labels(rows):
    """Use explicit DX names, with numbered category labels as fallback."""
    parents = {(e['category'], e['index']): e['name'] for e in rows if not e['variant']}
    labels = []
    def normalized(name):
        return re.sub(r'^(Switch|SW) ', 'SW ', name).casefold()
    for entry in rows:
        if entry['key'] in ROUTE_LABELS:
            labels.append(ROUTE_LABELS[entry['key']])
            continue
        if entry.get('variant_label'):
            labels.append(entry['variant_label'])
            continue
        kind = {1: 'Original', 2: 'Remake', 4: 'Alt', 6: 'Remake', 7: 'Alt'}[entry.get('variant_type', 1)]
        family = [e for e in rows if (e['category'], e['index'], e.get('variant_type', 1)) ==
                  (entry['category'], entry['index'], entry.get('variant_type', 1)) and e.get('selectable', True)]
        ordinal = sum(e['variant'] <= entry['variant'] for e in family)
        label = f'{kind} {ordinal}' if kind == 'Alt' or len(family) > 1 else kind
        if kind == 'Alt':
            source = (entry.get('source_variant_name') or '').strip()
            suffix = re.search(r'\(([^()]*)\)$', source)
            if suffix and suffix.group(1).casefold() not in ('original', 'remake'):
                label = suffix.group(1)
            elif source and normalized(source) != normalized(parents[entry['category'], entry['index']]) and not suffix:
                label = source
        labels.append(label)
    return labels


def race_cup_pages(rows):
    cup_pages = []
    for entry in rows:
        if entry['category'] == 'bt' or entry['variant'] or entry['cup_row']:
            continue
        cup = entry['cup_index']
        game = 'Wii U' if entry['cup_name'].startswith('Wii U ') else entry['cup_name'].split()[0]
        if game == 'SW':
            game = 'Wii U'
        if cup_pages and cup_pages[-1]['game'] == game and cup_pages[-1]['count'] < 8:
            cup_pages[-1]['count'] += 1
        else:
            cup_pages.append(dict(game=game, first=cup, count=1))
    return cup_pages


def main():
    from cook_retro_deluxe import entries
    profile = json.loads((ROOT / 'project/deluxe-official-catalog.json').read_text())
    emit(profile, entries(), ROOT / 'include/mkw')


def emit(profile, rows, output, sky_keys=None):
    race_count = sum(e['category'] != 'bt' and not e['variant'] for e in rows)
    battle_count = sum(e['category'] == 'bt' and not e['variant'] for e in rows)
    cup_pages = race_cup_pages(rows)
    constants = ['#pragma once', '#include <algorithm>', 'namespace mkw {',
        f'inline constexpr unsigned RaceCourseCount={race_count};',
        f'inline constexpr unsigned BattleCourseCount={battle_count};',
        f'inline constexpr unsigned RaceCupCount={(race_count + 3) // 4};',
        f'inline constexpr unsigned BattleCupCount={(battle_count + 3) // 4};',
        f'inline constexpr unsigned CourseCount={len(rows)};',
        'inline constexpr unsigned RaceVersionCount=CourseCount-BattleCourseCount;',
        'inline constexpr unsigned raceCupSize(unsigned cup){',
        '    const unsigned first=std::min(cup*4,RaceCourseCount);',
        '    return std::min(4u,RaceCourseCount-first);', '}',
        'struct RaceCupPage {const char* game;unsigned first,count;};',
        'inline constexpr RaceCupPage RaceCupPages[]={',
        *['{'+json.dumps(page['game'])+','+str(page['first'])+','+str(page['count'])+'},' for page in cup_pages],
        '};',
        'inline constexpr unsigned raceCupPage(unsigned cup){',
        '    for(unsigned i=0;i<sizeof(RaceCupPages)/sizeof(RaceCupPages[0]);++i)',
        '        if(cup>=RaceCupPages[i].first&&cup<RaceCupPages[i].first+RaceCupPages[i].count)return i;',
        '    return 0;', '}', '}']
    # Public releases retain the explicit cup order, including the SW2 page.
    if not profile.get('public_layout'):
        (ROOT / 'include/mkw/rd_constants.hpp').write_text('\n'.join(constants) + '\n')
    quote = lambda s: json.dumps(s, ensure_ascii=True)
    lines = ['#pragma once', '#include <Common.hh>', '#include <atomic>', '#include <array>', '#include <cstring>', '#include <mkw/rd_constants.hpp>', 'namespace mkw {',
        'struct CourseChoice {const char* name;Kinoko::Course id;const char* archive;const char* models;const char* sky;const char* cup;bool supported,cpuCompletionVerified;const char* content;unsigned musicSlot,base,variant;bool battle;const char* musicNormal;const char* musicFinal;unsigned variantType,assetIndex;};',
        'inline constexpr CourseChoice Courses[]={']
    menu_names = [e['name'] for e in rows if not e['variant'] and e['category'] != 'bt']
    base = {(e['category'], e['index']): e['runtime_index'] for e in rows if not e['variant']}
    music_roots = {'dx': Path(profile['music_root']), 'bt': ROOT/'data/retro-deluxe/6.13.4/RetroDeluxe6/strm'}
    def music(entry,final=False):
        # The 32 original Wii races keep BRSAR's normal/final streams and
        # all native multi-track transitions, even after a DX catalog import.
        if 'stock_course' in entry:
            return ''
        explicit = entry.get('music_final' if final else 'music_normal')
        if explicit is not None:
            return explicit
        music_files = {p.name.lower():p.name for p in music_roots[entry['category']].glob('*.brstm')}
        original=rows[base[entry['category'], entry['index']]]
        names=[entry['filename'],original['filename'],entry['name'],str(entry.get('source_index', entry['index']))]
        suffixes=['_final','_F'] if final else ['_n','_N']
        for suffix in suffixes:
            for name in names:
                found=music_files.get((name+suffix+'.brstm').lower())
                if found:return 'audio/rd/'+found
        return ''
    for e in rows:
        folder = ROOT / 'assets/courses' / e.get('asset_key', e['content'])
        cup = e.get('cup_name') or 'Battle' + f" Cup {e['cup_index'] + 1}"
        original = base[e['category'], e['index']]
        fields = [quote(course_display_name(e)), f"static_cast<Kinoko::Course>({e['native_slot']})",
                  quote('Race/Course/' + e['content'] + '.szs'), quote('models/' + e['content'] + '.list'),
                  quote('models/' + e['content'] + '_sky.list') if (e['content'] in sky_keys if sky_keys is not None else (folder / 'vrcorn_model.brres').is_file()) else '""',
                  quote(cup), 'true' if e.get('selectable', True) else 'false', 'false', quote(e['content']), str(e['music_slot']), str(original), str(e['variant']),
                  'true' if e['category'] == 'bt' else 'false',quote(music(e)),quote(music(e,True)),str(e.get('variant_type',1)),str(e['asset_index'])]
        lines.append('{' + ','.join(fields) + '},')
    lines += ['};', 'static_assert(CourseCount==sizeof(Courses)/sizeof(Courses[0]));',
        'inline std::atomic<unsigned> ActiveCourse{0};',
        'inline const CourseChoice& currentCourse(){return Courses[ActiveCourse.load(std::memory_order_relaxed)];}',
        'inline unsigned variantCourse(unsigned base,unsigned variant){for(unsigned i=0;i<CourseCount;++i)if(Courses[i].base==base&&Courses[i].variant==variant)return i;return base;}',
        'inline unsigned variantCount(unsigned base){unsigned n=0;for(const auto& c:Courses)if(c.base==base)++n;return n;}',
        'inline const char* cupName(unsigned cup){return Courses[cup*4].cup;}',
        '}', '']
    if 'slot_platforms' in profile:
        lines.insert(-2, 'inline constexpr unsigned SlotPlatforms[]={' +
                     ','.join(map(str, profile['slot_platforms'])) + '};')
    labels = profile.get("CourseVariantNames") or variant_labels(rows)
    if profile.get('public_layout'):
        menu_names = profile['RaceCourseNames']
        previews = profile['RaceCoursePreviewIndices']
        cups = profile['FullCupPreviews']
        if len(labels) != len(rows) or len(previews) != race_count or len(menu_names) != race_count:
            raise ValueError('Public course metadata differs from slot layout')
        lines.insert(-2, 'inline constexpr int RaceCoursePreviewIndices[]={' + ','.join(map(str, previews)) + '};')
        lines.insert(-2, f'inline constexpr std::array<unsigned,{len(cups)}> FullCupPreviews={{' + ','.join(map(str, cups)) + '};')
    lines.insert(-2, 'inline constexpr const char* RaceCourseNames[]={' + ','.join(quote(name) for name in menu_names) + '};')
    lines.insert(-2, 'inline constexpr const char* CourseVariantNames[]={' + ','.join(quote(name) for name in labels) + '};')
    preferred = [str(e['runtime_index']) for e in rows if e.get('variant_priority')]
    preferred_bases = [(e['category'], e['index']) for e in rows if e.get('variant_priority')]
    if len(preferred_bases) != len(set(preferred_bases)):
        raise ValueError('Multiple preferred variants for the same course')
    if profile.get('public_layout'):
        preferred = list(map(str, profile['PreferredCourseVariants']))
    lines.insert(-2, f'inline constexpr std::array<unsigned,{len(preferred)}> PreferredCourseVariants={{' + ','.join(preferred) + '};')
    timed = [str(e['runtime_index']) for e in rows if e.get('dynamic_route') and e.get('selectable', True)]
    if profile.get('public_layout'):
        timed = list(map(str, profile['TimedRouteCourses']))
    lines.insert(-2, 'inline constexpr std::array<unsigned,' + str(len(timed)) + '> TimedRouteCourses={' + ','.join(timed) + '};')
    lines.insert(-2, 'inline bool timedRouteArchive(const char* archive){if(!archive)return false;for(unsigned i:TimedRouteCourses)if(!std::strcmp(Courses[i].archive,archive))return true;return false;}')
    style_counts = [sum(e['category'] != 'bt' and e['index'] == i and e.get('selectable', True) for e in rows) for i in range(race_count)]
    lines.insert(-2, 'inline constexpr unsigned CourseStyleCounts[]={' + ','.join(map(str, style_counts)) + '};')
    # Strict category filtering returns an explicit sentinel when none qualify.
    helpers = """
inline unsigned selectableStyleCount(unsigned base){
    return base<RaceCourseCount?CourseStyleCounts[base]:0;
}
inline constexpr bool cityRouteFamily(unsigned base){return (base>=160&&base<=169)||base==171||base==176;}
inline unsigned cityRouteNumber(unsigned index){
    if(index>=CourseCount||!cityRouteFamily(Courses[index].base))return 0;
    const char* label=CourseVariantNames[index];if(std::strncmp(label,"Route",5))return 0;
    unsigned number=0;for(const char* p=label+5;*p;++p){if(*p<'0'||*p>'9')return 0;number=number*10+unsigned(*p-'0');}
    return number;
}
inline bool courseCategoryAllowed(unsigned index,unsigned mask){
    if(index>=CourseCount)return false;
    @TIME_TRIAL_FILTER@
    const auto& course=Courses[index];
    return course.supported&&!course.battle&&
        ((course.variantType&mask)||selectableStyleCount(course.base)==1);
}
inline unsigned eligibleVariantCount(unsigned base,unsigned mask){
    unsigned count=0;
    for(unsigned i=0;i<CourseCount;++i)
        if(Courses[i].base==base&&courseCategoryAllowed(i,mask))++count;
    return count;
}
inline unsigned preferredCourseVariant(unsigned base,unsigned mask){
    for(unsigned index:PreferredCourseVariants)
        if(Courses[index].base==base&&courseCategoryAllowed(index,mask))return index;
    return CourseCount;
}
inline unsigned eligibleVariant(unsigned base,unsigned mask,unsigned rank=0){
    const unsigned preferred=preferredCourseVariant(base,mask);
    if(preferred<CourseCount){
        if(!rank)return preferred;
        --rank;
    }
    if(cityRouteFamily(base)){
        std::array<unsigned,CourseCount> indices{};unsigned count=0;
        for(unsigned i=0;i<CourseCount;++i)if(i!=preferred&&Courses[i].base==base&&courseCategoryAllowed(i,mask))indices[count++]=i;
        std::sort(indices.begin(),indices.begin()+count,[](unsigned a,unsigned b){const auto x=cityRouteNumber(a),y=cityRouteNumber(b);return x==y?a<b:x<y;});
        return rank<count?indices[rank]:CourseCount;
    }
    for(unsigned type=1;type<=4;type<<=1)for(unsigned i=0;i<CourseCount;++i){
        const auto& course=Courses[i];
        const unsigned enabled=course.variantType&mask;
        const unsigned group=enabled&1?1:enabled&2?2:enabled&4?4:1;
        if(i!=preferred&&course.base==base&&courseCategoryAllowed(i,mask)&&group==type){
            if(!rank)return i;
            --rank;
        }
    }
    return CourseCount;
}
inline bool variantAllowed(unsigned base,unsigned variant,unsigned mask){
    const unsigned index=variantCourse(base,variant);
    return index<CourseCount&&Courses[index].base==base&&Courses[index].variant==variant&&
        courseCategoryAllowed(index,mask);
}
"""
    if profile.get('public_layout'):
        restricted = profile['TimeTrialOnlyCourses']
        lines.insert(-2, 'inline constexpr unsigned TimeTrialVariantAccess=1u<<3;')
        lines.insert(-2, f'inline constexpr std::array<unsigned,{len(restricted)}> TimeTrialOnlyCourses={{' + ','.join(map(str, restricted)) + '};')
        helpers = helpers.replace('@TIME_TRIAL_FILTER@', 'if(!(mask&TimeTrialVariantAccess)&&std::find(TimeTrialOnlyCourses.begin(),TimeTrialOnlyCourses.end(),index)!=TimeTrialOnlyCourses.end())return false;')
    else:
        helpers = helpers.replace('    @TIME_TRIAL_FILTER@\n','')
    lines.insert(-2, helpers)
    (output / 'course_catalog.hpp').write_text('\n'.join(lines))
    native_courses = [-1]*32
    for e in rows:
        if 'stock_course' in e:
            slot=e['stock_course']
            assert 0<=slot<32 and native_courses[slot]==-1
            native_courses[slot]=e['runtime_index']
    assert all(i>=0 for i in native_courses), 'All original courses need an identity-preserving save route'
    (output/'rd_native_save_courses.hpp').write_text(
        '#pragma once\nnamespace mkw {\ninline constexpr unsigned NativeSaveCourses[]={'+
        ','.join(map(str,native_courses))+'};\n}\n')
    print('Catalog', len(rows))


if __name__ == '__main__':
    main()
