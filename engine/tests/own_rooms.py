#!/usr/bin/env python3
"""Every room but ours is the author's: own_rooms.py PROGRAM PACK ORIGINAL [FLOOR …] [--seeds 1 2] [--keep FOLDER]

NovaData_OwnRooms (game/scripts/NovaData.gml) lists the rooms that we have built anew. This plays floors twice with the same dice, once with them
and once with the author's, and goes through all the others: what is awake in each, its tiles, its doors, and what the game answers there have to
be the same. Things of ours (oNova…) may stand in one of the author's rooms only, the one that has the door to ours, as the sign of the arcade does
before its house. There they have to stand, with all dice.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`. Without floors it takes those that have a room of
ours, the ones around them, and the first.
"""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

GAME = Path(__file__).resolve().parents[2] / 'game'
MOST = 40  # rooms of a floor. Beyond the last one the game only says that there is none


def own_rooms():
    """The number of the floor and of each room of ours: its name, and the room that has the door to it."""
    levels = re.search(r'enum DungeonLevel\{(.*?)\}', (GAME / 'scripts/__Dungeon.gml').read_text(encoding='utf-8'), re.S).group(1)
    names = [name.strip() for name in levels.split(',')]
    found = re.findall(r'\{level: DungeonLevel\.(\w+), room: (\d+), door: (\d+), name: "(\w+)"\}', (GAME / 'scripts/NovaData.gml').read_text(encoding='utf-8'))
    return {(names.index(level), int(room)): (name, int(door)) for level, room, door, name in found}


OURS = re.compile(r' (oNova\w+) -?\d+,-?\d+;')


def rooms_with_ours(answers):
    """Which things of ours stand in which rooms."""
    room, found = None, {}
    for answer in answers:
        entered = re.match(r'\[stage\] \d+ room (\d+)', answer)
        room = int(entered.group(1)) if entered else room
        for name in OURS.findall(answer):
            found.setdefault(room, set()).add(name)
    return found


def without_ours(ours, authors):
    """An answer from each side without our things. Where one of those covers a wall, `keep` names it, and then neither says what is there."""
    ours, authors = (OURS.sub('', answer).split('\n') for answer in (ours, authors))
    for i, line in enumerate(ours[:len(authors)]):
        if re.match(r'solid .* oNova\w+$', line):
            ours[i], authors[i] = (said[i].rsplit(' ', 1)[0] for said in (ours, authors))
    return '\n'.join(ours), '\n'.join(authors)


def play(program, pack, original, floor, seed, skipped, authors, folder):
    """What the log says of each room, and of the floor."""
    folder.mkdir(parents=True, exist_ok=True)
    # Both games read the plans once more, so that they have done the same up to here
    lines = ['1 set global NovaAuthorsRooms 1'] if authors else ['1 state']
    lines += ['1 call Dungeon_LoadTemplates', '1 call RoomTemplates_Load', '3 play 0', f'16 floor {floor}', '228 safe', '230 rooms', '231 state']
    at = 240
    for room in [room for room in range(MOST) if room not in skipped] + [room for room in range(6) if room not in skipped]:
        lines += [f'{at} room {room}', f'{at + 6} here', f'{at + 7} doors', f'{at + 7} keep', f'{at + 8} state']
        at += 12
    (folder / 'nova-stage.txt').write_text('\n'.join(lines) + '\n')
    (folder / 'options.ini').write_text('[Display]\r\nHD2D="0"\r\n')
    done = subprocess.run([program, '--additions', pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', str(seed), '--screen', '640x480', '--steps', str(at + 5),
                           original], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=1800)
    text = '\n'.join(line for line in done.stdout.splitlines() if not line.startswith('Input:'))
    (folder / 'log.txt').write_text(text)
    answers = re.split(r'\n(?=\[(?:stage|state)\] )', text)
    return done.returncode, [answer for answer in answers if re.match(r'\[(stage|state)\] (?!1 )', answer)]


def main():
    fill_memory()
    words = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    words.add_argument('program')
    words.add_argument('pack')
    words.add_argument('original')
    words.add_argument('floors', nargs='*', type=int)
    words.add_argument('--seeds', nargs='+', type=int, default=[1, 2])
    words.add_argument('--keep', help='a folder for the logs')
    given = words.parse_args()
    own = own_rooms()
    if not own:
        sys.exit('NovaData_OwnRooms lists nothing that this can read')
    with_own = {floor for floor, _ in own}
    floors = given.floors or sorted({1} | {floor + aside for floor in with_own for aside in (-1, 0, 1) if 1 <= floor + aside <= 13})
    wrong = 0
    with tempfile.TemporaryDirectory() as passing:
        base = Path(given.keep or passing)
        for floor in floors:
            skipped = {room for of, room in own if of == floor}
            doors = {door for (of, _), (_, door) in own.items() if of == floor}
            for seed in given.seeds:
                sides = [play(given.program, given.pack, given.original, floor, seed, skipped, authors, base / f'{floor}_{seed}_{"authors" if authors else "ours"}') for authors in (False, True)]
                (code, ours), (other_code, authors) = sides
                known = {name for names in rooms_with_ours(authors).values() for name in names}  # those stand there with the author's rooms, too
                added = {room: sorted(names - known) for room, names in rooms_with_ours(ours).items() if names - known}
                differ = [(one, other) for one, other in map(without_ours, ours, authors) if one != other]
                rooms = sum(' room ' in answer.split('\n')[0] and 'error' not in answer.split('\n')[0] for answer in ours)
                bad = len(differ) + abs(len(ours) - len(authors)) + bool(code) + bool(other_code) + (rooms < 5) + (set(added) != doors)
                wrong += bad
                print(f'floor {floor}, seed {seed}: {len(ours)} answers about {rooms} visits, {len(differ)} differ' + ''.join(f', with {", ".join(names)} in room {room}' for room, names in added.items()) + ''.join(f', NOTHING of ours in room {room}' for room in doors - set(added)) + (f', the games ended with {code} and {other_code}' if code or other_code else ''), flush=True)
                for one, other in differ[:3]:
                    at = next((i for i, (a, b) in enumerate(zip(one, other)) if a != b), min(len(one), len(other)))
                    print(f'  {one[:40]!r}: ours has {one[max(at - 40, 0):at + 80]!r}\n  the author\'s {other[max(at - 40, 0):at + 80]!r}')
    print(f'{wrong} wrong. Rooms of ours: ' + ', '.join(f'{name} ({floor}:{room})' for (floor, room), (name, _) in own.items()))
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
