"""The files of a release as their players use them, for `release try`. What this PC cannot do is left out and says why."""
import json
import os
import plistlib
import platform
import re
import shutil
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from xml.parsers.expat import ExpatError
from zipfile import BadZipFile, ZipFile
from zlib import error as ZlibError

import changelog
import shared
import xbox
from shared import ROOT, Problem, near

NAME = 'Dungeons-of-Infinity-and-Beyond'
MAC_DMG, MAC_ZIP = NAME + '-macOS.dmg', NAME + '-macOS.zip'
SCRIPTS = ROOT / 'tests/platforms'
SITE = changelog.PLACE.replace('github.com/saschb2b', 'saschb2b.github.io') + '/'
LOW = '[Display]\r\nHD2D="1"\r\nHD2DQuality="1"\r\n'  # the emulator of the Switch only comes to its end in this quality


class LeftOut(Exception):
    """Why something cannot be tried here"""


def sums(folder):
    """The files that are not what SHA256SUMS.txt says of them, or that it does not know"""
    said = dict(reversed(line.split(maxsplit=1)) for line in (folder / 'SHA256SUMS.txt').read_text().splitlines())
    there = {file.name: shared.digest(file) for file in folder.iterdir() if file.name != 'SHA256SUMS.txt'}
    return sorted(name for name in {*there, *said} if there.get(name) != said.get(name))


def signer(app):
    """Ask the Android build tools to verify the whole package before comparing its signing certificate."""
    command = ['apksigner', 'verify', '--print-certs', str(app)]
    if not shutil.which('apksigner'):
        if not shutil.which('docker'):
            raise Problem('Install Android build tools and put apksigner on PATH.')
        command = ['docker', 'run', '--rm', '--network=none', '--pull=never', '-v', f'{app}:/game.apk:ro',
                   'doi-beyond-android', '/opt/sdk/tools/apksigner', 'verify', '--print-certs', '/game.apk']
    result = subprocess.run(command, capture_output=True, text=True)
    found = re.findall(r'^Signer #\d+ certificate SHA-256 digest: ([0-9a-f]{64})$', result.stdout, re.M)
    if result.returncode or len(found) != 1:
        raise Problem(f'Cannot verify {near(app)} with apksigner. {result.stderr.strip()[:200]}')
    return found[0]


def check_mac_zip(package, version):
    """Check the same signed app layout whether the Mac finishes before publication or after it."""
    try:
        with ZipFile(package) as archive:
            manifest = json.loads(archive.read('recomplauncher.json'))
            app = 'Dungeons of Infinity and Beyond.app'
            info = plistlib.loads(archive.read(app + '/Contents/Info.plist'))
            program = archive.getinfo(app + '/Contents/MacOS/' + info['CFBundleExecutable'])
            archive.getinfo(app + '/Contents/_CodeSignature/CodeResources')
            if app not in manifest['start']['program'] or info['CFBundleShortVersionString'] != version:
                raise Problem('The Mac ZIP names a different app or version')
            if not (program.external_attr >> 16 & 0o111) or not program.file_size or archive.testzip():
                raise Problem('The Mac ZIP is damaged or its program cannot be started')
    except (BadZipFile, ExpatError, KeyError, TypeError, ValueError, ZlibError, plistlib.InvalidFileException) as error:
        raise Problem(f'Cannot read the Mac ZIP: {error}') from error


class Trials:
    """One release. OUT gets a folder with pictures and a log of each trial."""

    def __init__(self, it, out):
        self.it, self.out, self.unpacks, self.begins = it, out, threading.Lock(), threading.Lock()
        out.mkdir(parents=True, exist_ok=True)
        self.downloads, self.port = threading.Lock(), None

    @property
    def original(self):
        with self.downloads:
            if self.port is None:
                self.port = shared.download(shared.PACKAGE, shared.shared().parent / 'port.zip', shared.CHECKSUM)
            return self.port

    def before(self, end):
        with self.downloads:
            return self.package(end, self.it.files_before())

    def package(self, end, folder=None):
        file = (folder or self.it.files) / (NAME + end)
        if not file.is_file():
            raise Problem(f'there is no {near(file)}')
        return file

    def play(self, name, *command, kind='work', **environment):
        shutil.rmtree(self.out / name, ignore_errors=True)
        done = shared.heavy(command, limit=5400, capture=True, kind=kind, environment={'DO_NOT_TRACK': '1', **environment})
        (self.out / f'{name}.txt').write_text(done.stdout)
        if done.returncode:
            said = [line for line in done.stdout.splitlines() if line.strip()]
            raise Problem(f'{"; ".join([line for line in said if line.startswith("BAD")] or said[-1:])[:300]} ({near(self.out / name)}.txt)')

    def start(self, name, package, *more):
        if sys.platform != 'linux' or platform.machine() != 'x86_64':
            raise LeftOut('this is no PC with Linux')
        with self.unpacks:  # two of them that unpack themselves at the same time share a folder
            self.play(name, sys.executable, '-B', SCRIPTS / 'start.py', package, self.out / name, '--play', '--original', self.original, *more)

    def saves(self):
        """An adventure to go on with: the one that was given, or one that the version before begins here"""
        with self.begins:
            if not self.it.saves.is_dir():
                self.start('before', self.before('-Linux.AppImage'), '--old')
                shutil.copytree(self.out / f'before/home/.local/share/{NAME.lower()}/savedata', self.it.saves)
        return self.it.saves

    def try_sums(self):
        if wrong := sums(self.it.files):
            raise Problem(f'not the files of GitHub: {", ".join(wrong)}')

    def try_signature(self):
        if signer(self.package('-Android.apk')) != signer(self.before('-Android.apk')):
            raise Problem('Android would refuse this update. The signing certificate changed.')

    def try_mac_zip(self):
        image, package = self.it.files / MAC_DMG, self.it.files / MAC_ZIP
        if not image.exists() and not package.exists():
            raise LeftOut('GitHub has no Mac files yet')
        if not image.is_file() or not image.stat().st_size or not package.is_file():
            raise Problem('The Mac disk image and ZIP must arrive together')
        check_mac_zip(package, self.it.version)

    def try_xbox(self):
        try:
            xbox.check(self.it.files / xbox.ASSET, self.it.version)
        except ValueError as error:
            raise Problem(str(error)) from error

    def try_linux(self):
        self.start('linux', self.package('-Linux.AppImage'), '--version', self.it.version, '--epic')

    def try_old_saves(self):
        self.start('old-saves', self.package('-Linux.AppImage'), '--version', self.it.version, '--saves', self.saves())

    def try_setup(self):
        needs_docker()
        self.play('setup', 'sh', SCRIPTS / 'setup.sh', self.before('-Windows-Setup.exe'), self.package('-Windows-Setup.exe'), self.original, self.out / 'setup')

    def try_switch(self):
        needs_docker()
        if not (self.it.switch / 'Ryujinx').exists():
            raise LeftOut(f'the emulator (Ryubing) is not in {near(self.it.switch)}, --switch names another folder')
        low = self.out / 'saves-low'
        shutil.rmtree(low, ignore_errors=True)
        shutil.copytree(self.saves(), low)
        (low / 'options.ini').write_text(LOW)
        self.play('switch', 'sh', SCRIPTS / 'switch.sh', self.it.switch, self.package('-Switch.nro'), self.original, self.out / 'switch', SAVES=str(low))

    def try_android(self):
        if missing := [name for name in ('ANDROID_HOME', 'ANDROID_AVD_HOME', 'AVD') if not os.environ.get(name)]:
            raise LeftOut(f'nobody has said where a phone is, {", ".join(missing)}: tests/platforms/emulator.sh')
        self.play('android', 'bash', SCRIPTS / 'android_update.sh', self.original, self.saves(), self.out / 'android',
                  self.before('-Android.apk'), self.package('-Android.apk'), kind='phone')

    def visit(self):
        """The home page as it is online has the file of each system, and everything else that it names is there."""
        if not shutil.which('node'):
            raise LeftOut('there is no Node')
        self.play('visit', 'node', SCRIPTS / 'website.mjs', SITE, self.out / 'visit', ANGLE='swiftshader')

    def find(self):
        """The version before looks for a new one on GitHub, as it does it at a player's, and has to become this one."""
        before = self.it.plan['before']
        if self.it.is_pre and '-' not in before:
            raise LeftOut(f'{before} does not tell its players of a pre-release')
        self.start('found', self.before('-Linux.AppImage'), '--version', before, '--saves', self.saves(), '--online', self.it.version)
        installed = self.out / 'found/package' / (NAME + '-Linux.AppImage')
        if shared.digest(installed) != shared.digest(self.package('-Linux.AppImage')):
            raise Problem('The update differs from the AppImage that was tried.')

    def one(self, name):
        """What comes of a trial: right, left out or WRONG"""
        began = time.monotonic()
        try:
            getattr(self, f'try_{name}'.replace('-', '_') if name in NAMES else name)()
        except LeftOut as reason:
            return f'left out, {reason}'
        except (Problem, OSError) as problem:
            return f'WRONG, {problem}'
        return f'right, after {time.monotonic() - began:.0f} s'


def needs_docker():
    if not shutil.which('docker') or subprocess.run(['docker', 'info'], capture_output=True).returncode:
        raise LeftOut('there is no Docker')


NAMES = [name[4:].replace('_', '-') for name in vars(Trials) if name.startswith('try_')]


def use(it, names, out):
    """Tries these at the same time, as far as this PC has places for it."""
    trials = Trials(it, out)
    with ThreadPoolExecutor(len(names)) as pool:
        return dict(zip(names, pool.map(trials.one, names)))
