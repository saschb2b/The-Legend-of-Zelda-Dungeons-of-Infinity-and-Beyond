#!/usr/bin/env python3
"""A program replaces itself by a new version from a server that does wrong what it is told (bad_server.py).

updates.py BUILD    BUILD is the folder that CMake built in.
updates.py --with CERTIFICATE COMMAND… -- PROGRAM    The same on another system. PROGRAM is test_app_updates for it, COMMAND starts a
                    program there, with Wine for example, and the folder with the certificate is the same here and there (network.py).
                    With sh instead of its last word it runs a line of the shell there.

Whatever happens, the old or the new program is there afterwards, complete.
"""
import hashlib
import io
import json
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from bad_server import FULL_DISK, BadServer

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from scene import fill_memory  # noqa: E402

FILE, INSIDE = 'Game.zip', 'folder/The game'
# What the runtime at the beginning of an AppImage does, as far as the program in it hears of that: it shows a folder, starts what lies there, and says which file this is.
APP_IMAGE = '#!/bin/sh\nAPPIMAGE=$(readlink -f "$0") APPDIR="{0}" exec "{0}/The game" "$@"\n'
NOT_RIGHT = 'error | What came is not the right file. Please try again.'
KILL_THERE = 'for one in /proc/[0-9]*; do grep -qs "[T]he game" $one/cmdline && kill -9 ${one#/proc/}; done'
mistakes = []
# A program that starts while another thread writes a copy has that file open for writing until its own code runs, and nobody can start the copy.
ONE_AT_A_TIME = threading.Lock()


def check(good, what):
    if not good:
        mistakes.append(what)
        print(f'WRONG {what}', flush=True)


def package(program, name=INSIDE):
    """A file of a release. The program is in the middle of it."""
    contents = io.BytesIO()
    with zipfile.ZipFile(contents, 'w', zipfile.ZIP_DEFLATED) as file:
        file.writestr('folder/README.txt', 'Read this first. ' * 1000)
        file.writestr(name, program)
        file.writestr('folder/another', random.Random(5).randbytes(300_000))
    return contents.getvalue()


class Player:
    """A folder with the old program, and what it says."""

    def __init__(self, test, name):
        self.test, self.name = test, name
        self.folder = test.root / name.replace(' ', '-').replace(',', '')
        self.folder.mkdir()
        self.program = self.folder / ('The game' + test.ending)
        with ONE_AT_A_TIME:
            shutil.copy(test.program, self.program)
        self.settings = dict(test.settings)
        self.old, self.new = test.old, test.new
        self.version = '2.3.0'
        self.said = ''

    def open(self, wrong='', new=None, cancel=-1, seconds=30, wrong_list='', size=0, checksum='', server='https', address=None, by=(), tag='v2.4.0', inside=INSIDE):
        """`new` is the file of the release `tag`, `wrong` what the server does with it, `wrong_list` what it does with the list, `by` starts it. `inside` is
        the program in that file, empty if it is the file itself."""
        new = self.test.good if new is None else new
        name = self.folder.name
        served = self.test.files / f'{name}.zip'
        if not served.exists() or served.read_bytes() != new:  # At this moment the server may read it for another window.
            served.write_bytes(new)
        base = self.test.server.addresses[server]
        file = {'name': FILE, 'state': 'uploaded', 'size': len(new) + size, 'digest': 'sha256:' + (checksum or hashlib.sha256(new).hexdigest()),
                'browser_download_url': f'{self.test.server.addresses["https"]}/{wrong}{name}.zip'}
        releases = [{'tag_name': 'v2.5.0', 'draft': True, 'assets': [file]}, {'tag_name': tag, 'prerelease': '-' in tag, 'body': '- News', 'assets': [file]}, {'tag_name': 'v2.3.0', 'assets': []}]
        (self.test.files / f'{name}.json').write_text(json.dumps(releases))
        address = f'{base}/{wrong_list}{name}.json' if address is None else address
        command = [*self.test.command, *by, str(self.program), self.version, address, FILE, inside, str(cancel), str(seconds), 'a b', '"q"', '', 'ä\\']
        with ONE_AT_A_TIME:
            return subprocess.Popen(command, env=self.settings, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)

    def ends(self, run, says=(), updated=False):
        self.said = run.communicate(timeout=120)[0].decode(errors='replace')
        for text in says:
            check(text in self.said, f'{self.name}: it does not say "{text}", but:\n{self.said}')
        self.look(updated)

    def look(self, updated):
        started = self.folder / 'started'
        for _ in range(50 if updated and self.test.ending else 1):  # on Windows the old program ends while the new one begins
            if started.exists():
                break
            time.sleep(0.1)
        check(started.exists() == updated, f'{self.name}: the new program was {"" if started.exists() else "not "}started. The old one said:\n{self.said}')
        check(self.program.read_bytes() == (self.new if updated else self.old), f'{self.name}: the wrong program is there')
        names = sorted(file.name for file in self.folder.iterdir() if file.name not in (self.program.name, 'started') and not file.name.endswith('.old'))
        check(not names, f'{self.name}: something is left: {names}')
        if updated and started.exists():
            with_these = started.read_text(encoding='cp1252' if self.test.ending else 'utf-8')
            check(with_these.split('\n')[-5:] == ['a b', '"q"', '', 'ä\\', ''], f'{self.name}: started with {with_these!r}')

    def update(self, says=(), updated=False, **more):
        self.ends(self.open(**more), says, updated)


class Test:
    def __init__(self, program, root, server, command, settings):
        self.program, self.root, self.server, self.command, self.settings = program, root, server, command, settings
        self.ending = program.suffix
        self.files = server.folder
        self.old = program.read_bytes()
        self.new = self.old + random.Random(6).randbytes(3_000_000) + b'NEW!'
        self.good = package(self.new)

    def cases(self):
        size = len(self.good)

        def case(name, *says, updated=False, **more):
            return lambda: Player(self, name).update(says, updated, **more)
        yield case('a good server', 'checking | Looking for a new version... | ', 'available |  | 2.4.0', 'downloading | Loading the new version... | 2.4.0',
                   'ready | The game starts again with the new version. | 2.4.0', updated=True)
        yield case('led to another address', wrong='away/', wrong_list='away/', updated=True)
        yield case('broken off twice', wrong=f'cut={size // 3}:2/', updated=True)
        yield case('the wrong length', NOT_RIGHT, size=1)
        yield case('the wrong length, too much', NOT_RIGHT, size=-1)
        yield case('the wrong checksum', NOT_RIGHT, checksum='0' * 64)
        yield case('another byte', NOT_RIGHT, wrong=f'changed={size // 2}/')
        yield case('the page of a hotel', NOT_RIGHT, wrong='page/')
        yield case('no package', 'error | The server does not have the new version at the moment. Please try again later.', wrong='error=404/')
        yield case('nothing for this device', 'error | This version has no program for this device.', new=package(self.new, 'folder/Another game'))
        yield case('it does not start', 'error | The new version does not start on this device, so this one stays.', new=package(self.old + b'BAD!'))
        yield case('it is no program', 'error | The new version does not start on this device, so this one stays.', new=package(b'\x7fELF, but not really'))
        yield case('closed in the middle', 'downloading', 'idle', wrong=f'slow={size // 4}/', cancel=2)
        yield case('no list', 'error | The list of versions cannot be read right now. Please try again later.', wrong_list='error=403/')
        yield case('the page of a hotel as list', 'error | The list of versions cannot be read right now. Please try again later.', wrong_list='page/')
        yield case('a certificate of tomorrow', 'error | The date of this device seems to be wrong. Set its clock and try again.', server='tomorrow')
        yield case('nobody is there', 'error | The server does not answer. Please try again later.', address='https://localhost:1/list')
        yield case('no address', 'error | This copy of the game does not look for new versions.', address='')
        bare = {'new': self.new, 'inside': ''}  # the file of the release is the program
        yield case('no package around it', 'ready | The game starts again with the new version. | 2.4.0', updated=True, **bare)
        yield case('no package around it, broken off twice', wrong=f'cut={len(self.new) // 3}:2/', updated=True, **bare)
        yield case('no package around it, the wrong length', NOT_RIGHT, size=1, **bare)
        yield case('no package around it, too much', NOT_RIGHT, size=-1, **bare)
        yield case('no package around it, another byte', NOT_RIGHT, wrong=f'changed={len(self.new) // 2}/', **bare)
        yield case('no package around it, the page of a hotel', NOT_RIGHT, wrong='page/', **bare)
        yield case('no package around it, it does not start', 'error | The new version does not start on this device, so this one stays.', new=self.old + b'BAD!', inside='')
        yield case('a beta for somebody without one', 'current | You have the newest version. | ', tag='v3.0.0-beta.10')
        yield self.from_beta_to_beta
        yield self.from_beta_to_release
        yield self.two_windows
        yield self.left
        yield self.killed

    def from_beta_to_beta(self):
        one = Player(self, 'from beta to beta')
        one.version = '3.0.0-beta.9'
        one.update(['available |  | 3.0.0-beta.10', 'ready | The game starts again with the new version. | 3.0.0-beta.10'], tag='v3.0.0-beta.10', updated=True)

    def from_beta_to_release(self):
        one = Player(self, 'from beta to release')
        one.version = '3.0.0-beta.7'
        one.update(['available |  | 3.0.0', 'ready | The game starts again with the new version. | 3.0.0'], tag='v3.0.0', updated=True)

    def two_windows(self):
        one = Player(self, 'two windows')
        first = one.open(wrong=f'slow={len(self.good) // 3}/')
        for line in first.stdout:
            if line.startswith(b'downloading'):
                break
        said = one.open().communicate(timeout=60)[0].decode(errors='replace')
        check('error | Another window is loading the new version.' in said, f'two windows: the second one says:\n{said}')
        one.ends(first, ['ready | The game starts again with the new version. | 2.4.0'], updated=True)

    def left(self):
        one = Player(self, 'something was left by a program that was ended')
        for ending in ('.update', '.update.new'):
            (one.folder / (one.program.name + ending)).write_bytes(b'half a program')
        one.update(address='https://localhost:1/list')

    def killed(self):
        """At any moment the old or the new one is there."""
        dice = random.Random(7)
        one = Player(self, 'killed at any moment')
        for _ in range(25):
            run = one.open()
            time.sleep(dice.uniform(0, 0.8) * (3 if self.command else 1))
            run.kill()
            if self.command:  # that only ended the command here
                subprocess.run([*self.command[:-1], 'sh', '-c', KILL_THERE])
            run.wait()
            now = one.program.read_bytes()
            check(now in (self.old, self.new), 'killed at any moment: something else is in the place of the program')
            check(os.access(one.program, os.X_OK), 'killed at any moment: the program may not run')
            if now == self.new:
                time.sleep(0.3)
                (one.folder / 'started').unlink(missing_ok=True)
                one.program.unlink()  # it may belong to somebody else
                with ONE_AT_A_TIME:
                    shutil.copy(self.program, one.program)
        one.update(updated=True)

    def cases_here(self):
        """What only Linux and macOS have."""
        def permission():
            one = Player(self, 'a folder without permission')
            one.folder.chmod(0o555)
            one.update([f'error | The new version cannot be stored in {one.folder}: Permission denied.'])
            one.folder.chmod(0o755)

        def full():
            one = Player(self, 'a disk that gets full')
            one.update([f'error | The new version cannot be stored in {one.folder}: File too large.'], by=FULL_DISK)

        def app_image():
            """The program is the one file that the player sees, also under a name that the player has given it."""
            one = Player(self, 'opened from an AppImage')
            images = []
            for which in ('old', 'new'):
                there = self.root / f'mounted {which}'
                there.mkdir()
                with ONE_AT_A_TIME:
                    shutil.copy(self.program, there / 'The game')
                images.append((APP_IMAGE.format(there) + ('#NEW!' if which == 'new' else '')).encode())
            one.old, one.new = images
            one.program.unlink()
            one.program = one.folder / 'My game.AppImage'
            one.program.write_bytes(one.old)
            one.program.chmod(0o755)
            one.update(['ready | The game starts again with the new version. | 2.4.0'], new=one.new, inside='', updated=True)

        def in_another_app_image():
            """A launcher that has come in an AppImage starts it: that one stays as it is."""
            one = Player(self, 'started by somebody from an AppImage')
            launcher = self.root / 'Launcher.AppImage'
            launcher.write_bytes(b'a launcher')
            one.settings.update(APPIMAGE=str(launcher), APPDIR=str(self.root / 'files'))
            one.update(updated=True)
            check(launcher.read_bytes() == b'a launcher', 'started by somebody from an AppImage: that was replaced')

        def link():
            one = Player(self, 'started through a link')
            real = one.program
            one.program = self.root / 'link to the game'
            one.program.symlink_to(real)
            run = one.open()
            run.wait()
            check(one.program.is_symlink(), 'started through a link: it is gone')
            one.program = real
            one.look(True)

        def by_the_loader():
            loader = re.search(rb'/lib[^\0]*/ld-linux[^\0]*', self.old)
            if loader:
                Player(self, 'started by the loader of the system').update(
                    ['error | This program cannot replace itself. The new version is on the page of the game.'], by=[loader.group().decode()])

        def no_proof():
            """BusyBox's wget does not check certificates if there is no openssl. This one says the same."""
            one = Player(self, 'a loader that checks nothing')
            tools = self.root / 'tools'
            tools.mkdir()
            (tools / 'wget').write_text(f'''#!/bin/sh
case $1 in --*) echo "wget: unrecognized option '$1'" >&2; exit 1; esac
for address; do :; done
echo 'wget: note: TLS certificate validation not implemented' >&2
{shutil.which("curl")} --silent --dump-header {tools}/head --output {tools}/body "$address"
{shutil.which("sed")} 's/^/  /' {tools}/head >&2
{shutil.which("cat")} {tools}/body
''')
            (tools / 'wget').chmod(0o755)
            one.settings['PATH'] = str(tools)
            one.update(['error | This device cannot check who sends a new version, so it does not take any.'])

        def no_loader():
            one = Player(self, 'nothing that loads')
            one.settings['PATH'] = '/nowhere'
            one.update(['error | This device cannot look for new versions by itself.'])
        return permission, full, app_image, in_another_app_image, link, by_the_loader, no_proof, no_loader


def main():
    fill_memory()
    if len(sys.argv) < 2:
        sys.exit(__doc__.strip())
    if not shutil.which('openssl') or not shutil.which('curl'):
        print('It needs openssl for the certificates and curl, so nothing is tried.')
        return False
    with tempfile.TemporaryDirectory() as place:
        root, command = Path(place), []
        (root / 'files').mkdir()
        with BadServer(root / 'files') as server:
            settings = dict(os.environ, CURL_CA_BUNDLE=str(server.certificate), SSL_CERT_FILE=str(server.certificate))
            if sys.argv[1] == '--with':
                certificate, end = Path(sys.argv[2]), sys.argv.index('--')
                command, program = sys.argv[3:end], Path(sys.argv[end + 1])
                root = Path(tempfile.mkdtemp(dir=certificate.parent))
                (certificate.parent / 'ready').unlink(missing_ok=True)
                certificate.write_bytes(server.certificate.read_bytes())
                while not (certificate.parent / 'ready').exists():
                    time.sleep(0.5)
            else:
                program = Path(sys.argv[1]).resolve() / 'test_app_updates'
            test = Test(program, root, server, command, settings)
            cases = [*test.cases()] + ([] if command else [*test.cases_here()])
            with ThreadPoolExecutor(1 if command else 6) as pool:
                for _ in pool.map(lambda case: case(), cases):
                    pass
    print(f'{len(mistakes)} wrong')
    return bool(mistakes)


if __name__ == '__main__':
    sys.exit(main())
