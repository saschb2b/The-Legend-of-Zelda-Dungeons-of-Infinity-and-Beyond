"""Where every body of the catalogue stands, and how often (beyond.py bodies). It goes through all rooms of three adventures on an ordinary day and of one at
Christmas, and through the tent. It asks the game for the tiles and the things of each room, and looks for the drawings of the bodies there. The view is not
asked: whatever it forgets to build is counted, too.

That takes some minutes, so it is done once for all checkouts and kept in the folder that they share, until somebody asks for it again."""
import collections
import gzip
import hashlib
import json
import math
import re
import shutil
from pathlib import Path

import rooms
from shared import BUILD, build, everywhere, git, lock, note_down, played, say, shared, start_of

KEPT = shared() / 'rooms'
COUNTED = BUILD / 'bodies/counted.json'

SEEDS = (1, 2, 3)
TENT = 14             # stands for the tent between two floors, which has no number
DAYS = {'': rooms.ORDINARY, 'at Christmas': '1 day 12 25', 'on the last evening': rooms.FESTIVE}
EACH, ASKED = 24, 20  # steps in a room, and when it is asked. What hides in it has come out by then
MOST = 60             # rooms that no floor has
COLUMNS = 156         # tiles of a row of the sheet
TILE = 8
NUMBER, MIRRORED = 0x7ffff, 1 << 28  # of a tile in a map
# What goes on and on. One counts the rooms that have some of it.
ENDLESS = re.compile(r'(walls|rampart|rail|border|steps|parapet|rim|hedge|bridge|bank|palisade|track|counter|log|crystal|coal|jail)\b')
SQUARE, COCK = {'snowman': 'at Christmas', 'lanterns': 'on the last evening'}, 'village/weathercock'
RESTS = 3  # Body::kRests in engine/catalogue/bodies.h
KNOWN_BY = ('name', 'key', 'tiles', 'drawing', 'object', 'sprite', 'place')  # what of a body says where it stands
AT_SIDE = 40          # so near to the end of a room, in pixels, are the walls at its sides
SHUT, HIDDEN = (1, 2, 6, 7), 8  # what a door is with a leaf in it, and while it looks like a piece of wall: DoorStatus in game/scripts/__Doors.gml


def begin(floor, day=''):
    """The commands that begin an adventure there on such a day, with nothing in the way of a picture"""
    return [DAYS[day], '1 safe', '1 bare', *(['2 play 0', '16 save 4'] if floor == TENT else start_of(floor))]


def kept_of(seed, floor, day=''):
    return KEPT / f'{seed}-{floor}{day and "-christmas"}.gz'


def visit(job):
    """Keeps all that the game says of the rooms of a floor."""
    seed, floor, day = job
    kept, now = kept_of(*job), git('log', '-1', '--format=%h of %cs')
    steps = [rooms.FIRST + room * EACH for room in range(MOST)]
    commands = [f'{step + late} {what}' for room, step in enumerate(steps) for late, what in ((0, f'room {room}'), (ASKED, 'keep'), (ASKED, 'things'))]
    folder = BUILD / f'bodies/visits/{kept.stem}'
    text = played(folder, [*begin(floor, day), *commands], steps[-1] + EACH, quality=0, seed=seed, size='320x240').stdout
    text, ended, _ = text.partition('this floor has rooms 0 to ')  # what it says of a room that is not there
    if not ended:
        return say(f'The game did not get through all rooms of floor {floor} in adventure {seed}. They are not counted. The log is {folder / "log.txt"}')
    lines = [line for line in text.splitlines() if re.match(r'map |thing |door |light |curtain |.* (kept|things) \d+ \d+|.*no free floor', line)]
    kept.parent.mkdir(parents=True, exist_ok=True)
    note_down(kept, gzip.compress('\n'.join([now, *lines]).encode()))
    shutil.rmtree(folder)


def said(job):
    kept = kept_of(*job)
    return gzip.decompress(kept.read_bytes()).decode() if kept.exists() else ''


def read(text):
    """The rooms of a floor: tiles in a row, maps as lists of tiles, doors as (x, y, status), and things as (names, sprite, wide, tall, picture, x, y, which)."""
    found, room = {}, None
    for line in text.splitlines()[1:]:
        words = line.split()
        if ' kept ' in line:
            at = words.index('kept')
            room = found[int(words[at + 2])] = {'wide': int(words[at + 3]), 'high': int(words[at + 4]), 'maps': [], 'doors': [], 'things': []}
        elif line.startswith('map ') and room:
            room['maps'].append([int(tile) for run in words[1:] for tile, count in [run.split('*')] for _ in range(int(count))])
        elif line.startswith('door ') and room:
            x, y, *_, status = map(int, words[1:])
            room['doors'].append((x, y, status))
        elif line.startswith('thing ') and room:
            names, sprite, *numbers = words[1:]
            room['things'].append((names.split(','), sprite, *map(int, numbers[:5]), int(numbers[5]) if len(numbers) > 5 else None))
    return found


def drawings(bodies):
    """Every drawing that is made of tiles: (name, key, tiles across, all tiles, {tile: (how often it is there, column, row)}), the last with those of its tiles
    that no other name has"""
    whose, found, taken = collections.defaultdict(set), {}, set()
    every = [(body['name'] or body['key'], body['key'], across, tuple(tile & NUMBER for tile in tiles)) for body in bodies for across, *tiles in body.get('tiles', ())]
    for name, _, _, tiles in every:
        for tile in tiles:
            whose[tile].add(name)
    for name, key, across, tiles in every:
        if tiles not in found:  # its other states have the same one
            own = {tile: (tiles.count(tile), tiles.index(tile) % across, tiles.index(tile) // across) for tile in {*tiles} - taken if tile and len(whose[tile]) == 1}
            taken |= {*own}
            found[tiles] = name, key, across, tiles, own
    return [*found.values()]


def whole(across, tiles, spots):
    """Where all tiles of a drawing lie as it has them, on whichever layers: its upper left corner, in tiles"""
    places = {tile: {(x, y) for x, y, _ in spots.get(tile, ())} for tile in {*tiles} if tile}
    first = next(at for at, tile in enumerate(tiles) if tile)
    corners = sorted((x - first % across, y - first // across) for x, y in places[tiles[first]])
    return [(x, y) for x, y in corners if all(not tile or (x + at % across, y + at // across) in places[tile] for at, tile in enumerate(tiles))]


def laid(body, floors):
    """Where a room has most tiles of a drawing beside each other as the drawing does: (how many, of how many, floor, room). The library lays the drawing of a
    house or a hedge itself, so it can be wrong, and whoever reads it would build that mistake. Tiles that no room has do not count: the game draws them later."""
    across, *tiles = body['tiles'][0]
    cells = [(at % across, at // across, tile & NUMBER) for at, tile in enumerate(tiles) if tile & NUMBER]
    wanted, best, met = {tile for *_, tile in cells}, (0, None, None), set()
    for seed, floor, day in JOBS:
        if str(floor) not in floors or best[0] == len(cells):
            continue
        for number, room in read(said((seed, floor, day))).items():
            spots = collections.defaultdict(set)
            for at, tile in ((at, tile & NUMBER) for tiles in room['maps'] for at, tile in enumerate(tiles) if tile & NUMBER in wanted):
                spots[tile].add((at % room['wide'], at // room['wide']))
            corners = collections.Counter((x - column, y - row) for column, row, tile in cells for x, y in spots.get(tile, ()))
            best, met = max(best, (max(corners.values(), default=0), floor, number), key=lambda one: one[0]), met | {*spots}
    return best[0], sum(tile in met for *_, tile in cells), *best[1:]


def fits(body, thing):
    """Whether a thing is drawn as this body, as Things::form_of has it."""
    names, sprite, wide, tall, picture, _, _, which = thing
    if body.get('sprite'):
        return sprite == body['sprite']
    if body.get('object') not in names:
        return False
    if not body['key'].startswith('thing '):
        return True
    frame = int(body['key'].split()[-1])
    return [wide, tall] == body['drawing'][:2] and (frame < 0 or frame == (which if 'oPot' in names else picture))


def standing(bodies, found, floor):
    """(name, x, y) of all in a room, in pixels from its corner: the middle of the drawing."""
    drawn, things = drawings(bodies), [body for body in bodies if body.get('object') or body.get('sprite')]
    parts = [body for body in things if body.get('place') == RESTS]  # of another one, whose object they name
    frame, leaf = (next((body['name'] for body in bodies if body['key'] == f'{what} {floor - 1}'), None) for what in ('door', 'door leaf'))
    drawn = [(*one, {tile for tile in one[3] if tile}) for one in drawn]
    known = {}  # what a thing is drawn as: many of a room are of one kind

    def bodies_of(thing):
        kind = str(thing[:5] + thing[7:])
        if kind not in known:
            first = next((body for body in things if body not in parts and fits(body, thing)), None)
            known[kind] = [body['name'] or body['key'] for body in (first, *parts) if body and fits(body, thing)]
        return known[kind]

    def of(room):
        spots = collections.defaultdict(list)
        for tiles in room['maps']:
            for at, tile in enumerate(tiles):
                spots[tile & NUMBER].append((at % room['wide'], at // room['wide'], bool(tile & MIRRORED)))
        for name, key, across, tiles, own, every in drawn:
            if spots.keys().isdisjoint(own or every):
                continue
            down, endless = len(tiles) // across, ENDLESS.match(key)
            if not own:  # others have each of its tiles, too, but not beside each other
                corners = whole(2, [*tiles[:2], *tiles[across:across + 2]], spots)[:1] if endless else whole(across, tiles, spots)
                yield from ((name, x * TILE + across * TILE // 2, y * TILE + down * TILE // 2) for x, y in corners)
                continue
            # Other drawings that are in no list may have some of its tiles, too, and something may lie over others. So the middle of all their numbers counts.
            each = sorted((len(spots.get(tile, ())) / times, tile) for tile, (times, _, _) in own.items())
            much, tile = max(each) if endless else each[len(each) // 2]
            _, column, row = own[tile]
            if endless:  # any piece of it will do
                yield from ((name, x * TILE + TILE // 2, y * TILE + TILE // 2) for x, y, _ in spots.get(tile, ())[:1])
                continue
            for x, y, mirrored in spots.get(tile, ())[:math.ceil(much)]:
                yield name, (x - (across - 1 - column if mirrored else column)) * TILE + across * TILE // 2, (y - row) * TILE + down * TILE // 2
        for x, y, status in room['doors']:
            yield from ((name, x, y) for name in (status != HIDDEN and frame, status in SHUT and leaf) if name)
        for thing in room['things']:
            yield from ((name, thing[5], thing[6]) for name in bodies_of(thing))

    endless = {name for name, key, *_ in drawn if ENDLESS.match(key)}

    def once(spots):
        there = set()
        for spot in spots:
            if spot[0] not in there:
                yield spot
            there |= {spot[0]} & endless  # The corner of a rail and its end are drawings of their own.

    return {number: [*once(of(room))] for number, room in found.items()}


JOBS = [(seed, floor, '') for seed in SEEDS for floor in (*rooms.FLOORS, TENT)] + [(SEEDS[0], floor, 'at Christmas') for floor in rooms.FLOORS]


def missing():
    """What nobody has gone through yet"""
    return [job for job in JOBS if not kept_of(*job).exists()]


def places(bodies, again=False):
    """How often each name is there on every floor of every adventure: name: {floor: [count for each seed]}, and where one sees it best: name: [seed, floor, room,
    x, y, day]. What only Christmas brings has one count for each floor."""
    if again or missing():
        with lock('rooms'):  # whoever comes second finds them there
            if left := JOBS if again else missing():
                build()
                say('goes through every room of four adventures, once for all checkouts, to see what stands there')
                everywhere(visit, left)
    now = hashlib.sha256(json.dumps([[body.get(part) for part in KNOWN_BY] for body in bodies]).encode())
    for path in (Path(__file__), *(kept_of(*job) for job in JOBS)):
        now.update(path.read_bytes() if path.exists() else b'nothing')
    now = now.hexdigest()
    was, counts, best = json.loads(COUNTED.read_text()) if COUNTED.exists() else ('', {}, {})
    if was != now:
        counts, best = count(bodies)
        COUNTED.parent.mkdir(parents=True, exist_ok=True)
        note_down(COUNTED, json.dumps((now, counts, best)))
    # The snowman and the lanterns stand around the weathercock, and only the view knows of them. They are built where they are in its room.
    for body in bodies:
        if body['key'] in SQUARE and COCK in best:
            seed, floor, room, *_ = best[COCK]
            best[body['name']] = [seed, floor, room, *(round((least + most) / 2) for least, most in zip(body['least'][:2], body['most'][:2])), SQUARE[body['key']]]
            counts[body['name']] = {str(floor): [1]}
    return counts, best


def count(bodies):
    """The same for all but what only the view knows of. It takes some seconds, so it is not done again before a body or a room has changed."""
    counts, best, christmas = collections.defaultdict(dict), {}, collections.defaultdict(dict)
    for seed, floor, day in JOBS:
        found = read(said((seed, floor, day)))
        for room, spots in standing(bodies, found, floor).items():
            wide, high = (found[room][way] * TILE for way in ('wide', 'high'))
            pots = [thing[5:7] for thing in found[room]['things'] if 'oLiftable' in thing[0]]
            is_guarded = any('oEnemy' in thing[0] for thing in found[room]['things'])
            for name, x, y in spots:
                if day and name in counts:
                    continue
                each = christmas[name].setdefault(str(floor), [0]) if day else counts[name].setdefault(str(floor), [0] * len(SEEDS))
                each[0 if day else SEEDS.index(seed)] += 1
                # At the beginning it is night, a pot hides what is below it, and what hangs at the side of a room is seen from its side. Further south the light
                # is behind it, and doors and banners turn their backs. Once its enemies are gone, a room may give Link a key, and he holds it up.
                is_covered = any(abs(x - left) < TILE and abs(y - top) < TILE for left, top in pots)
                worse = floor == 0, is_covered, min(x, wide - x) < AT_SIDE, y * 3 // high, is_guarded
                if name not in best or worse < best[name][0]:
                    best[name] = worse, [seed, floor, room, x, y, day]
    return counts | christmas, {name: place for name, (_, place) in best.items()}


if __name__ == '__main__':
    told = json.loads((BUILD / 'bodies/bodies.json').read_text())['bodies']
    counts, best = places(told)
    print(json.dumps({'counts': counts, 'best': best}))
