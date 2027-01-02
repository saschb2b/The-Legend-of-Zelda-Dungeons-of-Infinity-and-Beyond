#!/usr/bin/env python3
"""One public game alone in an open dungeon, offline. From a staged build with test_net_open_lobby, run under bwrap --unshare-net.
Every trial has a relay of its own on the loopback, and all begin the same run. Without a name all of them play, side by side.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

BEGIN = ['1 day 5 10', '1 call NovaOpen_Fixture 0 1 0', '12 play 0']


def play(args, root, name, rows, steps):
    """What one game says that does `rows`, and no script of it may fail"""
    folder = root / name
    folder.mkdir()
    (folder / 'nova-stage.txt').write_text('\n'.join(sorted(BEGIN + rows, key=lambda row: int(row.split()[0]))) + '\n')
    (folder / 'options.ini').write_text('[Audio]\nMusicVol="0"\nSFXVol="0"\n[Display]\nHD2D="0"\nHD2DQuality="0"\n')
    env = dict(os.environ, SDL_AUDIODRIVER='dummy', SDL_VIDEODRIVER='offscreen', LIBGL_ALWAYS_SOFTWARE='1', LP_NUM_THREADS='1',
               HOME=str(folder), XDG_DATA_HOME=str(folder), XDG_CONFIG_HOME=str(folder))
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as relay, socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as line:
        relay.bind(('127.0.0.1', 0))
        line.bind(('127.0.0.1', 0))
        line.connect(relay.getsockname())
        service = subprocess.Popen([args.build / 'test_net_open_lobby', str(relay.fileno()), '6'], pass_fds=(relay.fileno(),),
                                   stdout=subprocess.DEVNULL, env=env)
        try:
            with (folder / 'output.txt').open('w') as output:
                subprocess.run([args.build / 'beyond', '--hidden', '--strict', '--fast', '--screen', '640x480', '--seed', '42', '--saves', folder,
                                '--additions', args.build / 'stage/beyond.pack', '--together-test', '--through', 'loop', '--steps', str(steps),
                                args.original], stdout=output, stderr=subprocess.STDOUT, env=env | {'BEYOND_OPEN_TRIAL_FD': str(line.fileno())},
                               pass_fds=(line.fileno(),), check=True, timeout=400)
        finally:
            service.terminate()
            service.wait()
    said = (folder / 'output.txt').read_text(errors='replace')
    wrong = re.findall(r'(?m)^.*(?:script error|\[stage\] \d+ error).*$', said)
    assert not wrong, (name, wrong[:3])
    return said


def floors(args, root):
    """Two players of one run go through all floors, one of them with a full bag and from the last floor to the first. Both get the same ones"""
    gear = ['20 give Sword 2', '21 give Lamp 0', '22 give Bow 0', '23 give Pendant 2', '24 give Shield 1']

    def walk(name, order, more):
        rows = ['14 call NovaFloorTold_On 2', *more, *(f'{60 + 220 * i} floor {floor}' for i, floor in enumerate(order))]
        made, things = {}, []
        for line in play(args, root, name, rows, 60 + 220 * len(order)).splitlines():
            if line.startswith('[thing] ') and ' ShopItem=1' not in line:
                # Some look at Link while the floor is made, and he comes from elsewhere. The numbers of scripts and grids say how many came before
                things.append(re.sub(r' (?:Dir|vx|vy|WaypointScript|DB_Script\w*)=\S+', '', line[8:]))
            elif found := re.match(r'\[floor\] (\d+): (\d+ rooms \w+), (\d+ things) \w+, (dice \w+)', line):
                made[int(found[1])] = [*found.groups()[1:], *sorted(things)]
                things = []
        return made

    with ThreadPoolExecutor(2) as pool:
        first, second = pool.submit(walk, 'down', range(1, 14), []), pool.submit(walk, 'up', range(13, 0, -1), gear)
        first, second = first.result(), second.result()
    assert set(first) == set(second) == set(range(14)), sorted(first)
    for floor in first:
        other = [(a, b) for a, b in zip(first[floor], second[floor]) if a != b]
        assert not other, f'floor {floor}: {other[0][0][:200]} | {other[0][1][:200]}'
    return f'{len(first)} floors, {sum(len(made) - 3 for made in first.values())} things besides the wares, the same for both'


TRIALS = {'floors': floors}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('trials', nargs='*', help=', '.join(TRIALS))
    parser.add_argument('--build', type=Path, default=Path('build'))
    parser.add_argument('--original', type=Path, default=os.environ.get('BEYOND_ORIGINAL'))
    args = parser.parse_args()
    if args.original is None or set(args.trials) - set(TRIALS):
        parser.error('Run with the project tool or supply --original. The trials are ' + ', '.join(TRIALS))
    if {name for _, name in socket.if_nameindex()} != {'lo'} or os.environ.get('DO_NOT_TRACK') != '1':
        raise SystemExit('Use the isolated network namespace and DO_NOT_TRACK=1')
    fill_memory()
    root = Path(tempfile.mkdtemp(prefix='open-alone-', dir=args.build))
    print('Evidence', root, flush=True)
    with ThreadPoolExecutor(2) as pool:
        for name, told in [(name, pool.submit(TRIALS[name], args, root)) for name in args.trials or TRIALS]:
            print(f'{name}: {told.result()}', flush=True)


if __name__ == '__main__':
    main()
