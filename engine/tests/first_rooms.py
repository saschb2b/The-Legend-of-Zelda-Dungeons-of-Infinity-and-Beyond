#!/usr/bin/env python3
"""The first walk after an update, by the clock with an empty driver cache on Mesa and NVIDIA.

first_rooms.py PROGRAM PORT PACK   A build with the staging scripts, zeldadoi.port and the matching stage pack.
The same game steps choose the adventure, take the stairs and go through an open door, however long the driver takes.
With --flight use the title buttons, lift the bushes and blow a hole in the castle wall as in whole_game.py.
With --automatic, leave the choice to the game and check the order of the title measurements and the independent helper.
With --resume, make a save with the flat view, then choose Continue at the title with an empty cache.
A baseline may wait in the forest. With --before print its timings without requiring the fix.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import stairs
import whole_game

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

WALK = """1 day 5 10
1 safe
660 state
661 play 0
960 state
1860 state
1861 floor 1
2360 state
2461 leave 12
2760 state
3059 state
3060 auto end
"""
SETTINGS = """[Display]
HD2D="1"
HD2DQuality="4"
HDR="1"
HDRLight="0"
[Audio]
MusicVol="0"
SFXVol="0"
[Statistics]
Send="0"
[Preferences]
AppList="0"
"""


def flight():
    commands = ['1 day 5 10', *(f'1345 auto {word}' for word in whole_game.FIELD)]
    commands += [f'3600 auto {word}' for word in whole_game.BANG + whole_game.CASTLE + ['safe']]
    commands += ['4380 state', '4480 leave 12', '4790 state', '4800 auto end']
    return '\n'.join(commands) + '\n'


def save(command, env, saves, source):
    """The tent before 3, an interruption on 5, or a confirmed Quit on 5 with the tent still there."""
    tent = ['1 day 5 10', '1 safe', '2 play 0', '16 floor 2', *('205 give ' + thing for thing in stairs.THINGS),
            '240 save 4', '600 spawn oSave', '820 state']

    def stage(commands, buttons=''):
        (saves / 'options.ini').write_text(SETTINGS.replace('HD2D="1"', 'HD2D="0"'))
        (saves / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
        call = command + ['--steps', '900', '--fast', '--every', '6']
        if buttons:
            call += ['--input', buttons]
        run = subprocess.run(call, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=180)
        if run.returncode:
            raise SystemExit('Could not prepare the save.\n' + run.stdout[-1200:])
        return run.stdout

    if source == 'floor':
        stage(['1 day 5 10', '1 safe', '2 play 0', '16 floor 5', '295 room 3', '435 state'])
        return 5
    if source == 'tent':
        stage(tent, '705:1:709')
    else:
        stage(tent[:-1] + ['720 floor 5', '855 state'], '705:1:709')
        log = stage(['2 menu', '320 state', '790 state'], '60:1:64,400:8:406,440:12:444,460:12:464,490:1:494,530:13:534,560:1:564')
        if '320 playing; floor 5' not in log or '790 Room_Title' not in log:
            raise SystemExit('Quit did not leave floor 5 for the title.')
    return 3


def after_loading(route, buttons, delay):
    # A busy driver can give the opening light hundreds of short steps. Keep the date and safety on step one.
    def later(line):
        step, words = line.split(' ', 1)
        return line if step == '1' else f'{int(step) + delay} {words}'

    def press(record):
        start, key, end = record.split(':')
        return f'{int(start) + delay}:{key}:{int(end) + delay}'

    return ''.join(later(line) + '\n' for line in route.splitlines()), ','.join(press(record) for record in buttons.split(',') if record)


def check_choice(log, saves):
    for line in (saves / 'options.ini').read_text(errors='replace').splitlines():
        if line.startswith(('HD2DQuality=', 'HD2DMeasured=')):
            print(line)
    loading, _, title = log.partition('Now at Title: ')
    if 'independent helper' not in loading:
        if os.environ.get('BEYOND_TITLE_SHADERS') == 'independent':
            raise SystemExit('The independent shader helper did not start.')
        return
    if not title:
        raise SystemExit('The walk started before the title was ready.')
    before, drawing, after = loading.partition('Shader helper: drawing in quality ')
    if not drawing or ', measured ' not in before or ', measured ' in after or drawing in after:
        raise SystemExit('The helper must draw only once, after the last title measurement.')
    quality = title.split(',', 1)[0]
    names = ('Low', 'Medium', 'High', 'Best')
    if quality not in names or not after.startswith(f'{names.index(quality) + 1} '):
        raise SystemExit('The helper did not use the quality of the title.')


def walk(args, folder):
    saves, cache = folder / 'saves', folder / 'cache'
    saves.mkdir()
    cache.mkdir()
    shutil.copyfile(args.port, folder / 'zeldadoi.port')
    env = dict(os.environ, DO_NOT_TRACK='1', BEYOND_RELEASES='none', BEYOND_STATISTICS='none',
               MESA_SHADER_CACHE_DIR=str(cache), __GL_SHADER_DISK_CACHE='1', __GL_SHADER_DISK_CACHE_PATH=str(cache))
    command = [args.program, '--data', str(folder), '--saves', str(saves), '--additions', args.pack, '--hidden', '--mute',
               '--every-picture', '--screen', '960x540', '--seed', '6', '--time']
    route = flight() if args.flight else WALK
    buttons = whole_game.BUTTONS if args.flight else ''
    trial = os.environ.get('BEYOND_TITLE_SHADERS')
    delay = 2400 if args.automatic or trial == 'independent' or sys.platform == 'win32' or trial == '0' else 0
    if args.resume:
        setup = folder / 'setup'
        setup.mkdir()
        floor = save(command, dict(env, MESA_SHADER_CACHE_DIR=str(setup), __GL_SHADER_DISK_CACHE_PATH=str(setup)), saves, args.resume)
        route = '1 day 5 10\n1 safe\n520 state\n1490 state\n1500 auto end\n'
        buttons = '430:1:434,640:1:644'
    if delay:
        route, buttons = after_loading(route, buttons, delay)
    (saves / 'nova-stage.txt').write_text(route)
    settings = SETTINGS.replace('HD2DQuality="4"\n', '') if args.automatic else SETTINGS
    (saves / 'options.ini').write_text(settings)
    if buttons:
        command += ['--input', buttons]
    run = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=300)
    log = (folder / 'log.txt').read_text(errors='replace')
    for line in log.splitlines():
        if line.startswith(('Graphics:', 'Now at ', 'Step ', 'Shaders:', 'First drawings', 'Title shaders:', 'Shader helper', 'Taking over ',
                            'The longest standstills', 'Of those in the first room', '  Title:', '  The forest:', '  Floor ')):
            print(line)
    if args.automatic and not args.before:
        check_choice(log, saves)
    if args.resume:
        if run.returncode or f'{520 + delay} menu home row 0 Continue' not in run.stdout or f'{1490 + delay} playing; floor {floor} room 0 ' not in run.stdout:
            raise SystemExit('Did not continue the saved adventure.\n' + run.stdout[-1200:])
        before, seen, after = log.partition(f'Now at Floor {floor},')
        ready = 'First drawings on the stairs:' in before or 'First drawings before the title:' in before
        if not args.before and (not seen or not ready or 'Shaders:' in after or 'Of those in the first room:' not in after):
            raise SystemExit('The first room was not prepared in the dark.')
        return
    last = delay + (4790 if args.flight else 3059)
    if run.returncode or 'Now at Floor 1,' not in log or f'[state] {last} playing; floor 1 room 2 ' not in run.stdout:
        raise SystemExit('The walk did not finish in the second room.\n' + run.stdout[-2400:])
    if args.before:
        return
    forest = log.split('Now at The forest:')[-1].split('Now at Floor 1,')[0]
    if 'Now at The forest:' not in log or 'Shaders:' in forest:
        raise SystemExit('The forest did not start without waiting for shaders.')
    if 'The longest standstills since the title opened:' not in log or 'Of those in the first room:' not in log:
        raise SystemExit('No times for the way into the castle.')


if __name__ == '__main__':
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('program')
    parser.add_argument('port')
    parser.add_argument('pack')
    parser.add_argument('--before', action='store_true')
    parser.add_argument('--automatic', action='store_true')
    route = parser.add_mutually_exclusive_group()
    route.add_argument('--flight', action='store_true')
    route.add_argument('--resume', choices=('tent', 'floor', 'quit'))
    with tempfile.TemporaryDirectory() as home:
        walk(parser.parse_args(), Path(home))
