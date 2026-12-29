"""Import the author's room templates and plans once, or compare the checked-in ones with 1.1.6."""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile

import levels

DIGEST = {'data_r': '7aa240abbad5f44f235a2c15ddaf91fc2035b9c1725bf3db030b863778a8394e',
          'data_d': 'dc90eaec81f8c88ef7fa27f2e7f48fac17706773fee28291a4570ef2e04cab91'}


def small(value):
    if isinstance(value, list):
        return [small(x) for x in value]
    if isinstance(value, dict):
        return {k: small(v) for k, v in value.items()}
    return int(value) if isinstance(value, float) and value.is_integer() else value


def show(value, depth=0):
    """One line for each object or plan door."""
    if isinstance(value, dict) and (depth == 0 or 'Doors' in value or 'id' not in value and 'Position' not in value and 'GridX' not in value):
        lines = [json.dumps(k) + ': ' + show(v, depth + 1) for k, v in value.items()]
        left, right = '{}'
    elif isinstance(value, list) and value and isinstance(value[0], dict):
        lines = [show(x, depth + 1) for x in value]
        left, right = '[]'
    else:
        return json.dumps(value, ensure_ascii=False, separators=(', ', ':'))
    join = '\n' + '  ' * depth
    return left + join + '  ' + (',' + join + '  ').join(lines) + join + right


def template(r, kind):
    def item(x):
        data = {k: x[k] for k in 'id gid type x y width height name visible rotation Position Location'.split()
                if k in x and x[k] != levels.OBJECT.get(k)}
        props = {p['name']: p['value'] for p in x.get('properties', []) if x is r or p['name'] != 'Room' or p['value'] != r['id']}
        if props:
            data['properties'] = props
        return data

    def lists(part, keys):
        return {k: [item(x) for x in part[k]] for k in keys.split() if part[k]}

    data = item(r)
    if not all(r['RoomTransformationsAllowed']):
        data['RoomTransformationsAllowed'] = r['RoomTransformationsAllowed']
    if any(r.get('Split_MainSectionIDs', [])):
        data['Split_MainSectionIDs'] = r['Split_MainSectionIDs']
    data.update(lists(r, levels.LISTS[kind]))
    sections = {str(i): lists(s, levels.SECTIONS[kind]) for i, s in enumerate(r['Sections']) if any(s.values())}
    if sections:
        data['Sections'] = sections
    return data


def plan(source):
    rooms = []
    for r in source['Rooms']:
        data = {k: r[k] for k in ('GridX', 'GridY', *levels.PLAN_ROOM) if type(r[k]) is not type(levels.PLAN_ROOM.get(k)) or r[k] != levels.PLAN_ROOM.get(k)}
        if r['Doors']:
            data['Doors'] = [{k: v for k, v in d.items() if v != levels.DOOR.get(k)} for d in r['Doors']]
        rooms.append(data)
    return {'Rooms': rooms}


def write(folder, items):
    for i, data in enumerate(items):
        folder.mkdir(parents=True, exist_ok=True)
        with (folder / f'{i:03}.json').open('x', encoding='utf-8', newline='\n') as out:
            out.write(show(small(data)) + '\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('package', type=Path)
    parser.add_argument('base', type=Path)
    parser.add_argument('--write', action='store_true', help='write new files in an empty folder first')
    args = parser.parse_args()
    with zipfile.ZipFile(args.package) as package:
        for name, digest in DIGEST.items():
            raw = package.read('assets/data/' + name)
            if hashlib.sha256(raw).hexdigest() != digest:
                parser.error(f'{name} differs from version 1.1.6')
            original = json.loads(raw.rstrip(b'\0'))
            if args.write:
                if name == 'data_d':
                    for key, group in zip(levels.PLANS, original):
                        write(args.base / 'plans' / key, map(plan, group))
                else:
                    for (kind, paths), groups in zip(levels.room_groups(args.base), original):
                        for path, group in zip(paths, groups):
                            write(path, (template(r, kind) for r in group))
            actual = levels.read(args.base, name)
            for i, group in enumerate(original):
                # Python compares False equal to 0. The game keeps them distinct.
                if json.dumps(actual[i], sort_keys=True) != json.dumps(small(group), sort_keys=True):
                    parser.error(f'{name} differs in class {i}')
            print(f'{name}: all {len(raw)} source bytes read, no differences in values')


if __name__ == '__main__':
    main()
