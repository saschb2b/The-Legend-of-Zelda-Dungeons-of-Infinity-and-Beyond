#!/usr/bin/env python3
"""The HD-2D view shows three moments for longer than the game has time for, and the game must not notice: lingers.py PROGRAM PACK ORIGINAL [--quality 1,3]

The same buttons lead Link down a stair and let him spend a night in a tent, and then he goes down every stair of the game, from the castle to the last
floor and the flight over its roof. Try the flat view, then HD-2D, with --impatient, on a device that shows one of three steps and with an OpenGL
context that gets lost in the middle. Every time the game has to say the same of itself in each step, make the same next floor and save the same. And a film
has to be as much longer as the view lingers.
PACK has to have the staging commands: `tools/scene.py --build` makes one in its folder `stage`.
"""
import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

WIDE, HIGH = 320, 240
STAIR, NIGHT = 43, 95       # sixtieths of a second (kLingers in view/stairwell.h and view/staging_places.cpp)
ROOF = 370                  # kFlight in view/staging.cpp, once on arriving from floor 12
FLOORS = [f'{"save" if saves else "floor"} {floor}' for floor in range(2, 14) for saves in ((True, False) if floor in (4, 6, 8, 10, 12) else (False,))]
EVERY = 230                 # steps for each of them
# What happens there, the buttons, how many steps, those of the film, one in the middle of the moment, and the separate waits in sixtieths.
MOMENTS = {
    'the stair': (['16 floor 1', '199 safe', '200 room exit', '201 clear', '202 place 128 96', '440 rooms'], '212:12:340,400:13:440,450:15:500,510:0:516', 540, (290, 370), 312, (STAIR,)),
    'the night': (['16 save 4', '200 place 136 60', '201 face right'], '212:15:250,260:1:264,330:1:334,440:1:444,480:13:500', 540, (320, 400), 362, (NIGHT,)),
    'every floor': (['16 floor 1', '199 safe', *(line for i, way in enumerate(FLOORS, 1) for line in (f'{EVERY * i} {way}', f'{EVERY * i + 200} rooms'))], '', EVERY * (len(FLOORS) + 1),
                    (220, EVERY * (len(FLOORS) + 1) - 1), EVERY + 60, (STAIR,) * len(FLOORS) + (ROOF,)),
}


def play(given, folder, moment, quality, every, more, film):
    """What the game says, what it saves, and how many pictures the film has."""
    commands, buttons, steps = MOMENTS[moment][:3]
    folder.mkdir(parents=True)
    lines = ['2 play 0', *commands, *(f'{step} state' for step in range(205, steps))]
    (folder / 'nova-stage.txt').write_text('\n'.join(sorted(lines, key=lambda line: int(line.split()[0]))) + '\n')
    (folder / 'options.ini').write_text(f'[Display]\r\nHD2D="{int(quality > 0)}"\r\nHD2DQuality="{max(quality, 1)}"\r\n')
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--every-picture', '--fast', '--strict', '--seed', '6',
            '--screen', f'{WIDE}x{HIGH}', '--steps', str(steps), '--every', str(every), '--input', buttons, '--film', f'{film[0]}:{film[1]}', '-', *more, given.original]
    with (folder / 'log.txt').open('w+') as log, subprocess.Popen(call, stdout=subprocess.PIPE, stderr=log) as game:
        length = sum(len(part) for part in iter(lambda: game.stdout.read(1 << 20), b''))
        code = game.wait(timeout=900)
        log.seek(0)
        told = [line for line in log if line.startswith(('[state]', '[stage]'))]
    if code:
        sys.exit(f'{moment}: the game ended with {code}, see {folder}/log.txt')
    return told, (folder / 'Users').read_bytes(), length / (WIDE * HIGH * 4)


def main():
    fill_memory()
    words = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    words.add_argument('program')
    words.add_argument('pack')
    words.add_argument('original')
    words.add_argument('--quality', default='1,3')
    words.add_argument('--keep', help='a new folder for the logs')
    given = words.parse_args()
    wrong = []
    with tempfile.TemporaryDirectory() as passing:
        base = Path(given.keep or passing)
        for moment, (_, _, _, film, middle, waits) in MOMENTS.items():
            flat = {every: play(given, base / f'{moment}, flat, {every}', moment, 0, every, [], film) for every in (1, 3)}
            for quality in map(int, given.quality.split(',')):
                for name, every, more, lingers in (('as it is', 1, [], True), ('impatient', 1, ['--impatient'], False), ('a slow device', 3, [], True),
                                                   ('a lost context', 1, ['--lose', str(middle)], True)):
                    what = f'{moment}, quality {quality}, {name}'
                    told, saved, length = play(given, base / what, moment, quality, every, more, film)
                    if told != flat[every][0]:
                        first = next((pair for pair in zip(flat[every][0], told) if pair[0] != pair[1]), ('', 'one says more'))
                        wrong.append(f'{what}: the game goes on differently\n    {first[0][:200]}\n    {first[1][:200]}')
                    if saved != flat[every][1]:
                        wrong.append(f'{what}: it saves something else')
                    more_pictures = length - flat[every][2]
                    # A slow display rounds each wait up independently, including the last flight.
                    expected = sum((wait + every - 1) // every for wait in waits) if lingers else 0
                    if more_pictures != expected:
                        wrong.append(f'{what}: the film has {more_pictures:g} extra pictures, expected {expected}')
            print(f'{moment}: {len(flat[1][0])} answers of the game, {flat[1][2]:g} pictures')
    for text in wrong:
        print('  wrong:', text)
    print(f'{len(wrong)} wrong')
    return bool(wrong)


if __name__ == '__main__':
    sys.exit(main())
