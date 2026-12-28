#!/usr/bin/env python3
"""A call, an empty battery or a crash takes no adventure away: stairs.py PROGRAM PACK ORIGINAL [--floors 1,4,s4] [--seeds 1,2] [--view]

Somebody goes to a floor and plays there with random buttons, and in any moment the program is killed. The next start has to offer "Continue" and to make
the same floor again (NovaStairs.gml): its rooms, doors and things and the dice after that are compared, and hearts, rupees and what he carries have to be
those with which he came. That start is killed as well, and the one after it still has to find the same. Then he dies, or quits, and is killed at
once: nothing brings him back. s4 is the room of the tent before floor 4.

Then on one floor: two players, each with a floor of their own, a tent that has been saved before, a file that is cut off, damaged, of another version or
left over from an adventure that has ended, a card that is full, a card that is slow, and a floor whose making has failed three times. And two heroes on
one couch: both have again what they came down the stairs with.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`. Six minutes for every floor in one view, longer on a PC that has much to do.
"""
import argparse
import json
import random
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

BEGINNING = b'beyond text 1\r\n'  # system/quiet_files.cpp
DISK = 5  # seconds in which even the busy one of a machine on GitHub has what the game has written
CONFIRM, SELECT, UP, DOWN = 1, 8, 12, 13
PLACES = [str(floor) for floor in range(1, 14)] + [f's{floor}' for floor in (4, 6, 8, 10, 12)]
THINGS = ['Sword 1', 'Shield 1', 'Lamp 1', 'HeartPiece 0 4', 'Heart 0 3', 'Bombs 0 7', 'Boomerang', 'Bow', 'Arrows 0 9', 'Potion 2', 'Rupee 0 123']
wrong = 0


def check(good, what):
    global wrong
    wrong += not good
    if not good:
        print(f'  WRONG {what}', flush=True)
    return good


def unpack(path):
    """How often its floor was tried, and the rest of the file. Nothing if it is not there or not whole."""
    if not path.exists():
        return None
    data = path.read_bytes()
    assert data.startswith(BEGINNING), 'the file begins with something else'
    size, checksum = struct.unpack_from('<II', data, len(BEGINNING))
    text = zlib.decompress(data[len(BEGINNING) + 8:])
    assert (len(text), zlib.crc32(text)) == (size, checksum), 'the file is not whole'
    head, _, rest = text.decode().partition('\n')
    return int(head.split()[1]), json.loads(rest)


def pack(path, tries, run):
    text = f'1 {tries}\n{json.dumps(run)}'.encode()
    path.write_bytes(BEGINNING + struct.pack('<II', len(text), zlib.crc32(text)) + zlib.compress(text))


class Player:
    """One folder with the saves of a device."""
    def __init__(self, given, folder, seed):
        self.given, self.folder, self.seed = given, Path(folder), seed
        self.dice = random.Random(seed)
        (self.folder / 'options.ini').write_text(f'[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="{int(given.view)}"\r\nHD2DQuality="1"\r\n')

    def play(self, commands, buttons=(), steps=4000, ends=None, until=None, below=(), second=()):
        """What the game has said until `ends` knows the line after which it is killed. With `until` it stands still then, until the disk has what that asks
        for: the disk may take its time, but the game may not. `below` is the program that starts it, `second` what somebody presses on another controller."""
        go = self.folder / 'go'  # the game stands still while it is not there
        go.touch()
        waits = [f'{step} hold {go.name}' for step in range(10, steps, 10)] if until else []
        orders = sorted(['1 day 5 10', '1 call NovaFloorTold_On 1', *commands, *waits], key=lambda line: int(line.split()[0]))
        (self.folder / 'nova-stage.txt').write_text('\n'.join(orders) + '\n')
        self.seed += 1  # the floor must not come from the seed
        call = [*below, self.given.program, '--additions', self.given.pack, '--saves', str(self.folder), '--hidden', '--fast', '--strict', '--seed', str(self.seed), '--screen', '320x240', '--steps', str(steps)]
        for option, presses in (('--input', buttons), ('--second', second)):
            call += [option, ','.join(f'{down}:{button}:{up}' for down, button, up in presses)] if presses else []
        game = subprocess.Popen([*call, self.given.original], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        said, killed = [], False
        for line in game.stdout:
            said.append(line.rstrip())
            if not killed and ends and ends(line):
                go.unlink()
                late = time.monotonic() + DISK
                while until and not until() and time.monotonic() < late:
                    time.sleep(0.02)
                game.kill()
                killed = True
        code = game.wait()
        errors = [line for line in said if line.startswith('error') or ' error: ' in line]
        check(not errors and (killed or code == 0), f'the program ended with {code}: {errors[:3] or said[-3:]}')
        check(killed or not ends, 'it was over before somebody killed it')
        return said

    def file(self, player=0):
        return self.folder / f'stairs-{player}'

    def goes_on(self, more=(), ends=None, choose=(), until=None):
        """Starts, presses "Continue" and gives the first page's state and the floor that is there then."""
        states = [f'{step} state' for step in range(300, 900, 7)]
        last = int(self.dice.choice(states).split()[0])
        said = self.play(['2 menu', *choose, '50 state', *(more or states)], [(60, CONFIRM, 64)], ends=ends or reaches(last), until=until)
        first = next((line for line in said if line.startswith('[state] 50 ')), '')
        return first, floors(said), said


def reaches(step):
    """Knows the first state from this step on: a step that changes rooms carries out nothing, the next one does."""
    def ends(line):
        found = re.match(r'\[state\] (\d+) ', line)
        return found and int(found[1]) >= step
    return ends


def floors(said):
    """Every floor that was made, as the stage tells it (NovaFloorTold.gml): {'4': …, 'tent 4': …}, the last one last."""
    return dict(re.match(r'\[floor\] ((?:tent )?\d+): (.*)', line).groups() for line in said if re.match(r'\[floor\] (tent )?\d', line))


def same(told, before, what):
    if told == before:
        return check(True, what)
    parts = [(a, b) for a, b in zip((before or 'nothing').split(', '), (told or 'nothing').split(', ')) if a != b]
    return check(False, f'{what}: ' + '; '.join(f'{b} instead of {a}' for a, b in parts))


def walk(dice, first, last):
    """Random steps and strokes. Nothing that opens a page: from there he could leave."""
    found, at = [], first
    while at < last:
        long = dice.randint(4, 45)
        found.append((at, dice.choice((12, 13, 14, 15)), at + long))
        found += [(down, dice.choice((0, 0, 0, 1, 2, 4, 5)), down + dice.choice((2, 4, 12))) for down in [at + dice.randint(0, long)] * dice.randint(0, 2)]
        at += long + dice.randint(0, 12)
    return sorted(found)


def goes_to(place, dice, character):
    """The commands that lead a new adventure there, over another floor, with a few things. He is there at about step 330."""
    number, before = int(place.strip('s')), []
    if number > 1:
        before = [f'16 floor {dice.randrange(1, number)}', *(f'205 give {thing}' for thing in THINGS)]
    return [f'2 play {character}', *before, f'{240 if before else 16} {"save" if place[0] == "s" else "floor"} {number}']


def cut_off(given, place, seed):
    """Answers False if he has fallen or saved before the program was killed, so that another seed has to do it."""
    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, folder, seed)
        dice, name = one.dice, place.replace('s', 'tent ')
        # In any moment, also while the floor is made. The file on the disk may be that of the floor before for a few milliseconds
        last = dice.randrange(20, 2600, 5)
        said = one.play([*goes_to(place, dice, dice.randrange(6)), *(f'{step} state' for step in range(20, 2600, 5))], walk(dice, 420, 2600), ends=reaches(last))
        came = floors(said)
        if any('he falls' in line or 'saved row' in line for line in said):
            print(f'{place}, seed {seed}: {"he falls" if "he falls" in str(said) else "he has saved"} at once, once more with another seed')
            return False
        kept = unpack(one.file())
        if not came:  # still in the forest
            check(kept is None, 'there is a file in the forest')
            return print(f'{place}, seed {seed}: killed in the forest')
        known = list(came)[-2:]
        if kept is None and len(came) == 1:
            return print(f'{place}, seed {seed}: killed before the first file was there')
        if not check(kept is not None, f'nothing was written, killed at step {last}'):
            return None
        at = ('tent ' if kept[1]['tent'] else '') + str(int(kept[1]['save']['Level']))
        check(at in known, f'the file has floor {at}, but he was on {known}')
        for again in ('once', 'twice'):
            first, now, _ = one.goes_on(until=(lambda: unpack(one.file())[0] == 0) if again == 'twice' else None)
            check('home row 0 Continue' in first, f'{again}: the menu offers {first}')
            same(now.get(at), came[at], f'floor {at}, {again}')
        tries = unpack(one.file())[0]
        check(tries == 0, f'{tries} tries are counted although he has seen it')
        # He falls, or leaves by the menu
        falls = dice.random() < 0.6
        if falls:
            _, now, said = one.goes_on(more=['340 call HealthAdd -80', *(f'{step} state' for step in range(350, 3000, 50))], ends=lambda line: 'he falls' in line,
                                      until=lambda: not one.file().exists())
        else:
            leaves = [(60, CONFIRM, 64), (400, SELECT, 406), (440, UP, 444), (460, UP, 464), (490, CONFIRM, 494), (530, DOWN, 534), (560, CONFIRM, 564)]
            said = one.play(['2 menu', '50 state', '700 state'], leaves, steps=720)
            check('menu home row 0 New' in said[-1] or any('[state] 700 Room' in line for line in said), f'he has not left: {[line for line in said if line.startswith("[state]")][-1:]}')
        check(not one.file().exists(), f'the file is still there after he {"fell" if falls else "left"}')
        first, _, _ = one.goes_on(more=['55 state'], ends=reaches(55))
        check('home row 0 New' in first, f'after the {"death" if falls else "menu"} it offers {first}')
        print(f'{place}, seed {seed}: killed at step {last} on floor {known[-1]}, went on with floor {at}, then {"died" if falls else "left"}', flush=True)


def strange_files(given):
    """On one floor, with the same beginning for each of them."""
    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, Path(folder), 31)
        said = one.play([*goes_to('5', one.dice, 2), *(f'{step} state' for step in range(400, 1500, 5))], walk(one.dice, 420, 1500), ends=reaches(900))
        came, file = floors(said)['5'], one.file()
        good, (tries, run) = file.read_bytes(), unpack(file)
        carries = came.split(', dice')[1].split(', ', 1)[1]

        def tries_with(what, change, offers, floor):
            """floor: 'same', or 'other' for one with other rooms, on which he has what he had, 'any' for either of them, or None if none begins."""
            change()
            first, now, said = one.goes_on()
            check(offers in first, f'{what}: the menu offers {first}')
            if floor == 'same':
                same(now.get('5'), came, what)
            elif floor:
                check('5' in now and (floor == 'any' or now['5'].split(', ')[0] != came.split(', ')[0]), f'{what}: it is no other floor: {now}')
                same(now.get('5', '').split(', dice')[1].split(', ', 1)[1], carries, what)
            print(f'{what}: "{first.partition("row 0 ")[2]}", {floor or "nothing"}', flush=True)
            return said

        continues, new = 'home row 0 Continue', 'home row 0 New'
        tries_with('nothing has happened to it', lambda: None, continues, 'same')
        tries_with('its making has failed twice', lambda: pack(file, 2, run), continues, 'same')
        tries_with('its making has failed three times', lambda: pack(file, 3, run), continues, 'other')
        check(unpack(file)[0] == 0 and unpack(file)[1]['save'] | {'TimePlayed': 0} == run['save'] | {'TimePlayed': 0}, 'the new floor has the save of the old one')
        tries_with('another version has written it', lambda: pack(file, 0, run | {'version': '3.0.0-beta.99'}), continues, 'other')
        tries_with('one of its lists is no list', lambda: pack(file, 0, run | {'plans': 7}), continues, 'other')
        tries_with('its dice are none', lambda: pack(file, 0, run | {'dice': ['a', 'b']}), continues, 'other')
        tries_with('nobody knows where he stood', lambda: pack(file, 0, run | {'place': [3]}), continues, 'other')
        tries_with('the order of its things is none', lambda: pack(file, 0, run | {'bodies': [0, 5, 'a']}), continues, 'any')
        tries_with('it is cut off', lambda: file.write_bytes(good[:len(good) // 2]), new, None)
        tries_with('it is empty', lambda: file.write_bytes(b''), new, None)
        tries_with('it is something else', lambda: file.write_bytes(bytes(range(256)) * 9), new, None)
        # The records know of one death more, so that adventure has ended, and only the file is still there
        tries_with('it is left over', lambda: pack(file, 0, run | {'counts': [count - (place == 2) for place, count in enumerate(run['counts'])]}), new, None)
        check(not file.exists(), 'what is left over stays there')
        # The card is full: the new file cannot be written, so the last one stays, and nobody is told
        file.write_bytes(good)
        (file.parent / 'stairs-0.new').mkdir()
        said = one.goes_on(more=['330 floor 6', *(f'{step} state' for step in range(600, 700, 7))], ends=reaches(621))[2]
        check('stairs-0 stays as it was' in '\n'.join(said) and '; floor 6 ' in said[-1], f'a full card: {said[-2:]}')
        (file.parent / 'stairs-0.new').rmdir()
        check(unpack(file)[1] == run, 'a full card has changed the file')
        tries_with('the card was full on the next floor', lambda: None, continues, 'same')


def slow_card(given):
    """Forcing a file to the disk takes a fifth of a second here, as on a memory card. Only the thread for these files may wait for that, never a step."""
    if not shutil.which('strace'):
        return print('a slow card: nobody looks, because there is no strace')
    with tempfile.TemporaryDirectory() as folder, tempfile.TemporaryDirectory() as beside:
        one, trace = Player(given, Path(folder), 83), Path(beside) / 'trace.txt'
        slow = ['strace', '-f', '-qq', '-y', '-o', str(trace), '-e', 'trace=execve,fsync,fdatasync,rename,renameat,renameat2,unlink,unlinkat', '-e', 'inject=fsync,fdatasync:delay_enter=200000']
        said = one.play(['2 play 0', '16 floor 2', '300 floor 4', '700 floor 8', '1100 state'], steps=1110, below=slow)
        calls = [line.split(None, 1) for line in trace.read_text(errors='replace').splitlines()]
        main, about = calls[0][0], [(thread, call) for thread, call in calls if 'stairs-0' in call]
        waits = [call for thread, call in about if thread == main]
        check(len(about) >= 6 and not waits, f'a step has waited for the card: {len(about)} calls, {waits[:3]}')
        kept = unpack(one.file())
        check(kept and kept[1]['save']['Level'] == 8, 'the last floor was not on the disk when the program ended')
        print(f'a slow card: {len(about)} calls for {len(floors(said))} floors, none of them in a step', flush=True)


def two_players(given):
    """Two of them play on one device, the second one has saved at a tent before."""
    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, Path(folder), 57)
        first = floors(one.play([*goes_to('3', one.dice, 1), *(f'{step} state' for step in range(400, 900, 5))], walk(one.dice, 420, 900), ends=reaches(700)))['3']
        # The second one: saves in the tent before floor 6, goes on to floor 7, and the battery is empty
        begins = ['2 play 4 1', '16 floor 2', '20 set global Users.1.Name Bo', *(f'205 give {thing}' for thing in THINGS), '240 save 6', '600 spawn oSave', '700 state', '720 floor 7',
                  *(f'{step} state' for step in range(1000, 1300, 7))]
        said = one.play(begins, [(705, CONFIRM, 709)], ends=reaches(1105))
        check('saved row 0' in '\n'.join(line for line in said if line.startswith('[state] 700 ')), 'the second player has not saved')
        second = floors(said)
        check(one.file(0).exists() and one.file(1).exists(), 'both have a file')
        page, now, _ = one.goes_on()
        check('Continue as Bo' in page, f'who played last goes on: {page}')
        same(now.get('7'), second['7'], 'the second player')
        page, now, _ = one.goes_on(choose=['30 set global UserIndex 0', '31 call NovaMenu_RememberPlayer'])
        check('Continue as' in page and 'Bo' not in page, f'the first player: {page}')
        same(now.get('3'), first, 'the first player')
        # The second one leaves by the menu. The floor is given up, the tent is still there
        leaves = [(60, CONFIRM, 64), (400, SELECT, 406), (440, UP, 444), (460, UP, 464), (490, CONFIRM, 494), (530, DOWN, 534), (560, CONFIRM, 564)]
        one.play(['2 menu', '30 set global UserIndex 1', '31 call NovaMenu_RememberPlayer', '50 state'], leaves, steps=720)
        check(one.file(0).exists() and not one.file(1).exists(), 'only the second one has given up a floor')
        page, now, _ = one.goes_on(more=[f'{step} state' for step in range(300, 700, 7)], ends=reaches(503))
        check('Continue as Bo' in page, f'the tent is offered: {page}')
        same((now.get('tent 5') or '').split(', dice')[-1].split(', ', 1)[-1].split(' carries')[0], second['tent 5'].split(', dice')[1].split(', ', 1)[1].split(' carries')[0], 'the tent')
        print('two players: each has a floor, and the tent stays', flush=True)


def two_heroes(given):
    """Two of them on one couch (PARTY.md). The adventure is the first one's, and what the second one has lies beside it."""
    with tempfile.TemporaryDirectory() as folder:
        one = Player(given, Path(folder), 91)
        begins = ['2 play 4 1', '16 floor 2', *(f'205 give {thing}' for thing in THINGS), '400 as 1 give Bombs 0 5', '402 as 1 give Rupee 0 46', '404 as 1 call HealthAdd -8', '440 floor 5',
                  *(f'{step} state' for step in range(500, 1100, 5))]
        said = one.play(begins, [(240, UP, 244)], second=[(300, CONFIRM, 304)], ends=reaches(1000))
        came, friends = floors(said)['5'], [line for line in said if line.startswith('[friend] ')]
        if not check(friends and 'rupees 46 bombs 5' in friends[-1], f'the second one has not come: {friends}'):
            return
        for again in ('once', 'twice'):
            first, now, said = one.goes_on(more=[f'{step} state' for step in range(300, 800, 5)] + ['690 call NovaFloorTold_Friend'], ends=reaches(700))
            check('home row 0 Continue' in first, f'two heroes, {again}: the menu offers {first}')
            same(now.get('5'), came, f'two heroes, {again}')
            check(friends[-1] in said, f'two heroes, {again}: the second one had {friends[-1]}, and has {[line for line in said if line.startswith("[friend] ")]}')
        print('two heroes: both have again what they came with', flush=True)


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program')
    parser.add_argument('pack')
    parser.add_argument('original')
    parser.add_argument('--floors', default=','.join(PLACES), help='all if left out, "" for none')
    parser.add_argument('--seeds', default='1')
    parser.add_argument('--view', action='store_true', help='in the HD-2D view')
    given = parser.parse_args()
    began = time.monotonic()
    for place in filter(None, given.floors.split(',')):
        for seed in map(int, given.seeds.split(',')):
            for again in range(4):
                if cut_off(given, place, 1000 * again + 100 * seed + PLACES.index(place)) is not False:
                    break
    strange_files(given)
    slow_card(given)
    two_players(given)
    two_heroes(given)
    print(f'{wrong} wrong, {time.monotonic() - began:.0f} s')
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
