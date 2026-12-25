#!/usr/bin/env python3
"""Starts a package of platforms/build.py on the system that it is for, as its player does after the download.

  python3 tests/platforms/start.py PACKAGE OUT [--version VERSION] [--play] [--original FILE] [--saves FOLDER] [--update [NEXT ...]]

OUT is a new folder for the program, the home of the player and pictures. Setup installs into the real place and is uninstalled in the end.
Without --play the program only says its version, on Linux both when the system opens the AppImage and when that has to unpack itself. With
--play the program loads the original from PortMaster, unless FILE is PortMaster's zeldadoi.zip, and plays into the first field, on to the next
part of the forest and back. With the saves in FOLDER, a folder savedata, it goes on with their adventure. With --update the program then
finds a higher version in its menu and replaces itself, on Linux only, where it can be told to trust github.py. NEXT are the packages of
these versions, one after the other. Without one it is PACKAGE again as 99.0.0. Each of them has to keep the saves. No window appears. On a
Mac both halves of the program have to start. On Windows the game keeps its files in the real place for them. A game that takes too long
says in which functions it is, on Linux if gdb is installed.
"""
import argparse
import ctypes
import hashlib
import os
import platform
import re
import shutil
import signal
import subprocess
import sys
import threading
import time
from pathlib import Path
from zipfile import ZipFile

from saves import lost

NAME = 'Dungeons of Infinity and Beyond'
PROGRAMS = (NAME + '.exe', 'beyond.aarch64')  # in a ZIP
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
    """The program, after what its player does with the file."""
    folder.mkdir(parents=True)
    if package.suffix == '.exe':
        subprocess.run([package.resolve(), '/S'], check=True, timeout=300)
        return Path(os.environ['LOCALAPPDATA'], 'Programs', NAME, NAME + '.exe')
    if package.suffix == '.dmg':
        image, app = folder / 'image', folder / f'{NAME}.app'
        image.mkdir()
        subprocess.run(['hdiutil', 'attach', '-nobrowse', '-mountpoint', image, package], check=True)
        print('In the image:', *sorted(file.name for file in image.iterdir()), sep='\n  ')
        subprocess.run(['ditto', image / app.name, app], check=True)
        subprocess.run(['hdiutil', 'detach', '-force', image], check=True)
        return app / 'Contents/MacOS' / NAME
    if package.suffix == '.AppImage':
        shutil.copyfile(package, folder / package.name)
        (folder / package.name).chmod(0o755)
        return folder / package.name
    with ZipFile(package) as archive:
        archive.extractall(folder)
    program = next(file for file in sorted(folder.rglob('*')) if file.name in PROGRAMS)
    program.chmod(0o755)  # the start script of a handheld does it, too
    return program


def uninstall(program, version):
    """Setup has told Windows about the game, and its uninstaller takes everything away but the saves."""
    import winreg
    with winreg.OpenKey(winreg.HKEY_CURRENT_USER, rf'Software\Microsoft\Windows\CurrentVersion\Uninstall\{NAME}') as entry:
        about = dict(winreg.EnumValue(entry, index)[:2] for index in range(winreg.QueryInfoKey(entry)[1]))
    print('Under Apps:', *(f'{name}: {value}' for name, value in about.items()), sep='\n  ')
    links = [Path(os.environ['APPDATA'], r'Microsoft\Windows\Start Menu\Programs', NAME + '.lnk'), Path(os.environ['USERPROFILE'], 'Desktop', NAME + '.lnk')]
    saves = Path(os.environ['APPDATA'], NAME, 'savedata')
    saves.mkdir(parents=True, exist_ok=True)
    if about['DisplayVersion'] != version or not all(link.is_file() for link in links):
        raise SystemExit(f'Something is missing: {version}, or one of {links}.')
    subprocess.run(about['QuietUninstallString'], check=True)
    until, left = time.monotonic() + 60, [program.parent, *links]
    while left and time.monotonic() < until:  # it goes on in a program of its own, because it deletes itself
        time.sleep(0.2)
        left = [place for place in left if place.exists()]
    if left or not saves.exists():
        raise SystemExit(f'These are left: {left}. The saves are {"still there" if saves.exists() else "gone"}.')
    print('Nothing is left but the saves.')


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


def end(game, how='KILL'):
    """Also what it has started: an AppImage that has unpacked itself waits beside the game."""
    if os.name == 'nt':
        game.kill()
    elif game.returncode is None:
        os.killpg(game.pid, getattr(signal, 'SIG' + how))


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
        end(game, 'TERM')  # if it is only slow, it still says how slow
        try:
            game.wait(60)
        except subprocess.TimeoutExpired:
            end(game)
            game.wait()
    print((out / 'log.txt').read_text(errors='replace'))
    pictures = sorted((int(file.stem[5:]), file.stat().st_mtime - began) for file in out.glob('shot_*.png'))
    print('Pictures:', ', '.join(f'step {step} after {seconds:.1f} s' for step, seconds in pictures))
    return code


def data_of(program, home):
    """Where the game keeps its files. Up to 3.0.0-beta.1 the folder on a PC had a shorter name."""
    if program.name == 'beyond.aarch64':
        return program.parent
    name = 'beyond' if version_of(program) == '3.0.0-beta.1' else NAME if MAC or os.name == 'nt' else NAME.lower().replace(' ', '-')
    return (Path(os.environ['APPDATA']) if os.name == 'nt' else home / ('Library/Application Support' if MAC else '.local/share')) / name


def play(program, out, original, saves):
    """The first start ends when the original is there. The second one goes through title and menu, and the last picture shows where to."""
    home = out / 'home'
    data = data_of(program, home)
    if data.exists() and data != program.parent:
        raise SystemExit(f'{data} is there already, and the game in it would change.')
    (data / 'savedata').mkdir(parents=True)
    if original:
        shutil.copy(original, data / 'zeldadoi.zip')
    if saves:
        shutil.copytree(saves, data / 'savedata', dirs_exist_ok=True)
    if MAC:
        (data / 'savedata/options.ini').write_text(LOW)
    before = hashes(data / 'savedata')
    start = {'args': [program, '--mute', *(['--data', data] if data == program.parent else [])], 'stdout': subprocess.DEVNULL,
             'env': {**os.environ, 'DO_NOT_TRACK': '1', 'HOME': str(home), 'XDG_DATA_HOME': str(home / '.local/share'), 'USERPROFILE': str(home), 'CFFIXED_USER_HOME': str(home)}}
    if os.name != 'nt':
        start['start_new_session'] = True
    if sys.platform == 'linux':  # otherwise gdb would have to be the one that starts the game
        start['preexec_fn'] = lambda: ctypes.CDLL(None).prctl(0x59616d61, ctypes.c_ulong(-1))  # PR_SET_PTRACER, PR_SET_PTRACER_ANY
    first, began = subprocess.Popen(**start | {'args': [*start['args'], '--hidden'], 'stderr': subprocess.DEVNULL}), time.monotonic()
    while not (data / 'zeldadoi.port').exists():
        if first.poll() is not None or time.monotonic() - began > 600:
            where(first, 600, out)
            end(first)
            raise SystemExit('The original did not arrive.\n' + (data / 'log.txt').read_text(errors='replace'))
        time.sleep(0.2)
    print(f'The original is there after {time.monotonic() - began:.0f} s.')
    end(first)
    first.wait()
    if before.items() - hashes(data / 'savedata').items():
        raise SystemExit('The first start has changed the saves.')
    code = run(start, ['--hidden', *(SHORT_WALK + SHORT_SHOTS if MAC else WALK + SHOTS)], 600, out)
    if code != 0:
        raise SystemExit('The game did not end.' if code is None else f'The game ended with {code}.')
    places = [line.split(':')[0].strip() for line in (out / 'log.txt').read_text(errors='replace').splitlines() if 'pictures a second' in line]
    if len(set(places)) < 2:
        raise SystemExit(f'The game did not get beyond {places}.')
    compare(saves, data)
    return start


def compare(saves, data):
    missing = lost(saves, data / 'savedata') if saves else []
    if missing:
        raise SystemExit('The saves have changed.\n' + '\n'.join(missing))


def one_byte_more(package, out):
    """A higher version for a test: this package again, and its program has one byte more."""
    newer = out / package.name
    if package.suffix == '.AppImage':
        newer.write_bytes(package.read_bytes() + b'\0')
        return newer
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
    limit = threading.Timer(600, lambda: (where(game, 600, out), end(game)))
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
    end(game)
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
    others = [['arch', '-x86_64']] if MAC and platform.machine() == 'arm64' else [['env', 'APPIMAGE_EXTRACT_AND_RUN=1']] if program.suffix == '.AppImage' else []
    for way in ([], *others):
        said = version_of(program, *way)
        print(' '.join([*way, program.name, 'is', said]))
        if args.version and said != args.version:
            raise SystemExit(f'It should be {args.version}.')
    if args.play or args.update is not None:
        start = play(program, out, args.original, args.saves)
    if args.update == []:
        update(program, one_byte_more(args.package, out), out, start, '99.0.0')
    for package in args.update or ():
        update(program, package, out, start)
        compare(args.saves, data_of(program, out / 'home'))
    if args.package.suffix == '.exe':
        uninstall(program, said)


if __name__ == '__main__':
    main()
