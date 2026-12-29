#!/usr/bin/env python3
"""Low quality's four relief shaders match the single full Low relief shader pixel for pixel in every room:
relief_variants.py PROGRAM PACK ORIGINAL [FLOORS...] [--behind] [--size 640x480] [--seed 6]

Draws every room of the given floors (all 0..13 by default) twice in quality Low: once with the four specialized
variants and once with BEYOND_FULL_RELIEF=1 (the single full kReliefPlain program). Fails if any pixel differs.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path
from PIL import Image, ImageChops

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory, options  # noqa: E402

FIRST, EACH, SHOT = 200, 60, 52
ORDINARY = '1 day 5 10'


def start_of(floor):
    if floor == 0:
        return ['2 play 0']
    return ['2 play 0', f'16 floor {floor}']


def run_game(given, folder, commands, steps, shots, env_extra=None):
    folder.mkdir(parents=True, exist_ok=True)
    (folder / 'nova-stage.txt').write_text('\n'.join(commands) + '\n')
    (folder / 'options.ini').write_text(options(1, 0) + ('Camera="1"\r\n' if given.behind else ''))
    call = [given.program, '--additions', given.pack, '--saves', str(folder), '--hidden', '--fast', '--strict',
            '--seed', str(given.seed), '--screen', given.size, '--steps', str(steps)]
    if shots:
        call += ['--shots', ','.join(map(str, shots)), '--shots-to', str(folder)]
    call.append(given.original)
    env = dict(os.environ, **(env_extra or {}))
    if given.software:
        env.update(LIBGL_ALWAYS_SOFTWARE='1', GALLIUM_DRIVER='llvmpipe')
    done = subprocess.run(call, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', env=env, timeout=1800)
    (folder / 'log.txt').write_text(done.stdout)
    return done


def check_floor(given, root, floor):
    start = [ORDINARY, '1 safe', '1 bare', *start_of(floor)]
    probe = run_game(given, root / f'probe-{floor}', [*start, f'{FIRST - 2} state'], FIRST, ())
    found = re.search(r'room \d+ of (\d+)', probe.stdout)
    if not found:
        return 0, [f'floor {floor}: did not begin (exit {probe.returncode})']
    rooms = range(int(found[1]))
    commands = [f'{FIRST + room * EACH} room {room}' for room in rooms]
    shots = [FIRST + room * EACH + SHOT for room in rooms]
    variants_dir = root / f'variants-{floor}'
    full_dir = root / f'full-{floor}'
    a = run_game(given, variants_dir, start + commands, shots[-1] + 2, shots)
    b = run_game(given, full_dir, start + commands, shots[-1] + 2, shots, {'BEYOND_FULL_RELIEF': '1'})
    if a.returncode or b.returncode:
        return 0, [f'floor {floor}: exit codes variants={a.returncode} full={b.returncode}']
    never = {int(r) for r in re.findall(r'no free floor in room (\d+)', a.stdout)}
    wrong, checked = [], 0
    for room in rooms:
        if room in never:
            continue
        pa, pb = variants_dir / f'shot_{shots[room]}.png', full_dir / f'shot_{shots[room]}.png'
        if not pa.exists() or not pb.exists():
            wrong.append(f'{floor}:{room}: missing shot')
            continue
        checked += 1
        ia, ib = Image.open(pa).convert('RGB'), Image.open(pb).convert('RGB')
        diff = ImageChops.difference(ia, ib)
        bbox = diff.getbbox()
        if bbox:
            most = max(max(ch) for ch in diff.getextrema())
            if most > given.tolerance:
                pixels = sum(1 for p in diff.get_flattened_data() if max(p) > given.tolerance)
                wrong.append(f'{floor}:{room}: {pixels} pixels differ (max {most}/255)')
    return checked, wrong


def main():
    fill_memory()
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('program')
    parser.add_argument('pack')
    parser.add_argument('original')
    parser.add_argument('floors', nargs='*', type=int)
    parser.add_argument('--behind', action='store_true')
    parser.add_argument('--software', action='store_true')
    parser.add_argument('--tolerance', type=int, default=0)
    parser.add_argument('--size', default='640x480')
    parser.add_argument('--seed', type=int, default=6)
    parser.add_argument('--jobs', type=int, default=1)
    given = parser.parse_args()
    floors = given.floors or list(range(14))
    total_rooms, all_wrong = 0, []
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        with ThreadPoolExecutor(max_workers=max(1, given.jobs)) as pool:
            results = list(pool.map(lambda f: (f, *check_floor(given, root, f)), floors))
        for floor, checked, wrong in results:
            total_rooms += checked
            all_wrong.extend(wrong)
            status = 'right' if not wrong else f'{len(wrong)} wrong'
            print(f'floor {floor}: {checked} rooms, {status}', flush=True)
            for line in wrong[:5]:
                print('  ' + line, flush=True)
    print(f'{total_rooms} rooms checked, {len(all_wrong)} wrong')
    return 1 if all_wrong else 0


if __name__ == '__main__':
    sys.exit(main())
