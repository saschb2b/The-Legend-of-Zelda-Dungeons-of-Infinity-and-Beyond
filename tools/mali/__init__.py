"""Estimate the work of the shaders on a two-core Mali-G31 at 640x480. Optional, Linux and Docker for setup."""
import collections
import json
import os
import re
import shlex
import subprocess
import sys
from pathlib import Path

from shared import BUILD, ROOT, Problem, build, heavy, original, slot
from . import steps

SOURCE = Path(__file__).resolve().parent
OUT = BUILD / 'mali'
LIMIT = 130  # million shader steps per picture at 30 frames a second


def setup():
    OUT.mkdir(parents=True, exist_ok=True)
    with slot('build'):
        return subprocess.run(['docker', 'run', '--rm', '--cpus=2', '--memory=3500m', '-e', f'OWNER={os.getuid()}:{os.getgid()}',
                               '-v', f'{SOURCE}:/source:ro', '-v', f'{OUT}:/work', 'debian:bookworm-slim', 'bash', '/source/setup.sh']).returncode


def make():
    """Instrument a copy of the frame test. Reuse its flags and libraries without changing the engine or the test."""
    from clang import flags
    build(['test_view_frame'])
    subprocess.run([sys.executable, '-B', SOURCE / 'draws.py', OUT / 'draws.cpp'], cwd=ROOT, check=True)
    commands = subprocess.check_output(['ninja', '-C', BUILD, '-t', 'commands', 'test_view_frame'], text=True).splitlines()
    compile = shlex.split(next(line for line in commands if 'view_frame.cpp.o -c' in line))
    link = shlex.split(next(line for line in reversed(commands) if '-o test_view_frame' in line))
    link = link[2:-2] if link[:2] == [':', '&&'] and link[-2:] == ['&&', ':'] else link
    link = ['mali/draws' if arg == 'test_view_frame' else 'mali/draws.o' if arg.endswith('/view_frame.cpp.o') else arg
            for arg in link if not arg.startswith('-Wl,--dependency-file=')]
    compile = ['c++', *flags(compile), '-O1', '-I../engine/tests', '-o', 'mali/draws.o', '-c', 'mali/draws.cpp']
    for command in (compile, link):
        if heavy(command, cwd=BUILD).returncode:
            raise Problem('The copy of the frame test did not build.')


def draw(place, quality, two):
    if not re.fullmatch(r'(?:title|flight|\d+(?::\d+)?)', place):
        raise Problem('Use a floor, floor:room, title or flight.')
    file = OUT / (place.replace(':', '-') + '.jsonl')
    saves = OUT / 'saves' / file.stem
    saves.mkdir(parents=True, exist_ok=True)
    file.unlink(missing_ok=True)
    env = dict(DRAWS=str(file), VIEW=str(quality), SDL_VIDEODRIVER='offscreen')
    coarse = ['coarse'] if quality == 1 and not two else []
    done = heavy([OUT / 'draws', original(), saves, place, 640, 480, BUILD / 'stage/beyond.pack', 'shaders', *coarse],
                 capture=True, environment=env)
    log = file.with_suffix('.txt')
    log.write_text(done.stdout)
    if not file.exists() or done.returncode not in (0, 1):
        raise Problem(f'No complete measurement for {place}. See {log}.')
    with slot():
        pictures = steps.pictures(file)
        target_passes = steps.passes(file)
    if not pictures:
        raise Problem(f'No picture for {place}. See {log}.')
    file.unlink()
    return pictures, target_passes


def report(place, pictures, before, shaders, target_passes=None):
    totals = [sum(steps.steps(draws)) for draws in pictures.values()]
    mean, most = sum(totals) / len(totals), max(totals)
    change = f', before {before["mean"]:.1f} and {before["most"]:.1f}' if before else ''
    loaded_text = ''
    loaded_mean = None
    if target_passes is not None:
        loaded_each = [steps.loaded(target_passes.get(step, [])) for step in pictures]
        loaded_mean = int(round(sum(loaded_each) / len(loaded_each))) if loaded_each else 0
        loaded_old = f' (before {before["loaded"]})' if before and 'loaded' in before else ''
        loaded_text = f', loaded: {loaded_mean} pixels{loaded_old}'
    print(f'{place}: mean {mean:.1f}, most {most:.1f}{change} million steps{loaded_text}' + (' (over 130)' if most > LIMIT else ''), flush=True)
    parts = collections.Counter()
    for draws in pictures.values():
        for name, _, pixels, corners, one, corner in draws:
            parts[name] += (pixels * one + corners * corner) / 1e6 / len(totals)
    if shaders:
        for name, amount in parts.most_common():
            old = f' (before {before["parts"].get(name, 0):.1f})' if before else ''
            print(f'  {name:28} {amount:.1f}{old}')
        if target_passes is not None:
            sample = target_passes.get(next(iter(pictures)), [])
            if sample:
                print('  passes (first counted picture):')
                for one in sample:
                    px = steps.pass_loaded(one)
                    box = one['box']
                    names = ', '.join(one['shaders'][:4]) + (' ...' if len(one['shaders']) > 4 else '')
                    print(f'    target {one["target"]:2d} {one["width"]:4d}x{one["height"]:<4d} {one["first"]:11s} box={box[0]},{box[1]}..{box[2]},{box[3]} loaded={px:7d}  [{names}]')
    result = dict(mean=mean, most=most, parts=parts)
    if loaded_mean is not None:
        result['loaded'] = loaded_mean
    return result


def main(given):
    if given.setup:
        return setup()
    if not (OUT / 'lib/ask').is_file():
        print('To count shader steps, build Mesa once with python3 tools/beyond.py mali --setup')
        return 0
    for name in (given.keep, given.against):
        if name and not re.fullmatch(r'[\w-]+', name):
            raise Problem('Use letters, numbers, underscores or hyphens for the comparison name.')
    before = {}
    if given.against:
        kept = OUT / f'kept-{given.against}.json'
        if not kept.exists():
            raise Problem(f'No measurement at {kept}. Use --keep first.')
        before = json.loads(kept.read_text())
    make()
    now = {}
    for place in given.places or ['1', '6', '10']:
        pictures, target_passes = draw(place, given.quality, given.two)
        now[place] = report(place, pictures, before.get(place), given.shaders, target_passes)
    if given.keep:
        (OUT / f'kept-{given.keep}.json').write_text(json.dumps(now))
    return 0
