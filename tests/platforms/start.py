#!/usr/bin/env python3
"""Starts a package of platforms/build.py on the system that it is for, as its player does after the download.

  python3 tests/platforms/start.py PACKAGE OUT [--version X.Y.Z] [--play | --ways] [--original FILE] [--saves FOLDER] [--update]

OUT is a new folder for the unpacked package, the home of the player and pictures. Without --play the program only says its version. With
it the program loads the original from PortMaster, unless FILE is PortMaster's zeldadoi.zip, and plays into the first field, on to the next
part of the forest and back. FOLDER has saves of version 2.2.4 for PCs. They come to where that version had them, and the game goes on with
their adventure. With --update the program then finds a higher version in its menu and replaces itself, on Linux only, where it can be told
to trust github.py. No window appears. On a Mac both halves of the program have to start. On Windows the game keeps its files in the real
place for them.

A game that takes too long says in which functions it is, on Linux if gdb is installed. --ways is for a system that nobody here has: there
it plays several times, each time in another way and once in a window, and the last lines say how far it came.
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
WAYS = (  # a name, how many seconds it may take, options, and what the player has chosen in the game's own
    ('as in the test, High at 640x480', 600, ['--hidden', '--screen', '640x480', *WALK], ''),
    ('Low at 320x240', 180, ['--hidden', '--screen', '320x240', *WALK], '[Display]\r\nHD2D="1"\r\nHD2DQuality="1"\r\n'),
    ('the flat view at 640x480', 180, ['--hidden', '--screen', '640x480', *WALK], '[Display]\r\nHD2D="0"\r\n'),
    # Only this one waits for the display, chooses the quality by itself, and shows the first page until its shaders are there
    ('as players have it, in a window', 180, ['--screen', '640x480', '--input', ','.join(f'{step}:1:{step + 4}' for step in range(60, 12000, 60))], ''),
    ('as in the test, with the time of each shader', 900, ['--hidden', '--screen', '640x480', *WALK], ''),  # gl_times.c
)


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


def run(start, options, limit, out, moments=()):
    """Plays until the game ends, for at most `limit` seconds. Then, and at these moments, it says where it is. Returns its exit code, None if
    it did not end by itself, and how far it came."""
    began = time.time()
    with (out / 'log.txt').open('w') as log:
        game = subprocess.Popen(**start | {'args': [*start['args'], *options, '--shots-to', out], 'stderr': log})
    code = None
    for seconds in (*moments, limit):
        try:
            code = game.wait(began + seconds - time.time())
            break
        except subprocess.TimeoutExpired:
            where(game, seconds, out)
    else:
        game.terminate()  # if it is only slow, it still says how slow
        try:
            game.wait(60)
        except subprocess.TimeoutExpired:
            game.kill()
            game.wait()
    print((out / 'log.txt').read_text(errors='replace'))
    pictures = sorted((int(file.stem[5:]), f'step {file.stem[5:]} after {file.stat().st_mtime - began:.1f} s') for file in out.glob('shot_*.png'))
    print('Pictures:', ', '.join(text for _, text in pictures))
    return code, pictures[-1][1] if pictures else 'no picture'


def try_ways(start, out):
    library = out / 'gl_times.so'
    linked = ['-Wl,-reexport_framework,OpenGL'] if MAC else ['-fPIC', '-Wl,--no-as-needed', '-lEGL']
    subprocess.run(['cc', '-shared', HERE / 'gl_times.c', '-o', library, *linked])
    results = []
    for number, (name, limit, options, chosen) in enumerate(WAYS, 1):
        print(f'\nWay {number}, {name}')
        way = out / f'way-{number}'
        (way / 'savedata').mkdir(parents=True)
        if chosen:
            (way / 'savedata/options.ini').write_text(chosen)
        if 'shader' in name:
            start['env']['SDL_OPENGL_LIBRARY' if MAC else 'SDL_VIDEO_EGL_DRIVER'] = str(library)
        shots = ','.join(map(str, (*range(11), *range(20, 12000, 20 if '--steps' in options else 120))))
        code, reached = run(start, [*options, '--time', '--saves', way / 'savedata', '--shots', shots], limit, way,
                            [seconds for seconds in (20, 60, 180, 400) if seconds < limit])
        results.append((code, f'Way {number}, {name}: {reached}, ' + (f'stopped after {limit} s' if code is None else f'ended by itself with {code}')))
    print('', *(text for _, text in results), sep='\n')
    if results[0][0] != 0:
        raise SystemExit(1)


def play(program, out, original, saves, ways):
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
    if ways:
        return try_ways(start, out)
    code, _ = run(start, ['--hidden', '--screen', '640x480', *WALK, '--shots', '35,110,190,270,599,720,800,880,960,1040,1120,1200,1299'], 600, out)
    if code != 0:
        raise SystemExit('The game did not end.' if code is None else f'The game ended with {code}.')
    places = [line.split(':')[0].strip() for line in (out / 'log.txt').read_text(errors='replace').splitlines() if 'pictures a second' in line]
    if len(set(places)) < 2:
        raise SystemExit(f'The game did not get beyond {places}.')
    missing = lost(old, data / 'savedata') if saves else []
    if missing or hashes(old) != before:
        raise SystemExit('After the game the saves of version 2.2.4 are not right any more.\n' + '\n'.join(missing))
    return start


def update(program, package, out, start):
    """What a player presses: "Updates" in the main menu, and "Install", again and again until the list is there, because nobody knows how slow
    this computer is. The higher version is this package again, and its program has one byte more. It starts by itself with the same options,
    so it would find itself. That is why GitHub, or github.py in its place, is gone then."""
    release = out / 'release' / re.sub(r'-v[\d.]+-', '-v99.0.0-', package.name)
    release.parent.mkdir()
    with ZipFile(package) as old, ZipFile(release, 'w') as new:
        for entry in old.infolist():
            content = old.read(entry)
            if Path(entry.filename).name in PROGRAMS:
                newer = content = content + b'\0'
            new.writestr(entry, content)
    trust = out / 'certificates/authority.pem'
    github = subprocess.Popen([sys.executable, HERE / 'github.py', release.parent, '99.0.0', '-', trust.parent, '8443'])
    while not (trust.parent / 'server.pem').exists():
        time.sleep(0.1)
    for saves in list((out / 'home').rglob('savedata')):
        shutil.rmtree(saves)  # Their player can have changed the buttons, and "Updates" is on another one then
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
    if not plays or program.read_bytes() != newer:
        raise SystemExit('The program did not replace itself.')
    print('The program has replaced itself and started again.')


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('package', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--version')
    parser.add_argument('--play', action='store_true')
    parser.add_argument('--ways', action='store_true')
    parser.add_argument('--original', type=Path)
    parser.add_argument('--saves', type=Path)
    parser.add_argument('--update', action='store_true')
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
    if args.play or args.ways or args.update:
        start = play(program, out, args.original, args.saves, args.ways)
    if args.update:
        update(program, args.package, out, start)


if __name__ == '__main__':
    main()
