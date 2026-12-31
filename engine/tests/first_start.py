#!/usr/bin/env python3
"""Tries the first start with a server that does everything wrong (bad_server.py) and with a device that does.

first_start.py BUILD [ZIP]    BUILD is the folder that CMake built in. ZIP is PortMaster's zeldadoi.zip, without it a small one is made.

Whatever happens, zeldadoi.port is right afterwards or not there at all.
"""
import hashlib
import io
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from bad_server import FULL_DISK, BadServer

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

mistakes = []


def check(good, what):
    if not good:
        mistakes.append(what)
        print(f'WRONG {what}', flush=True)


class Package:
    """zeldadoi.zip and the file in it."""

    def __init__(self, path):
        if path:
            self.zip = Path(path).read_bytes()
        else:
            dice = random.Random(3)
            inner = io.BytesIO()
            with zipfile.ZipFile(inner, 'w') as file:
                file.writestr('assets/game.droid', dice.randbytes(2_000_000) + bytes(1_000_000))
            outer = io.BytesIO()
            with zipfile.ZipFile(outer, 'w', zipfile.ZIP_DEFLATED) as file:
                file.writestr('zeldadoi/licenses/LICENSE.txt', 'Nothing is allowed. ' * 500)
                file.writestr('zeldadoi/zeldadoi.port', inner.getvalue())
                file.writestr('Zelda.sh', '#!/bin/bash\n')
            self.zip = outer.getvalue()
        self.port = zipfile.ZipFile(io.BytesIO(self.zip)).read('zeldadoi/zeldadoi.port')
        self.checksum = hashlib.sha256(self.port).hexdigest()


class Player:
    """A device with a folder for the app, and what its player sees."""

    def __init__(self, build, package, server, root, name):
        self.build, self.package, self.name = build, package, name
        self.folder = root / name.replace(' ', '-').replace(',', '')
        self.settings = dict(os.environ, CURL_CA_BUNDLE=str(server.certificate), SSL_CERT_FILE=str(server.certificate))
        self.pages = ''

    def open(self, address, seconds=60, presses=0, beside='', by=(), second=''):
        """`by` starts the program."""
        command = [*by, str(self.build / 'test_app_arrival'), str(self.folder), address, str(len(self.package.port)), str(len(self.package.zip)),
                   self.package.checksum, str(seconds), str(presses), str(beside), second]
        return subprocess.Popen(command, env=self.settings, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)

    def start(self, address, wanted=True, **more):
        self.ends(self.open(address, **more), wanted)

    def ends(self, run, wanted=True):
        """Afterwards the right file is there, or none at all."""
        self.pages = run.communicate()[0]
        check(run.returncode == 0, f'{self.name}: ended with {run.returncode}')
        port = self.folder / 'zeldadoi.port'
        there = port.exists()
        check(there == wanted, f'{self.name}: the game is {"" if there else "not "}there. It said:\n{self.pages}')
        check(not there or port.read_bytes() == self.package.port, f'{self.name}: another file has the name of the game')
        check(not (self.folder / 'zeldadoi.port.new').exists(), f'{self.name}: something is left')

    def says(self, *texts):
        for text in texts:
            check(text in self.pages, f'{self.name}: it does not say "{text}", but:\n{self.pages}')


def try_servers(player, server, package):
    """Gives the cases as functions, because most of the time is spent waiting."""
    https, tomorrow = server.addresses['https'], server.addresses['tomorrow']
    size, whole = len(package.zip), f'of {(len(package.zip) + 524288) >> 20} MB'
    dice = random.Random(8)

    def good():
        one = player('a good server')
        one.start(f'{https}/zip')
        one.says('Loading the original game', whole)
        one.start('https://localhost:1/zip')  # it does not ask anybody when the game is there
        one.says('0.00 0.000')
    yield good

    def right(name, address, says='', **more):
        def case():
            one = player(name)
            one.start(https + address, **more)
            one.says(says)
        return case
    yield right('another address after a 404', '/error=404/zip', second=f'{https}/zip')
    yield right('another address after the wrong bytes', '/changed=0/zip', second=f'{https}/zip')

    def no_answer():
        one = player('the first server cannot answer')
        one.start('https://localhost:1/zip', second=f'{https}/zip')
        check('Waiting for the server' not in one.pages, 'the second server should be tried at once')
    yield no_answer

    def both_wrong():
        one = player('neither address has the game')
        one.start(f'{https}/page/zip', second=f'{https}/changed=0/zip', wanted=False, seconds=3)
        one.says('The pictures and sounds are missing.', f'Put zeldadoi.zip from PortMaster into {one.folder}.')
    yield both_wrong
    yield right('a slow server', f'/slow={size // 3}/zip')
    yield right('led to another address', '/away/zip')
    yield right('nobody says how much it is', '/unknown/zip')
    yield right('broken off again and again', f'/cut={size // 9 + 1}/zip', presses=9)
    yield right('too much', '/long=5000/zip')
    yield right('a server that comes back', '/down=20/zip', 'The server does not answer.')
    for at in (0, 1, 1000, size - 1, *(dice.randrange(size) for _ in range(4))):
        yield right(f'broken off after {at} bytes', f'/cut={at}:1/zip', 'Waiting for the server')

    def begins_at_0():
        player('broken off, and the server begins at 0').start(f'{https}/whole/cut={size // 2}:2/zip')
        asked = [what for path, what, _ in server.asked if '/whole/' in path]
        check(asked == ['', f'bytes={size // 2}-', f'bytes={size // 2}-'], f'it did not ask for the rest: {asked}')
    yield begins_at_0

    def of_tomorrow():
        """The page says nothing of it, only the log does."""
        one = player('a certificate of tomorrow')
        one.start(f'{tomorrow}/zip')
        one.says('The certificate of the server is not valid on this device, which says that it is ' + time.strftime('%-d %B %Y'))
        pages = re.findall(r'^ *[0-9.]+ [0-9.]+ (.*) \| ', one.pages, re.MULTILINE)
        check(set(pages) == {'Loading the original game'}, f'a certificate of tomorrow: the page says it:\n{one.pages}')
    yield of_tomorrow

    def wrong(name, address, *says, seconds=10):
        def case():
            one = player(name)
            one.start(address, wanted=False, seconds=seconds, presses=1)
            one.says(*says, 'Trying again')
        return case
    not_right = 'What came is not the right file. | Any button loads it again.'
    yield wrong('too little', f'{https}/short={size // 3}/zip', not_right)
    yield wrong('another first byte', f'{https}/changed=0/zip', not_right)
    yield wrong('another byte in the middle', f'{https}/changed={size // 2}/zip', not_right)
    yield wrong('the page of a hotel', f'{https}/page/zip', not_right)
    not_there = 'The server does not have the game at the moment. | Any button tries again.'
    yield wrong('404', f'{https}/error=404/zip', not_there)
    yield wrong('500', f'{https}/error=500/zip', not_there)
    yield wrong('led in a circle', f'{https}/circle/zip', not_there)
    yield wrong('led away from https', f'{https}/plain/zip', not_there)
    yield wrong('a certificate of tomorrow and another file', f'{tomorrow}/changed={size // 2}/zip', not_right)
    yield wrong('nobody is there', 'https://localhost:1/zip', 'The server does not answer. | Any button tries again.')
    yield wrong('no such name', 'https://nowhere.invalid/zip', 'There is no network. | Connect this device. Any button tries again.')


def try_files(player, server, package):
    https = server.addresses['https']

    def in_the_folder():
        one = player('a package in the folder')
        one.folder.mkdir()
        (one.folder / 'zeldadoi.zip').write_bytes(package.zip)
        one.start('https://localhost:1/zip')
        one.says('Unpacking the original game')
        check(not (one.folder / 'zeldadoi.zip').exists(), 'the package is not needed any more')

    def beside_the_program():
        one = player('a package beside the program')
        beside = one.folder.parent / 'program'
        beside.mkdir()
        (beside / 'zeldadoi.zip').write_bytes(package.zip)
        one.start('https://localhost:1/zip', beside=beside)
        check((beside / 'zeldadoi.zip').exists(), 'what lies beside the program stays')

    def damaged():
        one = player('a damaged package')
        one.folder.mkdir()
        (one.folder / 'zeldadoi.zip').write_bytes(package.zip[:-1000000])
        one.start(f'{https}/zip', wanted=False, seconds=4)
        one.says('zeldadoi.zip is damaged or another version.', f'Put zeldadoi.zip from PortMaster into {one.folder}. Any button loads the game from the network.')
        one.start(f'{https}/zip', presses=1)
        one.says('Loading the original game')
        check((one.folder / 'zeldadoi.zip').exists(), 'a package that was not taken stays')

    def offline():
        one = player('an offline installation')
        run = one.open('', presses=2, seconds=15)
        lines = []
        for line in run.stdout:
            lines.append(line)
            if 'pictures and sounds are missing' in line:
                (one.folder / 'zeldadoi.zip').write_bytes(package.zip[:100])
            if 'is damaged or another version' in line:
                (one.folder / 'zeldadoi.zip').write_bytes(package.zip)
        one.ends(run)
        one.pages = ''.join(lines)
        one.says('The pictures and sounds are missing.', f'Put zeldadoi.zip from PortMaster into {one.folder}. Any button tries again.',
                 'zeldadoi.zip is damaged or another version.', 'Unpacking the original game')
        check((one.folder / 'zeldadoi.zip').read_bytes() == package.zip, 'keep the offline installer')
        one.start('', seconds=1)
        check('Unpacking' not in one.pages, 'the second start uses the installed game')

    def brought_by_the_player():
        one = player('no program that loads')
        one.settings['PATH'] = '/nowhere'
        run = one.open(f'{https}/zip', presses=1, seconds=60)
        while not one.folder.exists() and run.poll() is None:  # The program makes it, which takes a while on a busy computer.
            time.sleep(0.02)
        time.sleep(0.2)
        (one.folder / 'zeldadoi.zip').write_bytes(package.zip)
        one.ends(run)
        one.says('This device cannot load the game by itself.', f'Put zeldadoi.zip from PortMaster into {one.folder}. Any button goes on.', 'Unpacking')

    return in_the_folder, beside_the_program, damaged, offline, brought_by_the_player


def try_device(player, server, package):
    https, size = server.addresses['https'], len(package.zip)

    def permission():
        one = player('a folder without permission')
        one.folder.mkdir()
        one.folder.chmod(0o555)
        one.start(f'{https}/zip', wanted=False, seconds=2)
        one.says(f'The game cannot be stored. | {one.folder}: Permission denied. Any button tries again.')
        run = one.open(f'{https}/zip', presses=1)
        time.sleep(0.2)
        one.folder.chmod(0o755)
        one.ends(run)

    def full():
        one = player('a disk that gets full')
        one.start(f'{https}/zip', wanted=False, seconds=2, by=FULL_DISK)
        one.says(f'The game cannot be stored. | {one.folder}: File too large. Any button tries again.')
        one.start(f'{https}/zip')

    def killed():
        dice = random.Random(4)
        one = player('killed at any moment')
        for _ in range(12):
            run = one.open(f'{https}/slow={size * 2}/zip')
            time.sleep(dice.uniform(0, 0.6))
            run.kill()
            run.wait()
            port = one.folder / 'zeldadoi.port'
            check(not port.exists() or port.read_bytes() == package.port, 'killed at any moment: another file has the name of the game')
            port.unlink(missing_ok=True)
        one.start(f'{https}/zip')

    busy = 'Another window is loading the game. | This one goes on when it is there.'

    def two():
        both = player('two programs'), player('two programs')
        runs = [one.open(f'{https}/slow={size // 4}/zip') for one in both]
        for one, run in zip(both, runs):
            one.ends(run)
        waited = [busy in one.pages for one in both]
        check(sorted(waited) == [False, True], 'two programs: one of them waits. They said:\n' + '\n'.join(one.pages for one in both))

    def two_and_one_is_killed():
        first, second = player('two programs, one is killed'), player('two programs, one is killed')
        run = first.open(f'{https}/slow={size // 9}/zip')
        time.sleep(1)
        other = second.open(f'{https}/zip')
        time.sleep(1.5)
        run.kill()
        run.wait()
        second.ends(other)
        second.says(busy)

    return permission, full, killed, two, two_and_one_is_killed


def main():
    fill_memory()
    if len(sys.argv) < 2:
        sys.exit(__doc__.strip())
    if not shutil.which('openssl') or not shutil.which('curl'):
        print('It needs openssl for the certificates and curl, so nothing is tried.')
        return False
    build = Path(sys.argv[1]).resolve()
    package = Package(sys.argv[2] if len(sys.argv) > 2 else None)
    with tempfile.TemporaryDirectory() as place:
        root = Path(place)
        files = root / 'files'
        files.mkdir()
        (files / 'zip').write_bytes(package.zip)
        with BadServer(files) as server:
            def player(name):
                return Player(build, package, server, root, name)
            cases = [*try_servers(player, server, package), *try_files(player, server, package), *try_device(player, server, package)]
            with ThreadPoolExecutor(6) as pool:
                for _ in pool.map(lambda case: case(), cases):
                    pass
    print(f'{len(mistakes)} wrong')
    return bool(mistakes)


if __name__ == '__main__':
    sys.exit(main())
