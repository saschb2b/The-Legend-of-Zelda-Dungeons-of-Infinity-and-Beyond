#!/usr/bin/env python3
"""Two to four people who press anything play together: wild_hands.py PROGRAM PACK ORIGINAL [--heroes 2] [--seeds 1-14] [--steps 4000] [--jobs 1] [--view [QUALITY]]

Each of them has a controller of his own and does what children do with it: runs about, strikes, lifts and throws whatever is there, opens the bag, the map and
the pause page, uses things, and switches the controller off. Every 300 steps they are put face to face, and one of them lifts his friend, throws him or helps
him up. Every seed is another floor, with every second one they can lose their hearts, and with every third one the second of them, or one of the others, goes in
the middle of it, twice, and comes in again.
No script may make an error, and in every step both have to be as they should be: in no wall, in the picture, held by nothing that isn't there
(tools/stage/scripts/NovaMinds.gml). It says how long they have ridden, flown and floated, and how long the picture was apart. A seed takes some seconds.
With --view they see the HD-2D view, and every picture may be apart, whole or somebody's own again: for a program with the sanitizers (scene.py --checks).
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import argparse
import concurrent.futures
import random
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory, last_words  # noqa: E402

B, A, X, Y, SELECT, START, OFF = 0, 1, 2, 3, 8, 9, 16
WAYS = (12, 13, 14, 15)
BEGIN = 340                 # both are there
MEET, FIRST = 300, 150      # so often they are put face to face, and for the first time so long after that
THINGS = ('oItem_Bombs 0 20', 'oItem_Bow 0', 'oItem_Arrows 0 30', 'oItem_Boomerang 0', 'oItem_Hookshot 0', 'oItem_Lamp 0', 'oItem_Rupee 0 90')


def hands(r, end, who, leads):
    """Presses of one of them, as DOWN:BUTTON:UP. leads: who of them does something with his friend, each time that they meet"""
    presses, at = [], BEGIN

    def press(button, least, most, wait=0):
        nonlocal at
        until = at + r.randint(least, most)
        presses.append((at, button, until))
        at = until + wait
    def walk():
        way = r.choice(WAYS)
        begin = at
        press(way, 12, 70)
        if r.random() < 0.3:    # aslant, or with a button meanwhile
            presses.append((begin + 4, r.choice([w for w in WAYS if w != way] + [B, A, X]), max(at - 2, begin + 8)))
    def page(button):
        press(button, 5, 5, 30)
        for _ in range(r.randint(0, 5) if button == START else 0):
            press(r.choice([*WAYS, Y]), 4, 6, r.randint(3, 12))
        press(button, 5, 5, 25)
    deeds = [(walk, 24), (lambda: press(A, 4, 8, 14), 8), (lambda: press(A, 60, 90, 4), 2), (lambda: press(B, 4, 8, 10), 7), (lambda: press(B, 50, 80, 4), 2),
             (lambda: press(X, 4, 8, 10), 5), (lambda: page(START), 2), (lambda: page(Y), 1), (lambda: page(SELECT), 1), (lambda: press(OFF, 60, 300, 40), 0.3)]
    for number, meets in enumerate(meetings(end)):
        while at < meets - 8:
            r.choices([deed for deed, _ in deeds], [often for _, often in deeds])[0]()
            at += r.randint(1, 8) if r.random() < 0.9 else r.randint(20, 60)
        presses = [(down, button, min(up, meets - 6)) for down, button, up in presses if down < meets - 8]
        at = meets + 5
        if leads[number] != who:
            at += r.choice([8, 30, 70])
            continue
        press(A, *r.choice([(4, 8), (4, 8), (66, 80)]), wait=r.randint(8, 30))  # lifts him, or helps him up
        press(r.choice(WAYS), 10, 50, 2)
        press(A, 4, 8, r.randint(4, 40))                                      # throws him
    return ','.join(f'{down}:{button}:{up}' for down, button, up in presses)


def meetings(end):
    return range(BEGIN + FIRST, end, MEET)


def play(given, seed, folder):
    r = random.Random(seed)
    floor = seed % 14
    end = BEGIN + given.steps
    commands = ['1 day 5 10', '2 play 0'] + [f'16 floor {floor}'] * (floor > 0) + [f'205 give {thing}' for thing in THINGS] + [f'220 room {r.randint(0, 9)}'] * (floor > 0)
    commands += ['206 give HeartPiece 0 6', '207 give Heart 0 6'] + ['221 safe'] * (seed % 2)
    commands += [f'2 most {given.heroes}'] * (given.heroes > 2) + ['330 auto minds'] + [f'{BEGIN} as {who} give {thing}' for who in range(1, given.heroes) for thing in THINGS[1:5]]
    commands += [f'{step} call NovaMinds_Meet' for step in meetings(end)] + [f'{end - 2} call NovaMinds_Tell']
    if seed % 3 == 0:
        goes = random.Random(seed + 1000)
        steps = [goes.randint(BEGIN + 200, end - 300) for _ in range(2)]
        commands += [f'{step} call NovaMinds_Parts {goes.randrange(1, given.heroes)}' for step in steps]
    commands.sort(key=lambda command: int(command.split()[0]))
    (folder / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
    (folder / 'options.ini').write_text(f'[Audio]\r\nMusicVol="0"\r\nSFXVol="0"\r\n[Display]\r\nHD2D="{int(given.view > 0)}"\r\nHD2DQuality="{max(given.view, 1)}"\r\n')
    # The first one has to press something before, otherwise the second one's button makes that controller his
    leads = [r.randint(0, given.heroes - 1) for _ in meetings(end)]
    first, *others = [f'{begin},' + hands(r, end, who, leads) for who, begin in enumerate(('240:12:244', '270:1:276', '290:1:296', '310:1:316')[:given.heroes])]
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict', '--seed', str(seed), '--screen', '640x480' if given.view else '320x240', '--every', '15' if given.view else '3', '--steps', str(end),
            '--input', first, *(word for pair in zip(('--second', '--third', '--fourth'), others) for word in pair), given.original]
    return floor, subprocess.run(call, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=given.limit)


def try_it(given, seed):
    """Its floor, what the program ended with, and all that it said."""
    with tempfile.TemporaryDirectory() as folder:
        try:
            floor, done = play(given, seed, Path(folder))
            return floor, done.returncode, done.stdout
        except subprocess.TimeoutExpired as late:
            return seed % 14, f'not at its end after {given.limit} s', (late.stdout or b'').decode(errors='replace')


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('program')
    parser.add_argument('pack')
    parser.add_argument('original')
    parser.add_argument('--heroes', type=int, default=2, choices=(2, 3, 4))
    parser.add_argument('--seeds', default='1-14', help='1-14 or 3,5')
    parser.add_argument('--steps', type=int, default=4000)
    parser.add_argument('--view', nargs='?', type=int, const=1, default=0, metavar='QUALITY', help='in the HD-2D view, 1 smallest to 4 best')
    parser.add_argument('--limit', type=int, default=300, help='seconds for one seed')
    parser.add_argument('--jobs', type=int, default=1, help='so many seeds at the same time')
    parser.add_argument('--keep', type=Path, metavar='FOLDER')
    given = parser.parse_args()
    seeds = list(range(int(given.seeds.split('-')[0]), int(given.seeds.split('-')[1]) + 1) if '-' in given.seeds else map(int, given.seeds.split(',')))
    wrong = 0
    pool = concurrent.futures.ThreadPoolExecutor(given.jobs)
    for seed, (floor, code, text) in zip(seeds, pool.map(lambda seed: try_it(given, seed), seeds)):
        if given.keep:
            given.keep.mkdir(parents=True, exist_ok=True)
            (given.keep / f'{seed}.txt').write_text(text)
        lines = text.splitlines()
        bad = [line for line in lines if line.startswith(('[wrong]', 'error')) or 'script error' in line]
        told = [line for line in lines if line.startswith('[minds]')]
        wrong += bool(bad or code or not told)
        print(f'seed {seed}, floor {floor}: ' + ('right' if not (bad or code or not told) else f'{len(bad)} wrong, the program ended with {code}'), *(re.sub(r'^\[minds\] ', '', line) for line in told), flush=True)
        print(*(f'  {line[:260]}' for line in bad[:6]), sep='\n', end='\n' if bad else '')
        if code:
            print(*(f'  | {line}' for line in last_words(lines, 12)), sep='\n')
    print(f'{wrong} wrong')
    return wrong > 0


if __name__ == '__main__':
    sys.exit(main())
