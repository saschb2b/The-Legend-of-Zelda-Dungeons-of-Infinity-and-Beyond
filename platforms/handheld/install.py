"""Puts the game into the Ports folder of a handheld, or brings an older version there up to date.

The start script beside this folder calls it, and so does the updater inside versions up to 2.2.4, which can only be told about a
new version this way. That one passes the PortMaster package it has loaded. Otherwise the game loads it by itself when it first starts.

It has to run with Python 3.7, the oldest one on current handhelds.
"""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
import xml.etree.ElementTree as ET
from pathlib import Path
from zipfile import BadZipFile, ZipFile

HERE = Path(__file__).resolve().parent
PROGRAM = 'beyond.aarch64'
LAUNCHER = 'Zelda Dungeons of Infinity and Beyond.sh'
GAME = 'zeldadoi-beyond'
ORIGINAL = 'zeldadoi.port'
FILES = (PROGRAM, 'cover.png', 'gameinfo.xml', 'README.md', 'LICENSE')
SAVES_FORMAT = 4

# Up to version 2.2.4 GameMaker's own player ran the game with these files.
OLD_FILES = ('gmloadernext.aarch64', 'lib', 'libs.aarch64', 'license', 'tools', 'splash.png', 'screenshot.png', 'zeldadoi.md', 'log.txt',
             'update.log', 'controller.py', 'updater.py', 'install.py', '__pycache__')
# What its updater still looks for after this script. The launcher removes them then.
OLD_UPDATER_FILES = ('gmloader.json', 'patch-version.txt')

# Before 2.0.0 the game was the 4:3 edition and had these names.
EDITION_43 = {'game': 'zeldadoi-43', 'launcher': 'Zelda Dungeons of Infinity 4-3.sh',
              'installer': 'zeldadoi-43-installer', 'installer launcher': 'Install Zelda Dungeons of Infinity 4-3.sh'}


def say(text):
    print(text, flush=True)


def remove(path):
    if path.is_dir():
        shutil.rmtree(str(path))
    elif path.exists():
        path.unlink()


def sha256(path):
    total = hashlib.sha256()
    with path.open('rb') as file:
        for part in iter(lambda: file.read(1 << 20), b''):
            total.update(part)
    return total.hexdigest()


def ensure_stopped(game, proc=Path('/proc')):
    """Nothing may be replaced while the game runs from this folder."""
    for entry in proc.iterdir() if proc.exists() else ():
        if not entry.name.isdigit():
            continue
        try:
            # Only the program itself counts. The helper for the controller names it too and stays a moment longer.
            name = Path((entry / 'cmdline').read_bytes().split(b'\0', 1)[0].decode(errors='replace')).name
            if name in (PROGRAM, OLD_FILES[0]) and (entry / 'cwd').resolve() == game.resolve():
                raise RuntimeError('Close Dungeons of Infinity before installing the update.')
        except OSError:
            continue


def recover(game):
    """If an update of an old version was interrupted, the only whole copy of the game and its saves may lie elsewhere."""
    recovery = game.parent / f'.{game.name}-update/recovery.py'
    if recovery.is_file():
        subprocess.run([sys.executable, str(recovery), 'recover', '--game-dir', str(game)], check=True)


def find_edition_43(ports):
    """The folder of the 4:3 edition if it has to be moved, checked but not changed."""
    old = ports / EDITION_43['game']
    recover(old)
    if not old.is_dir():
        return None
    ensure_stopped(old)
    if (ports / GAME).exists():
        raise RuntimeError(f'Both {old.name} and {GAME} exist. Keep the folder with your saves, then run the installer again.')
    return old


def remove_edition_43(ports):
    """What is left of it when its folder has the new name. Its installer would bring it back."""
    remove(ports / EDITION_43['launcher'])
    work = ports / f'.{EDITION_43["game"]}-update'
    if work.is_dir() and not (work / 'transaction.json').exists():
        remove(work)
    payload = ports / EDITION_43['installer']
    if (payload / 'install.py').is_file() and (payload / 'manifest.json').is_file():
        remove(payload)
        remove(ports / EDITION_43['installer launcher'])


def back_up_saves(game, work, version):
    """The format of the saves changes when a new version first writes them. Keep a copy that the older one can read."""
    saves, note = game / 'savedata', game / 'save-schema.txt'
    known = int(note.read_text()) if note.exists() else 0
    backup = game / 'save-backups' / f'before-{version}.zip'
    if known >= SAVES_FORMAT or not (saves / 'Users').is_file() or backup.exists():
        return
    with ZipFile(work / backup.name, 'w') as archive:
        for file in sorted(saves.rglob('*')):
            if file.is_file():
                archive.write(file, file.relative_to(saves))
    backup.parent.mkdir(exist_ok=True)
    (work / backup.name).replace(backup)
    say(f'Saved a copy of the existing saves in save-backups/{backup.name}.')


def take_original(package, manifest, target):
    """The original game out of PortMaster's package, as the program wants to have it."""
    if sha256(package) != manifest['upstream_sha256']:
        raise ValueError('The PortMaster package is damaged. Installation stopped.')
    with ZipFile(package) as archive, archive.open('zeldadoi/' + ORIGINAL) as source, target.open('wb') as file:
        shutil.copyfileobj(source, file, 1 << 20)


def refresh_list(ports):
    """EmulationStation keeps its list in memory. Its own interface updates name, text and picture without a restart."""
    client = urllib.request.build_opener(urllib.request.ProxyHandler({}))

    def ask(path, data=None, kind='application/json'):
        request = urllib.request.Request('http://127.0.0.1:1234' + path, data=data, headers={'Content-Type': kind})
        with client.open(request, timeout=3) as answer:
            return answer.read()

    try:
        ask('/reloadgames')
        for _ in range(5):
            entries = json.loads(ask('/systems/ports/games'))
            entry = next((e for e in entries if Path(e['path']).resolve() == (ports / LAUNCHER).resolve()), None)
            if entry:
                break
            time.sleep(0.5)
        if not entry:
            return
        info = ET.parse(HERE / 'gameinfo.xml').getroot().find('game')
        about = {key: info.findtext(key) for key in ('name', 'desc', 'developer', 'publisher', 'genre', 'players')}
        ask('/systems/ports/games/' + entry['id'], json.dumps(about).encode())
        for picture in ('image', 'thumbnail'):
            ask(f'/systems/ports/games/{entry["id"]}/media/{picture}', (HERE / 'cover.png').read_bytes(), 'image/png')
    except (OSError, ValueError, KeyError, TypeError, ET.ParseError):
        say('Refresh the Ports game list to see the new entry.')


def install(ports, package=None, refresh=True):
    ports = ports.resolve()
    ports.mkdir(parents=True, exist_ok=True)
    game = ports / GAME
    recover(game)
    edition_43 = find_edition_43(ports)
    ensure_stopped(game)
    manifest = json.loads((HERE / 'manifest.json').read_text())
    if sha256(HERE / PROGRAM) != manifest['program_sha256']:
        raise ValueError(f'{PROGRAM} is damaged. Copy the installer to the device again.')
    for left in ports.glob('.doi-install-*'):  # by an installation that was interrupted
        remove(left)
    with tempfile.TemporaryDirectory(prefix='.doi-install-', dir=str(ports)) as folder:
        # Everything that can fail comes first, and only then the game's folder changes. The device can go off at any moment: until the
        # launcher is replaced the old version still has all of its files, and what lies on the card is never younger than its name.
        work = Path(folder)
        if package:
            say('Unpacking the original game...')
            take_original(package, manifest, work / ORIGINAL)
            (work / 'patch-version.txt').write_text(manifest['version'] + '\n')
        for name in (*FILES, LAUNCHER):
            shutil.copyfile(str(HERE / name), str(work / name))
        for name in (PROGRAM, LAUNCHER):
            (work / name).chmod(0o755)
        back_up_saves(edition_43 or game, work, manifest['version'])
        (work / 'save-schema.txt').write_text(f'{SAVES_FORMAT}\n')

        say('Installing. Your saves stay as they are...')
        target = edition_43 or game
        (target / 'savedata').mkdir(parents=True, exist_ok=True)
        changed = (target / OLD_FILES[0]).exists() and not package  # the original there has the changes of the old version in it
        os.sync()
        for file in sorted(work.iterdir()):
            if file.is_file() and file.name != LAUNCHER:
                file.replace(target / file.name)
        os.sync()
        if edition_43:
            edition_43.replace(game)
            say(f'Moved the 4:3 edition and its saves to {GAME}.')
        (work / LAUNCHER).replace(ports / LAUNCHER)
        os.sync()
    for name in ((ORIGINAL,) if changed else ()) + OLD_FILES + (() if package else OLD_UPDATER_FILES):
        remove(game / name)
    remove_edition_43(ports)
    if refresh:
        refresh_list(ports)
    say('Installed. Start Zelda Dungeons of Infinity and Beyond from Ports.')


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--ports-dir', type=Path, required=True)
    parser.add_argument('--upstream-zip', type=Path, help="PortMaster's zeldadoi.zip, only from the updater of versions up to 2.2.4")
    parser.add_argument('--no-refresh', action='store_true', help='leave the list of games alone')
    args = parser.parse_args()
    try:
        install(args.ports_dir, args.upstream_zip, not args.no_refresh)
    except (OSError, ValueError, KeyError, RuntimeError, BadZipFile, subprocess.SubprocessError) as error:
        print(f'Installation failed: {error}', file=sys.stderr, flush=True)
        return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
