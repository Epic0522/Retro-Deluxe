#!/usr/bin/env python3
"""Apply the explicit DX8.1-primary policy without changing resource identities.

The input is the preserved 501-entry catalog, not a previously reduced catalog.
Keys identify source resources; variant numbers identify positions in a family.
Keeping those separate preserves every accepted DX8.1 model, bank and map.
"""
import argparse
import copy
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def ordered(catalog):
    rows = [e for c in catalog['categories'] for e in c['entries']]
    return [e for e in rows if not e['variant']] + [e for e in rows if e['variant']]


def normalized_files(row):
    return {n.removeprefix('./'): h for n, h in row['files'].items()}


def apply(catalog, inventory):
    old = ordered(catalog)
    assert len(old) == 501, 'Use the preserved pre-removal catalog'
    old_indices = {e['key']: i for i, e in enumerate(old)}
    mapping = json.loads((inventory/'import-receipt.json').read_text())['mapping']
    members = {r['slot']: normalized_files(r) for r in json.loads((inventory/'member-fingerprints.json').read_text())}
    current = {r['base_index']: normalized_files(r) for r in json.loads((inventory/'current-fingerprints.json').read_text())}
    result = copy.deepcopy(catalog)
    races = next(c for c in result['categories'] if c['category'] == 'dx')
    replacements, identical, protected = [], [], []
    retired = set()
    for base in [e for e in races['entries'] if not e['variant']]:
        family = [e for e in races['entries'] if e['index'] == base['index']]
        for e in family:
            e['family_name'] = base['name']
        if base.get('variant_type', 1) == 1:
            protected.append(base['key'])
            continue
        assert base['variant_type'] == 2
        source_rows = [r for r in mapping if r['base'] == base['index']]
        reused = [r for r in source_rows if r['reused_current']]
        if reused:
            identical.append(base['key'])
            base['source_edition'] = 'DX8.1'
            base['dx81_identical_retained'] = True
            continue
        candidates = [e for e in family if e['variant'] and e.get('source_edition') == 'DX8.1'
                      and e.get('variant_type') != 1 and e.get('selectable', True)]
        if not candidates:
            # A DX10 addition without a matching older style is explicitly exempt.
            continue
        def score(e):
            files = members[e['source_le_slot']]
            exact = sum(weight for name, weight in [('course_model.brres', 4), ('course.kcl', 3), ('vrcorn_model.brres', 1)]
                        if files.get(name) and files[name] == current[base['index']].get(name))
            remake = e.get('source_variant_name', '').endswith('(Remake)')
            return exact, remake, -e['source_le_slot']
        primary = max(candidates, key=score)
        replacements.append(dict(base=base['index'], name=base['name'], removed=base['key'],
            primary=primary['key'], primary_source=primary['source_variant_name'],
            score=score(primary)[0], original_archive=base['archive'], original_sha256=base['archive_sha256']))
        retired.add(base['key'])
        primary['variant'] = 0
        primary['variant_type'] = 2
        primary['name'] = base['name']
    races['entries'] = [e for e in races['entries'] if e['key'] not in retired]
    for category in result['categories']:
        if category['category'] == 'bt':
            # Battle names and classification are outside this race-only delta.
            for e in category['entries']:
                e['legacy_index'] = old_indices[e['key']]
            continue
        for base_index in sorted({e['index'] for e in category['entries']}):
            family = sorted([e for e in category['entries'] if e['index'] == base_index], key=lambda e: e['variant'])
            for variant, e in enumerate(family):
                e['variant'] = variant
                e['legacy_index'] = old_indices[e['key']]
            live = [e for e in family if e.get('selectable', True)]
            if category['category'] == 'dx' and len(live) == 2 and sorted(e.get('variant_type', 1) for e in live) == [1, 2]:
                next(e for e in live if e['variant_type'] == 2)['variant_type'] = 6
            # Names come from the source, never from obsolete DX8.1-Alt wrappers.
            used = set()
            route_family = category['category'] == 'dx' and base_index in {*range(160, 170), 171, 176}
            source_routes = sorted([e for e in live if e.get('source_variant_name') and e.get('variant_type') != 1],
                                   key=lambda e: e.get('source_le_slot', 0))
            for e in family:
                source = e.get('source_variant_name', '')
                suffix = re.search(r'\(([^()]*)\)$', source)
                kind = e.get('variant_type', 1)
                label = None
                if kind == 1:
                    label = 'Original'
                elif route_family and len(source_routes) > 1 and e in source_routes:
                    number = re.search(r' (\d+)$', source)
                    if number:
                        label = 'Route' + number.group(1)
                    elif source.endswith(' DX'):
                        label = 'Route' + str(len(source_routes))
                    else:
                        label = 'Route1'
                elif suffix:
                    label = suffix.group(1)
                elif kind & 2:
                    label = 'Remake'
                elif source and not source.startswith(e.get('family_name', '')):
                    label = source
                if not label or label in used:
                    if label == 'Original':
                        # An explicitly protected second Original remains identifiable.
                        label = 'Original2'
                    else:
                        n = 1
                        while 'Alt'+str(n) in used:
                            n += 1
                        label = 'Alt'+str(n)
                used.add(label)
                e['variant_label'] = label
                family_name = e.get('family_name', e['name'])
                e['display_name'] = family_name + ' (' + label + ')'
                if not e['variant']:
                    e['name'] = family_name
        category['variants'] = sum(bool(e['variant']) for e in category['entries'])
        category['entries'].sort(key=lambda e: (bool(e['variant']), e['index'], e['variant']))
    new = ordered(result)
    assert all(e['category'] == 'dx' and e['index'] == i for i, e in enumerate(new[:204]))
    reverse = {e['key']: i for i, e in enumerate(new)}
    old_to_new = [reverse.get(e['key'], -1) for e in old]
    selection = []
    for e in old:
        index = reverse.get(e['key'])
        if index is None:
            index = next(i for i, n in enumerate(new) if n['category'] == e['category'] and n['index'] == e['index'] and not n['variant'])
        selection.append(new[index]['variant'])
    plan = dict(schema=1, before_count=len(old), after_count=len(new), replacements=replacements,
        retained_identical=identical, protected_originals=protected, old_to_new=old_to_new,
        old_selection_variants=selection, legacy_keys=[e['key'] for e in old],
        active_keys=[e['key'] for e in new], active_legacy_indices=[e['legacy_index'] for e in new],
        rules=['Keep Original defaults', 'Replace conflicting DX10 Remake defaults with DX8.1',
               'Retain identical sources and additions without older counterparts', 'Keep source keys stable',
               'One selectable style ignores category toggles', 'Original+Remake pair: Remake mask=6'])
    result['dx81_primary_policy'] = 'project/dx81-primary-policy.json'
    result['previous_record_namespace'] = catalog['record_namespace']
    result['record_namespace'] = 'rd-dx81-1'
    result['variant_status'] = 'DX8.1 primary; conflicting DX10 Remake defaults removed; source keys retained'
    return result, plan


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--baseline', type=Path, required=True)
    p.add_argument('--inventory', type=Path, default=ROOT/'build/dx81-variants')
    p.add_argument('--apply', action='store_true')
    args = p.parse_args()
    result, plan = apply(json.loads(args.baseline.read_text()), args.inventory)
    plan['baseline_sha256'] = hashlib.sha256(args.baseline.read_bytes()).hexdigest()
    work = ROOT/'build/rd-dx81-primary'
    work.mkdir(exist_ok=True, parents=True)
    (work/'replacement-plan.json').write_text(json.dumps(plan, ensure_ascii=False, indent=2)+'\n')
    if args.apply:
        (ROOT/'project/deluxe-official-catalog.json').write_text(json.dumps(result, ensure_ascii=False, indent=2)+'\n')
        (ROOT/'project/dx81-primary-policy.json').write_text(json.dumps(plan, ensure_ascii=False, indent=2)+'\n')
    print('Original defaults protected:', len(plan['protected_originals']), 'identical:', len(plan['retained_identical']),
          'DX10 removals:', len(plan['replacements']), 'remaining runtime courses:', plan['after_count'])


if __name__ == '__main__':
    main()
