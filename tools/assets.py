"""Where the game gets its pictures and sounds, and who made them. No original game or build needed.

Without filters, count each asset once. A filter or --csv lists each file it still uses after additions.
An unknown origin means we have no evidence for the artwork or sound yet. See engine/docs/ADDITIONS.md.
"""
import csv
import hashlib
import json
import sys
from collections import Counter, defaultdict
from itertools import groupby
from typing import NamedTuple

from shared import ROOT, Problem
import additions

ORIGINS = ('beyond', 'licensed', 'zelda-derived', 'nintendo', 'unknown')


class Source(NamedTuple):
    kind: str
    name: str
    parts: str
    source: str
    file: str
    origin: str
    evidence: str
    original: str


class Original(NamedTuple):
    sprite: str
    frame: int


def base_media(folder):
    """One file per frame or tile. A mask still needs the original even if every picture changes."""
    media, groups = {}, []
    for kind in ('sprite', 'tileset', 'font', 'sound'):
        for line in (folder / 'base' / f'{kind}s.txt').read_text(encoding='utf-8').splitlines():
            words = line.partition('#')[0].split()
            if not words:
                continue
            field, *values = words
            if field == kind:
                name = values[0]
                parts = media[kind, name] = []
            elif field == 'frames':
                parts.extend(['game.droid'] * len(values))
            elif field == 'masks':
                media['mask', name] = ['game.droid'] * int(values[0])
            elif field == 'size' and kind == 'tileset':
                parts.extend(['game.droid'] * int(values[-1]))
            elif field == 'picture' and kind == 'font':
                parts.append('game.droid')
            elif field == 'group':
                if not line[0].isspace():
                    groups.append(values[0])
                else:
                    index = groups.index(values[0])
                    parts.append(f'audiogroup{index}.dat' if index else 'game.droid')
    return media


def apply(media, entries):
    """Follow data/additions.cpp. A speed, volume or mixer group changes no media."""
    for kind, name, _, settings in entries:
        if kind == 'file':
            if name.endswith(('.png', '.glb', '.ogg', '.wav')):
                media['file', name] = ['game/' + name]
        elif kind in ('sprite', 'sound', 'tileset'):
            parts = media.setdefault((kind, name), [])
            if kind == 'sprite' and any(words[0] == 'original' for _, words in settings):
                parts.clear()
            for _, words in settings:
                field, path = words[0], 'game/' + words[-1]
                if field == 'original':
                    parts.extend(Original(words[1], int(n)) for n in words[2:])
                elif field == 'pictures':
                    parts[:] = [path] * int(words[1])
                elif field == 'picture':
                    index = int(words[1])
                    if index == len(parts):
                        parts.append(path)
                    else:
                        parts[index] = path
                elif field == 'tiles':
                    for number in words[1:-1]:
                        parts[int(number)] = path
                elif field == 'file':
                    parts[:] = [path]
                elif field in ('size', 'box') and kind == 'sprite':
                    media.pop(('mask', name), None)


def evidence(path, root):
    """Review exact sources. A replacement must never inherit the old file's attribution by sprite name."""
    known = {}
    for number, line in enumerate(path.read_text(encoding='utf-8').splitlines(), 1):
        words = line.partition('#')[0].split()
        if not words:
            continue
        if len(words) < 3 or words[0] not in ORIGINS or not (root / words[1]).is_file():
            raise Problem(f'{path}:{number}: expected origin, evidence file and one or more sources')
        origin, proof, *files = words
        for file in files:
            if file in known:
                raise Problem(f'{path}:{number}: two origins for {file}')
            known[file] = origin, proof
    return known


def ranges(numbers):
    """Consecutive, zero-based frame or tile numbers, including both ends."""
    for _, run in groupby(enumerate(numbers), key=lambda pair: pair[1] - pair[0]):
        places = [i for _, i in run]
        yield str(places[0]) if len(places) == 1 else f'{places[0]}-{places[-1]}'


def inventory(root=ROOT):
    folder = root / 'game'
    media = base_media(folder)
    keys = {f'base/{kind}/{name}' for kind, name in media}
    apply(media, additions.read(folder / 'additions.txt'))
    for page in sorted((folder / 'pictures').glob('letters_*.png')):
        media['letters', page.stem] = [page.relative_to(root).as_posix()]

    known = evidence(root / 'tools/asset-origins.txt', root)
    keys.update(file for parts in media.values() for file in parts if isinstance(file, str) and file.startswith('game/'))
    extra = known.keys() - keys
    if extra:
        raise Problem(f'No such source in the inventory: {min(extra)}')
    for button in json.loads((folder / 'buttons/manifest.json').read_text(encoding='utf-8')):
        file = 'game/buttons/' + button['file']
        if file in keys and file not in known and hashlib.sha256((root / file).read_bytes()).hexdigest() == button['sha256']:
            known[file] = 'licensed', 'game/buttons/LICENSE.txt'

    for (kind, name), parts in sorted(media.items()):
        files = defaultdict(list)
        for i, file in enumerate(parts):
            if isinstance(file, Original):
                files['game.droid', file.sprite].append(i)
            else:
                files[file, ''].append(i)
        for (file, sprite), numbers in files.items():
            local = file.startswith('game/')
            key = file if local else f'base/{kind}/{sprite or name}'
            origin, proof = known.get(key, ('unknown', ''))
            original = sprite + '[' + ','.join(str(parts[i].frame) for i in numbers) + ']' if sprite else ''
            yield Source(kind, name, ','.join(ranges(numbers)), 'pack' if local else 'original', file, origin, proof, original)


def command(args):
    try:
        rows = [row for row in inventory() if (not args.origin or row.origin == args.origin)
                and (args.name.lower() in row.name.lower() or args.name.lower() in row.file.lower())]
    except (OSError, additions.Mistake) as error:
        raise Problem(str(error)) from error
    if args.csv:
        writer = csv.writer(sys.stdout, lineterminator='\n')
        writer.writerow(Source._fields)
        writer.writerows(rows)
    elif args.name or args.origin:
        for row in rows:
            source = row.file + (' ' + row.original if row.original else '')
            print(f'{row.kind} {row.name} [{row.parts}]  {row.source} {source}  {row.origin} {row.evidence}'.rstrip())
    else:
        sources, origins = defaultdict(set), defaultdict(set)
        for row in rows:
            sources[row.kind, row.name].add(row.source)
            origins[row.kind, row.name].add(row.origin)
        print(f'{"Asset":12} {"Original":>9} {"Pack":>7} {"Both":>7} {"Total":>7}')
        for kind in sorted({row.kind for row in rows}):
            counts = Counter(next(iter(s)) if len(s) == 1 else 'both' for (k, _), s in sources.items() if k == kind)
            print(f'{kind:12} {counts["original"]:9} {counts["pack"]:7} {counts["both"]:7} {sum(counts.values()):7}')
        counts = Counter(next(iter(s)) if len(s) == 1 else 'mixed' for s in origins.values())
        print('Creative origin: ' + ', '.join(f'{counts[o]} {o}' for o in (*ORIGINS, 'mixed')))
