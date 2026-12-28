#!/usr/bin/env python3
"""Opens the whole program like a player, without a folder, with the real package on a server that does wrong what it is told (bad_server.py).
At the end the player installs a new version from the menu of the game.

opened_by_player.py PROGRAM ZIP PACK    `beyond`, PortMaster's zeldadoi.zip and the pack of tools/additions.py that fits the program,
                                        or - if that is inside the program. No window appears.
opened_by_player.py --with CERTIFICATE COMMAND… -- PROGRAM ZIP PACK    The same on another system, see updates.py. PROGRAM and PACK
                                        lie in the folder of the certificate, and everybody may change what is written there.
"""
import hashlib
import json
import os
import subprocess
import sys
import tempfile
import threading
import time
import zipfile
from pathlib import Path

from PIL import Image, ImageChops

from bad_server import BadServer

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

B, A, X = 0, 1, 2  # buttons of --input: the first one ends the program on the first page, all others go on
END, LOST = 'The program ends.\n', 'The start before did not end by itself.'  # docs/PLATFORMS.md, "What a device says"
FIRST = 700  # steps for a start that loads the original. On a busy computer the page takes 350 of them, and 60 later the light is back
mistakes = []


def check(good, what):
    if not good:
        mistakes.append(what)
        print(f'WRONG {what}', flush=True)


class Player:
    def __init__(self, by, program, pack, server, folder):
        self.by, self.program, self.pack = by, program, pack
        self.lies_in(folder)
        self.settings = dict(os.environ, CURL_CA_BUNDLE=str(server.certificate), SSL_CERT_FILE=str(server.certificate))

    def lies_in(self, folder, given=True):
        """The folder of the app. If it is not given, the program has to find it by itself, and hears that this is meant."""
        self.folder, self.given = folder, given
        self.port, self.log, self.log_before = (folder / name for name in ('zeldadoi.port', 'log.txt', 'log-before.txt'))

    def open(self, what, address, steps, *presses, code=0, alone=True, more=()):
        """Gives what the program said. Its steps take a sixtieth of a second each, the first ones belong to the first page. A press is a
        button and the step at which it goes down. It is not alone if another program begins when it ends, which has a log.txt, too."""
        by = self.by
        if not self.given:
            self.settings['BEYOND_AS_PLAYER'] = '1'
        if by:  # the environment of this computer does not reach another one
            by = [*by[:-1], 'env', *(f'{name}={value}' for name, value in self.settings.items() if os.environ.get(name) != value), by[-1]]
        command = [*by, str(self.program), *(['--data', str(self.folder)] if self.given else []), '--from', address, '--hidden', '--every-picture',
                   '--screen', '320x240', '--steps', str(steps)]
        if self.pack:
            command += ['--additions', str(self.pack)]
        if presses:
            command += ['--input', ','.join(f'{step}:{button}:{step + 4}' for button, step in presses)]
        command += more
        before = self.log.read_text() if self.log.exists() else ''
        run = subprocess.run(command, env=self.settings, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=300)
        check(run.returncode == code, f'{what}: it ended with {run.returncode}. It said:\n{run.stdout}')
        said = self.log.read_text()
        check(said.startswith('Dungeons of Infinity and Beyond '), f'{what}: log.txt begins with "{said[:60]}"')
        if alone:
            more = [line for line in said.splitlines() if line not in run.stdout]
            check(not more, f'{what}: log.txt has lines that the error output has not: {more}')
            check((END in said) == (code == 0), f'{what}: log.txt ends with "{said[-60:]}"')
            check(not before or self.log_before.read_text() == before, f'{what}: log-before.txt is not the log of the start before')
            check((LOST in said) == (END not in before and before != ''), f'{what}: whether the start before ended by itself')
        return run.stdout

    def saves_there(self):
        return (self.folder / 'savedata').is_dir()  # the game makes it when it begins


def goes_over_into_title(what, shots, steps):
    """From the first picture on there is only the small light in the dark. Nobody sees where the program ends and the title of the game begins."""
    pictures = [Image.open(shots / f'shot_{step}.png').convert('RGB') for step in range(steps)]
    lit = pictures[0].point(lambda value: 255 if value > 8 else 0).getbbox()
    check(lit and lit[2] - lit[0] < pictures[0].width / 15, f'{what}: the first picture has more than the small light: {lit}')
    changes = [max(most for _, most in ImageChops.difference(*pair).getextrema()) for pair in zip(pictures, pictures[1:])]
    jumps = {step + 1: change for step, change in enumerate(changes) if change > 8}
    check(not jumps, f'{what}: these pictures are others than the ones before them, by so much: {jumps}')


def goes_on_from_page(what, shots, steps):
    """The name of the page stands in every picture, also when the game has begun. Behind it it gets dark once, and light again: there is no second
    beginning."""
    gold, behind = [], []
    for step in range(steps):
        picture = Image.open(shots / f'shot_{step}.png').convert('L')
        wide, high = picture.size
        name = picture.crop((wide // 2 - high // 3, high // 60, wide // 2 + high // 3, high * 3 // 10))
        gold.append(sum(name.histogram()[120:]) / (name.width * name.height))
        behind.append(sum(level * count for level, count in enumerate(picture.crop((0, high // 2, wide, high)).histogram())) / (wide * (high - high // 2)))
    gone = [step for step, part in enumerate(gold) if part < 0.7 * gold[0]]
    check(gold[0] > 0.1 and not gone, f'{what}: the name is not there in these pictures: {gone[:20]}')
    dark = [step for step, light in enumerate(behind) if light < 0.1 * behind[0]]
    check(dark and dark[-1] - dark[0] == len(dark) - 1, f'{what}: behind the name it is dark in these pictures: {dark[:3]} to {dark[-3:]}')
    check(dark and max(behind[dark[-1]:]) > 0.5 * behind[0], f'{what}: the light did not come up again')


def leaves_the_player_alone(one, home):
    """A test that does not say where it may write ends at once (Options::lacks_folder). The folder of whoever plays on this computer stays as it is."""
    what, folder = 'a test without a folder', home / 'dungeons-of-infinity-and-beyond'
    (folder / 'savedata').mkdir(parents=True)
    for name in ('zeldadoi.port', 'log.txt', 'log-before.txt', 'savedata/options.ini'):
        (folder / name).write_text(f'This {name} belongs to whoever plays here.\n')

    def there():
        return {str(file): (file.stat().st_mtime_ns, file.read_bytes() if file.is_file() else None) for file in (home, *home.rglob('*'))}
    before = there()
    settings = dict(one.settings, HOME=str(home), XDG_DATA_HOME=str(home))
    settings.pop('BEYOND_AS_PLAYER', None)
    starts = {'--hidden': ['--hidden'], '--steps': ['--mute', '--steps', '5'], '--fast': ['--fast', '--hidden', '--saves', str(home / 'saves')],
              '--screen': ['--install', str(folder / 'zeldadoi.port'), '--screen', '640x480']}
    for named, words in starts.items():
        run = subprocess.run([str(one.program), *words], env=settings, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=60)
        check(run.returncode == 5 and run.stdout.startswith(f'beyond: {named} is for tests') and run.stdout.count('\n') == 1,
              f'{what}, with {named}: it ended with {run.returncode}. It said:\n{run.stdout}')
    check(there() == before, f'{what}: something is different in the folder of whoever plays here')


def goes_on_from_beta(one, home):
    """3.0.0-beta.1 had another name for the folder in the system's place. The next version renames it. This goes away with 3.0.0."""
    what, given = 'somebody who has played 3.0.0-beta.1', one.folder
    options = 'savedata/options.ini'
    home.mkdir()
    given.rename(home / 'beyond')
    (home / 'beyond' / options).write_text('[Display]\nFullScreen="0"\n[Audio]\nVibration="3"\n')
    one.settings['XDG_DATA_HOME'] = str(home)
    one.lies_in(home / 'dungeons-of-infinity-and-beyond', given=False)
    before = (home / 'beyond' / 'log.txt').read_text()
    for start, words in enumerate(('has got its new name', '')):
        said = one.open(what, 'https://localhost:1/zip', 120)
        check(('3.0.0-beta.1' in said) == (start == 0) and words in said, f'{what}: it said:\n{said}')
        check([file.name for file in home.iterdir()] == [one.folder.name], f'{what}: these are there: {[*home.iterdir()]}')
        check('Vibration="3' in (one.folder / options).read_text(), f'{what}: the options are gone')
        check(start == 1 or one.log_before.read_text() == before, f'{what}: the last log of the beta is gone')
    one.folder.rename(given)
    one.lies_in(given)


class Apps:
    """What Windows lists as installed: an entry as the one of our Setup, for a copy in this folder."""

    PLACE = 'HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Dungeons of Infinity and Beyond'

    def __init__(self, one):
        self.one = one

    def does(self, *words):
        return subprocess.run([*self.one.by, 'reg', *words], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=120).stdout

    def enter(self, folder):
        for name, value in (('InstallLocation', 'Z:' + str(folder).replace('/', '\\')), ('DisplayVersion', '0.0.1')):  # Wine's drive with everything
            self.does('add', self.PLACE, '/f', '/v', name, '/t', 'REG_SZ', '/d', value)

    def version(self):
        return self.does('query', self.PLACE, '/v', 'DisplayVersion').split('REG_SZ')[-1].strip()

    def forget(self):
        self.does('delete', self.PLACE, '/f')


def updates_itself(one, server):
    """In the title A leads to the menu, X there to the page of the updates, and A installs the new version. That begins by itself, with the
    same options for the program, so with the same presses too. But then the server does not know any versions any more. On Linux it is an AppImage
    with a name that the player has given it, in a folder with the game."""
    what, windows = 'a new version', one.program.suffix == '.exe'
    if windows:
        old, name = one.program.read_bytes(), one.program.name
    else:  # what the runtime at its beginning does, as far as the program in it hears of that
        old, name = f'#!/bin/sh\nAPPIMAGE=$(readlink -f "$0") APPDIR="{one.program.parent}" exec "{one.program}" "$@"\n#'.encode(), 'My game.AppImage'
        one.lies_in(one.folder, given=False)
    one.program = one.folder / name
    one.program.write_bytes(old)
    one.program.chmod(0o755)
    new = old + b'new'
    if windows:
        with zipfile.ZipFile(server.folder / 'new', 'w', zipfile.ZIP_DEFLATED) as file:
            file.writestr('Dungeons of Infinity and Beyond.exe', new)
        apps = Apps(one)
        apps.enter(one.folder.parent / 'another copy')
        one.open('a copy beside the installed one', 'https://localhost:1/zip', 60)
        check(apps.version() == '0.0.1', f'a copy beside the installed one: under Apps stands {apps.version()}')
        apps.enter(one.folder)
    else:
        (server.folder / 'new').write_bytes(new)
    package = (server.folder / 'new').read_bytes()
    file = {'name': f'Dungeons-of-Infinity-and-Beyond-{"Windows.zip" if windows else "Linux.AppImage"}', 'state': 'uploaded', 'size': len(package),
            'digest': 'sha256:' + hashlib.sha256(package).hexdigest(), 'browser_download_url': f'{server.addresses["https"]}/new'}
    versions = server.folder / 'versions'
    versions.write_text(json.dumps([{'tag_name': 'v99.0.0', 'body': '- News', 'assets': [file]}]))
    one.settings['BEYOND_RELEASES'] = f'{server.addresses["https"]}/versions'
    options = one.folder / 'savedata' / 'options.ini'
    options.write_text('[Display]\nFullScreen="0"\n[Audio]\nVibration="3"\n')

    def forget():
        while not any(address.endswith('/new') for address, _, _ in server.asked):
            time.sleep(0.05)
        versions.unlink()
    threading.Thread(target=forget, daemon=True).start()
    said = one.open(what, 'https://localhost:1/zip', 900, (A, 300), (X, 420), (A, 600), alone=False)
    if windows:  # there the old program ends while the new one begins, which plays the same steps once more
        time.sleep(60)
        said += one.log.read_text()
    check(END in one.log_before.read_text() and LOST not in said, f'{what}: the old one did not end by itself')
    check(said.count('Dungeons of Infinity and Beyond ') == 2 + windows, f'{what}: it did not start again. It said:\n{said}')
    check(one.program.read_bytes() == new, f'{what}: another program is there')
    check('Vibration="3' in options.read_text(), f'{what}: the options are gone: {options.read_text()}')
    if windows:
        check(f' {apps.version()}, ' in one.log.read_text().splitlines()[0], f'{what}: under Apps stands {apps.version()}')
        apps.forget()
    else:
        check(str(one.program).replace(str(Path.home()), '~') in one.log.read_text().splitlines()[1], f'{what}: log.txt does not name the AppImage')
    names = sorted(file.name for file in one.folder.iterdir())
    known = [one.program.name, 'data_d.cache', 'data_r.cache', 'log-before.txt', 'log.txt', 'savedata', 'zeldadoi.port']
    check(names == sorted(known), f'{what}: these are there: {names}')


def trusted(certificate, server):
    """Waits until the other system trusts the server, and makes a folder that is the same here and there."""
    (certificate.parent / 'ready').unlink(missing_ok=True)
    certificate.write_bytes(server.certificate.read_bytes())
    while not (certificate.parent / 'ready').exists():
        time.sleep(0.5)
    return Path(tempfile.mkdtemp(dir=certificate.parent))


def main():
    fill_memory()
    if len(sys.argv) < 4:
        sys.exit(__doc__.strip())
    by, certificate = [], None
    if sys.argv[1] == '--with':
        certificate, end = Path(sys.argv[2]).resolve(), sys.argv.index('--')
        by, sys.argv[1:end + 1] = sys.argv[3:end], []
    program, package = (Path(word).resolve() for word in sys.argv[1:3])
    pack = None if sys.argv[3] == '-' else Path(sys.argv[3]).resolve()
    game = zipfile.ZipFile(package).read('zeldadoi/zeldadoi.port')
    with tempfile.TemporaryDirectory() as place:
        root = Path(place)
        (root / 'files').mkdir()
        (root / 'files' / 'zip').symlink_to(package)
        with BadServer(root / 'files') as server:
            if certificate:
                root = trusted(certificate, server)
            https = server.addresses['https']
            nobody = 'https://localhost:1/zip'
            one = Player(by, program, pack, server, root / 'one')

            one.open('B while it loads', f'{https}/slow=4000000/zip', 600, (B, 60))
            check(sorted(file.name for file in one.folder.iterdir()) == ['log.txt'], 'B while it loads: something is left')

            shots = root / 'shots'
            shots.mkdir()
            one.open('the first start', f'{https}/zip', FIRST, more=('--shots', ','.join(map(str, range(FIRST))), '--shots-to', str(shots)))
            goes_on_from_page('the first start', shots, FIRST)
            check(one.port.exists() and one.port.read_bytes() == game, 'the first start: the game is not there')
            check(one.saves_there(), 'the first start: the game did not begin')
            told = one.log.read_text()
            for words in ('Graphics: ', 'The start: first page after ', 'At the end:', '  Title: 60 pictures a second'):  # docs/PLATFORMS.md
                check(words in told, f'the first start: "{words}" is not in the log')
            check(one.by or str(Path.home()) not in told, 'the first start: the log knows the home folder')  # another system has its own
            asked = len(server.asked)

            rooms = one.folder / 'data_r.cache'
            check(rooms.exists() and rooms.stat().st_size < 3_000_000, 'the first start: the rooms were not kept, or they are large')
            made = rooms.stat().st_mtime_ns
            dark = 42
            one.open('a later start', f'{https}/zip', 120, more=('--shots', ','.join(map(str, range(dark))), '--shots-to', str(shots)))
            goes_over_into_title('a later start', shots, dark)
            check(len(server.asked) == asked, 'a later start: it asks the server')
            check(rooms.stat().st_mtime_ns == made, 'a later start: the rooms were made again')
            good = rooms.read_bytes()
            rooms.write_bytes(good[:500_000] + bytes(1000) + good[501_000:])
            one.open('damaged rooms', f'{https}/zip', 120)
            check(rooms.read_bytes() == good, 'damaged rooms: they were not made again')

            damaged = bytearray(game)
            damaged[-200_000:] = bytes(200_000)  # the list of its files
            one.port.write_bytes(damaged)
            said = one.open('a damaged game', f'{https}/zip', FIRST)
            check('is damaged and has to be loaded again' in said, 'a damaged game: it is not noticed')
            check(one.port.read_bytes() == game, 'a damaged game: the right one did not come')

            if not by and sys.platform == 'linux':
                leaves_the_player_alone(one, root / 'other home')
                goes_on_from_beta(one, root / 'home')

            two = Player(by, program, pack, server, root / 'two')
            two.open('nobody is there, then A, then B', nobody, 1200, (A, 700))
            check(not two.port.exists() and not two.saves_there(), 'nobody is there: something came')
            two.open('a server that comes back', f'{https}/down=4/zip', 900)
            check(two.port.exists() and two.saves_there(), 'a server that comes back: the game did not begin')

            three = Player(by, program, root / 'no-such-pack', server, root / 'three')
            for what in ('a program without its pack', 'that once more'):
                said = three.open(what, f'{https}/zip', 60, code=1)
                check('there is no file' in said and not three.port.exists(), f'{what}: it goes on')
            updates_itself(one, server)
    print(f'{len(mistakes)} wrong')
    return bool(mistakes)


if __name__ == '__main__':
    sys.exit(main())
