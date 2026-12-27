#!/usr/bin/env python3
"""Nobody is lost between two rooms: between_rooms.py PROGRAM PACK ORIGINAL [FLOOR …] [--doors 16] [--apart 16] [--jobs 3]

While the camera goes on to the next room Link walks there by himself, and then the room behind him goes to sleep with everything in it. Whoever was held up
on the way would sleep there for ever. So on every floor he goes through doors, once as they are and once with something solid in each doorway. In the two
villages nothing is between the rooms but an open edge, and he goes over those at every so many pixels, also once freely and once with something solid right
behind. After each he has to stand in the next room, and in no wall, nor in the dark behind the walls. Then he comes to every door that is open on his side
and locked on the other: without a key he only walks to and fro there, also if something has held him up on the way, and with one he gets through. That takes
about two minutes. PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import argparse
import math
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory, last_words, options  # noqa: E402

VILLAGES = (0, 6)
FIRST = 300                                               # the step of the first door or edge
THROUGH, OVER = 130, 62                                   # steps for each door and each edge
AT_ONCE = 160                                             # so many edges in one game
BESIDE = 24                                               # pixels from the border of a room to where he can stand behind a door
LOCKED = 310                                              # steps for each visit to a door that is locked on the other side
VISITS = ('without a key', 'held up on the way', 'past something solid', 'with a key')
MOST_ROOMS = 64                                           # no floor has more
OPEN, SHUT = '0', '2'                                     # how the game's DoorStatus calls a door that is open, and one that is locked
KEYS = {'up': 12, 'down': 13, 'left': 14, 'right': 15}    # GameMaker's buttons
WAYS = {'Top': ('up', 'down', 'left', 'right'), 'Bottom': ('down', 'up', 'left', 'right'),  # through a door, back, and to both sides
        'Left': ('left', 'right', 'up', 'down'), 'Right': ('right', 'left', 'up', 'down')}
STATE = re.compile(r'[^;]*; floor \d+ room (\d+) of (\d+)(?:, boss in \d+)?; Link at (-?\d+),(-?\d+)')


def play(given, folder, floor, lines, keys=()):
    """What the stage has answered in each step, and how the game has ended if that was wrong"""
    folder.mkdir(parents=True)
    begin = [(2, 'play 0'), *([(16, f'floor {floor}')] if floor else []), (17, 'safe')]
    (folder / 'nova-stage.txt').write_text('\n'.join(f'{step} {line}' for step, line in [*begin, *lines]) + '\n')
    (folder / 'options.ini').write_text(options(0, 0))
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', str(floor + 1), '--screen', '320x240',
            '--steps', str(lines[-1][0] + 10), *(['--input', ','.join(keys)] if keys else []), given.original]
    done = subprocess.run(call, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=given.limit,
                          env=dict(os.environ, LIBGL_ALWAYS_SOFTWARE='1'))
    (folder / 'log.txt').write_text(done.stdout)
    answers = {}
    for line in done.stdout.splitlines():
        if told := re.match(r'\[(?:state|stage)\] (\d+) (.*)', line):
            answers.setdefault(int(told[1]), []).append(told[2])
    return answers, [f'ended with {done.returncode}: ' + ' | '.join(last_words(done.stdout.splitlines(), 4))] if done.returncode else []


def walked(own, boxes, begin, size):
    """Every second pixel of a room to which he can walk from where he begins. `own` is his box around him and `boxes` are the walls, as the stage lists them"""
    (left, top, across, down), (wide, high) = own, size
    def within(low, up, start):  # the places between these two, counted from where he begins
        return range(start + 2 * (int((low - start) // 2) + 1), math.ceil(up), 2)
    shut = {(x, y) for a, b, c, d in boxes for x in within(a - left - across + 1, a + c - left - 1, begin[0]) for y in within(b - top - down + 1, b + d - top - 1, begin[1])}
    found, todo = {begin}, [begin]
    while todo:
        x, y = todo.pop()
        for place in ((x + 2, y), (x - 2, y), (x, y + 2), (x, y - 2)):
            if place not in found and place not in shut and 0 <= place[0] <= wide and 0 <= place[1] <= high:
                found.add(place)
                todo.append(place)
    return found


def size_of(told):
    """How wide and high a room is, as `get global CurrentRoom` has told it"""
    return [int(float(re.search(rf'\b{side}\s*:\s*([\d.]+)', told)[1])) for side in ('width', 'height')]


def look(answers, wanted):
    """What is wrong with where he stands now, or nothing. `wanted` is the room in which he has to be"""
    state = next(filter(None, map(STATE.match, answers)), None)
    if not state:
        return 'he is gone: ' + ' | '.join(answers)[:120]
    if wanted is not None and int(state[1]) != wanted:
        return f'he is in room {state[1]} instead of {wanted}'
    if 'stands free' not in answers:
        return f'he is in something solid in room {state[1]}, at {state[3]},{state[4]}'
    if wanted is not None:  # behind a door. No door is nearer than this to a corner
        (wide, high), x, y = size_of(' '.join(answers)), int(state[3]), int(state[4])
        if not (BESIDE <= x <= wide - BESIDE and BESIDE <= y <= high - 16):
            return f'he is outside the walls of room {state[1]}, at {x},{y}'
    return ''


def doors(given, folder, floor, blocked):
    """How often he went through a door, each time into the room where he had been least, and what was wrong"""
    lines, went = [], 0
    for at in range(FIRST, FIRST + THROUGH * given.doors, THROUGH):
        lines += [(at, 'clear'), (at + 1, 'leave 0 blocked' if blocked else 'leave'), (at + 100, 'state'), (at + 100, 'stuck'), (at + 100, 'get global CurrentRoom')]
    answers, wrong = play(given, folder, floor, lines)
    for at in range(FIRST, FIRST + THROUGH * given.doors, THROUGH):
        door = ' '.join(answers.get(at + 1, []))
        if 'no open door' in door or 'locked' in door:  # now and then one has closed behind him
            continue
        went += 1
        to = re.search(r'to room (\d+)', door)
        fault = look(answers.get(at + 100, []), int(to[1])) if to else f'no answer but {door[:80]!r}'
        if fault:
            wrong.append(f'step {at}: {fault}')
            if 'gone' in fault:
                break
    return went, wrong if went else [*wrong, 'no door leads anywhere']


def locked_behind(given, folder, floor):
    """Every door of the floor that is open in its own room and locked in the next one: the room, its position there, on which side, and the next room"""
    lines = [(FIRST, 'state')] + [(FIRST + 2 * i + k, line) for i in range(MOST_ROOMS) for k, line in ((1, f'room {i}'), (2, 'get global CurrentRoom'))]
    answers, _ = play(given, folder, floor, lines)
    rooms = int(next(filter(None, map(STATE.match, answers.get(FIRST, []))))[2])
    doors = {}
    for i in range(rooms):
        for told in re.findall(r'\{[^{}]*\}', ' '.join(answers.get(FIRST + 2 * i + 2, []))):
            door = dict(re.findall(r'(\w+) : "?(-?\w+)', told))
            if 'ConnectedDoorPos' in door:
                doors[i, door['Position']] = door
    found = []
    for (i, position), door in doors.items():
        other = doors.get((int(door['ConnectedRoomIndex']), door['ConnectedDoorPos']))
        if other and door['Status'] == OPEN and other['Status'] == SHUT:
            found.append((i, position, door['Location'], int(door['ConnectedRoomIndex'])))
    return found


def behind_locks(given, folder, floor):
    """How often he came to a door that is locked on the other side, and what was wrong. With a key he goes on, and without one he walks to both sides and back.
    Once his walk stands still on the way, as after a blow, and once something solid stands in the doorway, also when he comes back"""
    places, lines, keys = locked_behind(given, folder / 'rooms', floor), [], []
    visits = [(place, when) for place in places for when in VISITS]
    for at, ((room, position, side, _), when) in zip(range(FIRST, FIRST + LOCKED * len(visits), LOCKED), visits):
        on, back, one, other = (KEYS[way] for way in WAYS[side])
        lines += [(at, f'room {room}'), (at + 1, 'clear')]
        if when == 'with a key':
            lines.append((at + 2, 'give oItem_Key'))
            keys.append(f'{at + 102}:{on}:{at + 184}')
        else:
            keys += [f'{at + 102}:{one}:{at + 132}', f'{at + 134}:{other}:{at + 194}', f'{at + 198}:{back}:{at + 280}']
        lines.append((at + 2, f'leave 0 {"blocked" if when == "past something solid" else "free"} {position}'))
        if when == 'held up on the way':
            lines.append((at + 8, 'set oLink AutoMoveSpeed 0'))
        lines += [(at + 100, 'clear'), (at + 101, 'state'), (at + 196, 'state'), *((at + 300, line) for line in ('state', 'stuck', 'get global CurrentRoom'))]
    if not places:
        return 0, []
    answers, wrong = play(given, folder / 'doors', floor, lines, keys)
    went = 0
    for at, ((room, _, side, behind), when) in zip(range(FIRST, FIRST + LOCKED * len(visits), LOCKED), visits):
        name = f'room {room}, {side}, {when}'
        first, then, last = (next(filter(None, map(STATE.match, answers.get(at + step, []))), None) for step in (101, 196, 300))
        if not first or not then or not last:
            wrong.append(f'{name}: {" | ".join(answers.get(at + 2, []))[:120]}')
            continue
        went += 1
        across = 4 if side in ('Left', 'Right') else 3
        aside = [abs(int(first[across]) - int(state[across])) for state in (then, last)]
        if when != 'with a key' and (first[1] != then[1] or aside[0] > 1):
            wrong.append(f'{name}: he walks from {first[3]},{first[4]} of room {first[1]} to {then[3]},{then[4]} of room {then[1]}')
        fault = look(answers.get(at + 300, []), behind if when == 'with a key' else room)
        is_held = when == 'past something solid' and int(last[1]) == room and aside[1] <= 1  # it may still be before him in the doorway
        if fault and not is_held:
            wrong.append(f'{name}: {fault}')
    return went, wrong


def starts(given, folder, floor):
    """Every place before an edge of a room to which he can walk and from which one step more takes him over it, and whether he could get round something
    that stands there. Behind the walls is free ground as well, but nobody comes there"""
    answers, _ = play(given, folder / 'count', floor, [(FIRST, 'state')])
    rooms = int(next(filter(None, map(STATE.match, answers.get(FIRST, []))))[2])
    lines = [(FIRST + 3 * i + k, line) for i in range(rooms) for k, line in ((0, f'room {i}'), (1, 'get global CurrentRoom'), (2, 'state'), (2, 'walls'))]
    answers, _ = play(given, folder / 'rooms', floor, lines)
    found = []
    for i in range(rooms):
        place = ' '.join(answers.get(FIRST + 3 * i + 1, []))
        wide, high = size_of(place)
        tries = [(way, x, y) for y in range(18, high - 8, given.apart) for way, x in (('left', 18), ('right', wide - 18))]
        tries += [(way, x, y) for x in range(10, wide - 8, given.apart) for way, y in (('up', 30), ('down', high - 30))]
        told = answers.get(FIRST + 3 * i + 2, [])
        own, boxes = next(answer for answer in told if answer.startswith('walls '))[6:].split(':')
        begin = next(filter(None, map(STATE.match, told)))
        can = walked(tuple(map(float, own.split(','))), [tuple(map(float, box.split(','))) for box in boxes.split()], (int(begin[3]), int(begin[4])), (wide, high))
        def is_there(x, y):
            return any((x + right, y + below) in can for right in (0, 1) for below in (0, 1))
        for way, x, y in tries:
            if is_there(x, y):
                beside = [(x, y + aside) if way in ('left', 'right') else (x + aside, y) for aside in (-17, 17)]
                found.append((i, (wide, high), way, x, y, any(is_there(*each) for each in beside)))
    return found


def edges(given, folder, floor, blocked, places):
    """How often he went over an edge, what was wrong, and where the way goes on behind it: beside a room with walls it does not"""
    lines, keys, went, wide_open = [], [], 0, []
    for at, (room, (wide, high), way, x, y, _) in zip(range(FIRST, FIRST + OVER * len(places), OVER), places):
        behind = {'left': (-x - 16, -14), 'right': (wide - x, -14), 'up': (-8, -y - 16), 'down': (-8, high - y)}[way]
        lines += [(at, f'room {room}'), (at + 1, f'place {x} {y}'), (at + 1, 'stuck'), *([(at + 2, 'block {} {}'.format(*behind))] if blocked else [])]
        lines += [(at + 58, 'state'), (at + 58, 'stuck'), (at + 58, 'get oLink x'), (at + 58, 'get oLink y')]
        lines += [(at, 'get global CurrentRoom')]
        keys.append(f'{at + 3}:{KEYS[way]}:{at + 48}')
    lines.sort(key=lambda line: line[0])
    answers, wrong = play(given, folder, floor, lines, keys)
    for at, place in zip(range(FIRST, FIRST + OVER * len(places), OVER), places):
        room, (wide, high), way, x, y, is_wide = place
        if 'stands free' not in answers.get(at + 1, []):
            continue
        state = next(filter(None, map(STATE.match, answers.get(at + 58, []))), None)
        if state and int(state[1]) == room:  # no room lies behind this edge, or something has stood there before
            continue
        went += bool(state)
        fault = look(answers.get(at + 58, []), None)
        if fault and (blocked or 'gone' in fault):
            wrong.append(f'from {x},{y} of room {room} {way}: {fault}')
        if 'gone' in fault:
            break
        if not fault and is_wide and is_beyond(answers, at, way, wide, high):
            wide_open.append(place)
    return went, wrong, wide_open


def is_beyond(answers, at, way, wide, high):
    """Whether he has come so far behind the edge of the room in which he was in this step that his whole box had free ground there"""
    told = dict(line.rsplit(' ', 1) for line in answers.get(at + 58, []) if line.startswith('oLink '))
    corner = {side: float(re.search(rf'\b{side}\s*:\s*(-?[\d.]+)', ' '.join(answers.get(at, [])))[1]) for side in ('x', 'y')}
    across, down = float(told['oLink x']) - corner['x'], float(told['oLink y']) - corner['y']
    return {'left': across < -24, 'right': across > wide + 24, 'up': down < -24, 'down': down > high + 24}[way]


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    for name in ('program', 'pack', 'original'):
        parser.add_argument(name)
    parser.add_argument('floors', nargs='*', type=int, default=[], help='0 to 12, or all')
    parser.add_argument('--doors', type=int, default=16, help='on each floor')
    parser.add_argument('--apart', type=int, default=16, help='pixels between two places on an edge')
    parser.add_argument('--jobs', type=int, default=3)
    parser.add_argument('--limit', type=int, default=600, help='seconds for each game')
    parser.add_argument('--keep', help='a folder that is not there yet, for what the games were told and what they said')
    given = parser.parse_args()
    floors = given.floors or list(range(13))
    fill_memory()
    with tempfile.TemporaryDirectory() as temporary, ThreadPoolExecutor(given.jobs) as pool:
        folder, games = Path(given.keep or temporary).resolve(), []
        for floor in floors:
            for blocked in (False, True):
                how = f'floor {floor}, ' + ('something solid in the way' if blocked else 'free')
                if floor:
                    games.append((f'{how}, doors', pool.submit(doors, given, folder / f'doors-{floor}-{blocked:d}', floor, blocked)))
            if floor:
                games.append((f'floor {floor}, locked on the other side', pool.submit(behind_locks, given, folder / f'locked-{floor}', floor)))
        for floor in sorted(set(floors) & set(VILLAGES)):
            places = starts(given, folder / f'edges-{floor}', floor)
            for blocked in (False, True):
                how = f'floor {floor}, ' + ('something solid in the way' if blocked else 'free')
                parts = [pool.submit(edges, given, folder / f'edges-{floor}-{blocked:d}-{first}', floor, blocked, places[first:first + AT_ONCE]) for first in range(0, len(places), AT_ONCE)]
                games += [(f'{how}, edges', part) for part in parts]
                places = [place for part in parts for place in part.result()[2]]
        bad = 0
        for name, game in games:
            went, wrong = game.result()[:2]
            bad += bool(wrong)
            print(f'{name}: {went} times, ' + ('right' if not wrong else f'{len(wrong)} wrong' + ''.join(f'\n    {line}' for line in wrong[:8])), flush=True)
    print(f'{len(games)} games, {bad} wrong')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
