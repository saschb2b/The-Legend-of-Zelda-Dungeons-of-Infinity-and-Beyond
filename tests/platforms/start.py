#!/usr/bin/env python3
"""Starts a package of platforms/build.py on the system that it is for, as its player does after the download.

  python3 tests/platforms/start.py PACKAGE OUT [--version VERSION] [--play] [--original FILE] [--saves FOLDER] [--update [NEXT ...]]

OUT is a new folder for the unpacked package, the home of the player and pictures. Without --play the program only says its version. With
it the program loads the original from PortMaster, unless FILE is PortMaster's zeldadoi.zip, and plays into the first field, on to the next
part of the forest and back. FOLDER has saves of version 2.2.4 for PCs. They come to where that version had them, and the game goes on with
their adventure. With --update the program then finds a higher version in its menu and replaces itself, on Linux only, where it can be told
to trust github.py. NEXT are the packages of these versions, one after the other. Without one it is PACKAGE again as 99.0.0. No window
appears. On a Mac both halves of the program have to start. On Windows the game keeps its files in the real place for them. A game that
takes too long says in which functions it is, on Linux if gdb is installed.
"""
import argparse
import ctypes
import hashlib
import os
import platform
import re
import shutil
import subprocess
import sys
import threading
import time
from pathlib import Path
from zipfile import ZipFile

from saves import lost

NAME = 'Dungeons of Infinity and Beyond'
PROGRAMS = (NAME, NAME + '.exe', 'beyond.aarch64')
HERE = Path(__file__).resolve().parent
MAC = sys.platform == 'darwin'
# Through the title and the menu into the forest, up its path until the picture has glided over several parts of it, and down again
WALK = ['--fast', '--steps', '1300', '--input', '40:1:44,120:1:124,200:1:204,280:1:284,600:12:700,702:15:732,734:12:1000,1004:13:1296']
SHOTS = ['--screen', '640x480', '--shots', '35,110,190,270,599,720,800,880,960,1040,1120,1200,1299']
# GitHub's Macs have no graphics chip. With Apple's software renderer one shader of the quality High takes a quarter of an hour, and a
# picture in Low half a second. So there it hurries through title and menu, and only takes the first steps, in Low.
HURRY = [*(f'{step}:1:{step + 3}' for step in range(8, 72, 8)), '100:12:199']
SHORT_WALK = ['--fast', '--steps', '200', '--input', ','.join(HURRY)]
SHORT_SHOTS = ['--screen', '320x240', '--shots', '5,50,75,100,125,150,175,199']
LOW = '[Display]\r\nHD2D="1"\r\nHD2DQuality="1"\r\n'


def unpack(package, folder):
    if shutil.which('unzip'):  # like every file manager it knows which files can be started
        subprocess.run(['unzip', '-q', package, '-d', folder], check=True)
    else:
        with ZipFile(package) as archive:
            archive.extractall(folder)
    return next(file for file in sorted(folder.rglob('*')) if file.name in PROGRAMS and file.is_file())


def hashes(folder):
    return {file.relative_to(folder): hashlib.sha256(file.read_bytes()).hexdigest() for file in folder.rglob('*') if file.is_file()}


def version_of(program, *before):
    return subprocess.run([*before, program, '--version'], stdout=subprocess.PIPE, text=True, check=True, timeout=120).stdout.strip()


def shorter(text):
    """What the first thread does, out of what `sample` or gdb say about all of them. `sample` looks at a program for three seconds, and here are
    the calls that took most of these, and the functions in which all threads were most often."""
    if not MAC:
        return text.partition('\nThread 1 ')[2].partition('\n\n')[0].splitlines()[1:]
    calls, deepest = [], -1
    for line in text.partition('\nCall graph:\n')[2].splitlines():
        depth = re.match('[ +!:|]*', line).end()
        if depth <= deepest:
            break
        calls.append(line[depth:].partition('  [')[0])
        deepest = depth
    return calls + text.partition('\nSort by top of stack')[2].partition('\n\n')[0].splitlines()[1:12]


def where(game, seconds, out):
    """What a game does that is not ready yet, for the log. A file has the same about all of its threads."""
    file = out / f'after-{seconds}-s.txt'
    look = ['sample', str(game.pid), '3', '-file', file] if MAC else ['gdb', '-nx', '-batch', '-p', str(game.pid), '-ex', 'thread apply all -ascending backtrace']
    if game.poll() is not None or not shutil.which(look[0]):
        return
    for before in ((), ('sudo', '-n')):  # not every Mac lets us look into a program
        try:
            with open(os.devnull if MAC else file, 'w') as text:
                if subprocess.run([*before, *look], stdout=text, stderr=None if MAC else text, timeout=100).returncode == 0:
                    break
        except subprocess.TimeoutExpired:
            print(look[0], 'takes too long.')
    if file.exists():
        text = file.read_text(errors='replace')
        print(f'After {seconds} s the game is here:', *(shorter(text) or text.splitlines()[:80]), sep='\n  ')


def run(start, options, limit, out):
    """Plays until the game ends, for at most `limit` seconds. Returns its exit code, None if it did not end by itself."""
    began = time.time()
    with (out / 'log.txt').open('w') as log:
        game = subprocess.Popen(**start | {'args': [*start['args'], *options, '--shots-to', out], 'stderr': log})
    try:
        code = game.wait(limit)
    except subprocess.TimeoutExpired:
        code = None
        where(game, limit, out)
        game.terminate()  # if it is only slow, it still says how slow
        try:
            game.wait(60)
        except subprocess.TimeoutExpired:
            game.kill()
            game.wait()
    print((out / 'log.txt').read_text(errors='replace'))
    pictures = sorted((int(file.stem[5:]), file.stat().st_mtime - began) for file in out.glob('shot_*.png'))
    print('Pictures:', ', '.join(f'step {step} after {seconds:.1f} s' for step, seconds in pictures))
    return code


def play(program, out, original, saves):
    """The first start ends when the original is there. The second one goes through title and menu, and the last picture shows where to."""
    home = out / 'home'
    data = Path(os.environ['APPDATA'], 'beyond') if os.name == 'nt' else home / ('Library/Application Support/beyond' if MAC else '.local/share/beyond')
    if data.exists():
        raise SystemExit(f'{data} is there already, and the game in it would change.')
    data.mkdir(parents=True)
    if original:
        shutil.copy(original, data / 'zeldadoi.zip')
    old = home / NAME / 'savedata'
    if saves:
        shutil.copytree(saves, old)
    old.mkdir(parents=True, exist_ok=True)
    if MAC:
        (old / 'options.ini').write_text(LOW)
    (old / 'kept.txt').write_text('What a player had with version 2.2.4\n')
    before = hashes(old)
    start = {'args': [program, '--mute'], 'stdout': subprocess.DEVNULL,
             'env': {**os.environ, 'HOME': str(home), 'USERPROFILE': str(home), 'CFFIXED_USER_HOME': str(home)}}
    if sys.platform == 'linux':  # otherwise gdb would have to be the one that starts the game
        start['preexec_fn'] = lambda: ctypes.CDLL(None).prctl(0x59616d61, ctypes.c_ulong(-1))  # PR_SET_PTRACER, PR_SET_PTRACER_ANY
    first, began = subprocess.Popen(**start | {'args': [*start['args'], '--hidden'], 'stderr': subprocess.DEVNULL}), time.monotonic()
    while not (data / 'zeldadoi.port').exists():
        if first.poll() is not None or time.monotonic() - began > 600:
            where(first, 600, out)
            first.kill()
            raise SystemExit('The original did not arrive.\n' + (data / 'log.txt').read_text(errors='replace'))
        time.sleep(0.2)
    print(f'The original is there after {time.monotonic() - began:.0f} s.')
    first.kill()
    first.wait()
    if before.items() - hashes(data / 'savedata').items() or hashes(old) != before:
        raise SystemExit('The saves of version 2.2.4 are not the same any more.')
    code = run(start, ['--hidden', *(SHORT_WALK + SHORT_SHOTS if MAC else WALK + SHOTS)], 600, out)
    if code != 0:
        raise SystemExit('The game did not end.' if code is None else f'The game ended with {code}.')
    places = [line.split(':')[0].strip() for line in (out / 'log.txt').read_text(errors='replace').splitlines() if 'pictures a second' in line]
    if len(set(places)) < 2:
        raise SystemExit(f'The game did not get beyond {places}.')
    missing = lost(old, data / 'savedata') if saves else []
    if missing or hashes(old) != before:
        raise SystemExit('After the game the saves of version 2.2.4 are not right any more.\n' + '\n'.join(missing))
    return start, data / 'savedata'


def one_byte_more(package, out):
    """A higher version for a test: this package again, and its program has one byte more."""
    newer = out / re.sub(r'-v\d.+-Patch-', '-v99.0.0-Patch-', package.name)
    with ZipFile(package) as old, ZipFile(newer, 'w') as new:
        for entry in old.infolist():
            new.writestr(entry, old.read(entry) + (b'\0' if Path(entry.filename).name in PROGRAMS else b''))
    return newer


def update(program, package, out, start, version=None):
    """What a player presses: "Updates" in the main menu, and "Install", again and again until the list is there, because nobody knows how slow
    this computer is. The new program starts by itself with the same options. If it is the old one with one byte more, it would find itself.
    That is why GitHub, or github.py in its place, is gone then."""
    shutil.rmtree(out / 'next', ignore_errors=True)
    newer = unpack(package, out / 'next')
    version = version or version_of(newer)
    release = out / 'releases' / version
    release.mkdir(parents=True)
    shutil.copy(package, release)
    trust = out / 'certificates/authority.pem'
    github = subprocess.Popen([sys.executable, HERE / 'github.py', out / 'releases', '-', trust.parent, '8443'])
    while not (trust.parent / 'server.pem').exists():
        time.sleep(0.1)
    presses = ['40:1:44', '80:2:84', *(f'{step}:1:{step + 4}' for step in range(150, 36000, 50))]
    game = subprocess.Popen(**start | {  # The picture is only there if it takes too long, and shows what the page says then
        'args': [*start['args'], '--hidden', '--screen', '320x240', '--steps', '36000', '--input', ','.join(presses), '--shots', '700', '--shots-to', out],
        'stderr': subprocess.PIPE, 'text': True, 'env': {
            **start['env'], 'BEYOND_RELEASES': 'https://localhost:8443/repositories/1377115680/releases', 'CURL_CA_BUNDLE': str(trust)}})
    limit = threading.Timer(600, lambda: (where(game, 600, out), game.kill()))
    limit.start()
    starts, plays = 0, False
    for line in game.stderr:
        print(line, end='', flush=True)
        starts += line.startswith(NAME)
        if starts == 2:
            github.kill()
            plays = line.startswith('The start: ')
        if plays:
            break
    limit.cancel()
    game.kill()
    github.kill()
    if not plays or program.read_bytes() != newer.read_bytes():
        raise SystemExit(f'The program did not become {version}.')
    print(f'The program has become {version} and started again.')


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('package', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--version')
    parser.add_argument('--play', action='store_true')
    parser.add_argument('--original', type=Path)
    parser.add_argument('--saves', type=Path)
    parser.add_argument('--update', nargs='*', type=Path)
    args = parser.parse_args()
    sys.stdout.reconfigure(line_buffering=True)
    out = args.out.resolve()
    out.mkdir(parents=True)
    program = unpack(args.package, out / 'package')
    if MAC:
        subprocess.run(['codesign', '--verify', '--strict', '--verbose', program.parents[2]], check=True)
    for half in ([], ['arch', '-x86_64']) if MAC and platform.machine() == 'arm64' else ([],):
        said = version_of(program, *half)
        print(' '.join([*half, program.name, 'is', said]))
        if args.version and said != args.version:
            raise SystemExit(f'It should be {args.version}.')
    if args.play or args.update is not None:
        start, saves = play(program, out, args.original, args.saves)
    if args.update == []:
        update(program, one_byte_more(args.package, out), out, start, '99.0.0')
    for package in args.update or ():
        update(program, package, out, start)
        missing = lost(args.saves, saves) if args.saves else []
        if missing:
            raise SystemExit('The update has changed the saves.\n' + '\n'.join(missing))


if __name__ == '__main__':
    main()
