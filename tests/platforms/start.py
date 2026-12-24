#!/usr/bin/env python3
"""Starts a package of platforms/build.py on the system that it is for, as its player does after the download.

  python3 tests/platforms/start.py PACKAGE OUT [--version X.Y.Z] [--play] [--original FILE] [--saves FOLDER] [--update]

OUT is a new folder for the unpacked package, the home of the player and pictures. Without --play the program only says its version. With
it the program loads the original from PortMaster, unless FILE is PortMaster's zeldadoi.zip, and plays into the first field. FOLDER has
saves of version 2.2.4 for PCs. They come to where that version had them, and the game goes on with their adventure. With --update the
program then finds a higher version in its menu and replaces itself, on Linux only, where it can be told to trust github.py. No window
appears. On a Mac both halves of the program have to start. On Windows the game keeps its files in the real place for them.
"""
import argparse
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
    (old / 'kept.txt').write_text('What a player had with version 2.2.4\n')
    before = hashes(old)
    start = {'args': [program, '--hidden', '--mute'], 'stdout': subprocess.DEVNULL, 'stderr': subprocess.DEVNULL,  # log.txt has it, too
             'env': {**os.environ, 'HOME': str(home), 'USERPROFILE': str(home), 'CFFIXED_USER_HOME': str(home)}}
    first, began = subprocess.Popen(**start), time.monotonic()
    while not (data / 'zeldadoi.port').exists():
        if first.poll() is not None or time.monotonic() - began > 600:
            first.kill()
            raise SystemExit('The original did not arrive.\n' + (data / 'log.txt').read_text(errors='replace'))
        time.sleep(0.2)
    print(f'The original is there after {time.monotonic() - began:.0f} s.')
    first.kill()
    first.wait()
    if before.items() - hashes(data / 'savedata').items() or hashes(old) != before:
        raise SystemExit('The saves of version 2.2.4 are not the same any more.')
    start['args'] += ['--fast', '--screen', '640x480', '--steps', '600', '--input', '40:1:44,120:1:124,200:1:204,280:1:284',
                      '--shots', '35,110,190,270,599', '--shots-to', out]
    ended = subprocess.run(**start, timeout=600).returncode
    log = (data / 'log.txt').read_text(errors='replace')
    print(*(line for line in log.splitlines() if not line.startswith('Input: ')), sep='\n')
    if ended:
        raise SystemExit(f'The game ended with {ended}.')
    places = [line.split(':')[0].strip() for line in log.splitlines() if 'pictures a second' in line]
    if len(set(places)) < 2:
        raise SystemExit(f'The game did not get beyond {places}.')
    missing = lost(old, data / 'savedata') if saves else []
    if missing or hashes(old) != before:
        raise SystemExit('After the game the saves of version 2.2.4 are not right any more.\n' + '\n'.join(missing))
    return start['env']


def update(program, package, out, settings):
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
    game = subprocess.Popen(  # The picture is only there if it takes too long, and shows what the page says then
        [program, '--hidden', '--mute', '--screen', '320x240', '--steps', '36000', '--input', ','.join(presses), '--shots', '700', '--shots-to', out],
        stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, env={
            **settings, 'BEYOND_RELEASES': 'https://localhost:8443/repositories/1377115680/releases', 'CURL_CA_BUNDLE': str(trust)})
    limit = threading.Timer(600, game.kill)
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
    parser.add_argument('--original', type=Path)
    parser.add_argument('--saves', type=Path)
    parser.add_argument('--update', action='store_true')
    args = parser.parse_args()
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
    if args.play or args.update:
        settings = play(program, out, args.original, args.saves)
    if args.update:
        update(program, args.package, out, settings)


if __name__ == '__main__':
    main()
