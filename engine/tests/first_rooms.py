#!/usr/bin/env python3
"""The first walk after an update, by the clock with an empty driver cache on Mesa and NVIDIA.

first_rooms.py PROGRAM PORT PACK   A build with the staging scripts, zeldadoi.port and the matching stage pack.
The same game steps choose the adventure, take the stairs and go through an open door, however long the driver takes.
A baseline may wait in the forest. With --before print its timings without requiring the fix.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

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


def walk(args, folder):
    saves, cache = folder / 'saves', folder / 'cache'
    saves.mkdir()
    cache.mkdir()
    shutil.copyfile(args.port, folder / 'zeldadoi.port')
    (saves / 'nova-stage.txt').write_text(WALK)
    (saves / 'options.ini').write_text(SETTINGS)
    env = dict(os.environ, DO_NOT_TRACK='1', BEYOND_RELEASES='none', BEYOND_STATISTICS='none',
               MESA_SHADER_CACHE_DIR=str(cache), __GL_SHADER_DISK_CACHE='1', __GL_SHADER_DISK_CACHE_PATH=str(cache))
    command = [args.program, '--data', str(folder), '--saves', str(saves), '--additions', args.pack, '--hidden', '--mute',
               '--every-picture', '--screen', '960x540', '--seed', '6', '--time']
    run = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=300)
    log = (folder / 'log.txt').read_text(errors='replace')
    for line in log.splitlines():
        if line.startswith(('Graphics:', 'Now at ', 'Step ', 'Shaders:', 'First drawings', 'Title shaders:', 'Taking over ',
                            'The longest standstills', '  The forest:', '  Floor 1,')):
            print(line)
    if run.returncode or 'Now at Floor 1,' not in log or '[state] 3059 playing; floor 1 room 2 ' not in run.stdout:
        raise SystemExit('The walk did not finish in the second room.\n' + run.stdout[-2400:])
    if args.before:
        return
    forest = log.split('Now at The forest:')[-1].split('Now at Floor 1,')[0]
    if 'Now at The forest:' not in log or 'Shaders:' in forest:
        raise SystemExit('The forest did not start without waiting for shaders.')
    if 'The longest standstills since the title opened:' not in log:
        raise SystemExit('No times for the way into the castle.')


if __name__ == '__main__':
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('program')
    parser.add_argument('port')
    parser.add_argument('pack')
    parser.add_argument('--before', action='store_true')
    with tempfile.TemporaryDirectory() as home:
        walk(parser.parse_args(), Path(home))
