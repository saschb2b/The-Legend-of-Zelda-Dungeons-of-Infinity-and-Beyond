#!/usr/bin/env python3
"""Players who go through an open dungeon by themselves, offline. From a staged build with test_net_open_lobby, run under bwrap --unshare-net.

open_bots.py 41 42@10 --delay 100    two runs with these seeds, the second one from floor 10 on. Everything takes 100 ms from one player to the other

Every game tells when something around Link is not as the host knows it, what he finds in each room and how long he waits for an answer (NovaOpenAudit.gml).
It is wrong if a script fails, a game ends early, or two players find other things in the same room. A doubt is only for reading: over a slow line much takes long.
"""
import argparse
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
import contextlib
import os
from pathlib import Path
import re
import signal
import socket
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from open_alone import BEGIN  # noqa: E402
from open_dungeon import bind  # noqa: E402
from scene import fill_memory  # noqa: E402

SPEED = 5  # times as fast as somebody who plays. Most PCs are fast enough for it
APART = 30  # steps that one game may be ahead of another


def pace(games, outputs, until):
    """All games keep the same time. Whoever is ahead of the slowest one or of the clock is held until the others are there"""
    read, steps, held, begin = [0] * len(games), [0] * len(games), [False] * len(games), 0
    while time.monotonic() < until and (runs := [i for i, game in enumerate(games) if game.poll() is None]):
        for i in runs:
            with outputs[i].open('rb') as file:
                file.seek(read[i])
                lines = file.read()
            lines = lines[:lines.rfind(b'\n') + 1]
            read[i] += len(lines)
            if beats := re.findall(rb'(?m)^\[beat\] (\d+)', lines):
                steps[i] = int(beats[-1])
        least, now = min(steps[i] for i in runs), time.monotonic()
        if not begin and least:
            begin = now - least / 60 / SPEED
        most = min(least + APART, (now - begin) * 60 * SPEED) if begin else APART
        for i in runs:
            if held[i] != (steps[i] > most):
                held[i] = not held[i]
                games[i].send_signal(signal.SIGSTOP if held[i] else signal.SIGCONT)
        time.sleep(0.004)


def play(args, root, run):
    """What all players of a run have told"""
    seed, _, floor = run.partition('@')
    env = dict(os.environ, SDL_AUDIODRIVER='dummy', SDL_VIDEODRIVER='offscreen', LIBGL_ALWAYS_SOFTWARE='1', LP_NUM_THREADS='1',
               MESA_SHADER_CACHE_DIR=str(args.build.resolve() / 'open-shaders'))
    games, outputs = [], []
    with contextlib.ExitStack() as stack:
        relay = stack.enter_context(bind())
        service = stack.enter_context(subprocess.Popen([args.build / 'test_net_open_lobby', str(relay.fileno()), seed, str(args.delay // SPEED)],
                                                       pass_fds=(relay.fileno(),), stdout=subprocess.DEVNULL, env=env))
        stack.callback(service.terminate)
        for who in range(args.players):
            folder = root / f'{run}-{who}'
            folder.mkdir()
            begins = 300 + 240 * who  # one after the other, as people come
            rows = [*BEGIN, '2 call NovaOpen_Audit', *([f'160 floor {floor}'] if floor else []), f'{begins} auto safe', *[f'{begins} auto play 60000'] * 13]
            (folder / 'nova-stage.txt').write_text('\n'.join(sorted(rows, key=lambda row: int(row.split()[0]))) + '\n')
            (folder / 'options.ini').write_text('[Audio]\nMusicVol="0"\nSFXVol="0"\n[Display]\nHD2D="0"\nHD2DQuality="0"\n')
            line = stack.enter_context(bind())
            line.connect(relay.getsockname())
            outputs.append(folder / 'output.txt')
            output = stack.enter_context(outputs[-1].open('w'))
            games.append(stack.enter_context(subprocess.Popen(
                [args.build / 'beyond', '--hidden', '--strict', '--fast', '--screen', '640x480', '--seed', str(int(seed) * 100 + who), '--saves', folder,
                 '--additions', args.build / 'stage/beyond.pack', '--together-test', '--through', 'loop', '--steps', str(args.steps), args.original],
                stdout=output, stderr=subprocess.STDOUT, pass_fds=(line.fileno(),),
                env=env | {'BEYOND_OPEN_TRIAL_FD': str(line.fileno()), 'HOME': str(folder), 'XDG_DATA_HOME': str(folder), 'XDG_CONFIG_HOME': str(folder)})))
            stack.callback(games[-1].kill)  # also if it is held
        pace(games, outputs, time.monotonic() + 120 + args.steps / 30)
        ends = [game.poll() for game in games]
    return ends, [output.read_text(errors='replace') for output in outputs]


def other_things(said):
    """What a player has found in a room that the first one there has not. Of its enemies some may have fallen before he came"""
    wrong, rooms = [], 0
    for kind in ('room', 'foes'):
        found = defaultdict(list)
        for who, text in enumerate(said):
            for step, name, things in re.findall(rf'(?m)^\[{kind}\] (\d+) (\S+) ?(.*)$', text):
                found[name].append((int(step), who, Counter(filter(None, things.split(', ')))))
        for name, seen in found.items():
            (_, first, all_of_it), *others = sorted(seen, key=lambda one: one[0])
            rooms += bool(others)
            for step, who, things in others:
                if more := things - all_of_it + (all_of_it - things if kind == 'room' else Counter()):
                    wrong.append(f'player {who} at step {step} in {name}, and not as player {first}: {", ".join(more)}'[:300])
    return wrong, rooms


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('runs', nargs='*', default=['41', '42@10'], help='SEED, or SEED@FLOOR where all of them begin')
    parser.add_argument('--players', type=int, default=3, help='of each run')
    parser.add_argument('--steps', type=int, default=18000, help='of each player, 3600 for a minute of play')
    parser.add_argument('--delay', type=int, default=0, help='milliseconds of play from one player to the other')
    parser.add_argument('--build', type=Path, default=Path('build'))
    parser.add_argument('--original', type=Path, default=os.environ.get('BEYOND_ORIGINAL'))
    args = parser.parse_args()
    if args.original is None:
        parser.error('Run with the project tool or supply --original')
    if {name for _, name in socket.if_nameindex()} != {'lo'} or os.environ.get('DO_NOT_TRACK') != '1':
        raise SystemExit('Use the isolated network namespace and DO_NOT_TRACK=1')
    fill_memory()
    root = Path(tempfile.mkdtemp(prefix='open-bots-', dir=args.build))
    print('Evidence', root, flush=True)
    answers, wrong = defaultdict(list), 0
    with ThreadPoolExecutor(2) as pool:
        for run, (ends, said) in zip(args.runs, pool.map(lambda run: play(args, root, run), args.runs)):
            errors, rooms = other_things(said)
            for who, (end, text) in enumerate(zip(ends, said)):
                errors += [f'player {who} ended with {end}'] * (end != 0)
                errors += [f'player {who}: {line}' for line in re.findall(r'(?m)^.*(?:script error|\[stage\] \d+ error).*$', text)[:3]]
                for kind, steps, answer in re.findall(r'(?m)^\[answer\] \d+ (\w+) (\d+) (-?\d+)$', text):
                    answers[kind].append((int(steps), answer == '-1'))
            print(f'{run}: {rooms} rooms and groups of enemies met by more than one player, {len(errors)} wrong', *errors, sep='\n  ')
            for who, text in enumerate(said):
                for step, room, what in re.findall(r'(?m)^\[doubt\] (\d+) (\d+) (.+)$', text):
                    print(f'  doubt: player {who} at step {step} in room {int(room) % 256} of floor {int(room) // 256}: {what}')
            wrong += len(errors)
    for kind, all_of_them in sorted(answers.items()):
        steps = sorted(step for step, _ in all_of_them)
        print(f'{kind:6} {len(steps):5} answers after {sum(steps) / len(steps):5.1f} steps, 95 of 100 within {steps[len(steps) * 95 // 100]}, '
              f'the last after {steps[-1]}, {sum(no for _, no in all_of_them)} times no')
    sys.exit(bool(wrong))


if __name__ == '__main__':
    main()
